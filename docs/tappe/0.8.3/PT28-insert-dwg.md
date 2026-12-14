# [0.8.3-PT28] `io` e `cmd`: `-INSERT` di un DWG come blocco

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT28]` (#…), agente codex, fascia leggera
- **Dipende da:** PT1 (revisione delle interfacce), PT12 (`$INSBASE` e
  `$INSUNITS` del simbolo, che decidono posizione e unità del blocco), PT15,
  PT16, PT17 (le entità del simbolo: linee, attributi, inserimenti), RT28
- **Modulo:** `io` (`block_import`) e `cmd` (`-INSERT`), come i pacchetti
  `core` e `cmd` delle tappe passate: le due parti sono la stessa funzione
- **Da leggere:** [ADR 0045](../../adr/0045-blocchi-e-attributi.md), punto 7;
  [ADR 0006](../../adr/0006-modello-dati-dwg-e-formato-cadx.md), punto 2;
  [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 4 e 10;
  `io/include/tg/io/block_import.hpp` e `io/src/block_import.cpp`
  (`importBlock`: `modelSpace`, che lascia fuori le non gestite dello spazio
  carta guardando il 67; la seconda lettura dei byte con `readGroups` e
  `fileOrder` per rinumerare gli handle), `io/src/dwg/dwg_read.hpp`
  (`readDwgFull`, PT10, punto 8),
  `cmd/include/tg/cmd/commands/insert_command.hpp` e
  `cmd/src/commands/insert_command.cpp` (`kExtension`, `import`,
  `m_keepOnCancel`, gli stadi); le decisioni D2 e D2b del piano; la scheda
  [PT10](PT10-read-dwg.md) (punti 1.5 e 8); i gemelli `dwg-simbolo` e
  `dwg-simbolo-contatto`

## File

- `io/include/tg/io/block_import.hpp`, `io/src/block_import.cpp`
- `cmd/include/tg/cmd/commands/insert_command.hpp`,
  `cmd/src/commands/insert_command.cpp`
- `cmd/src/command_descriptions.cpp` (la domanda nuova di `-INSERT`)
- `tests/io/block_import_test.cpp`, `tests/cmd/insert_command_test.cpp` (i
  casi nuovi)

## Cosa fare

1. **`importBlock` da un DWG**: legge il file con `readDwgFull` (PT10) se il
   nome finisce con `.dwg` (o se `looksLikeDwg` lo dice, per `@sources/`), con
   `readDxf` altrimenti; tutto il resto come oggi (ADR 0045, punto 7: base,
   `$INSBASE`, unità, nomi che esistono già). **La rinumerazione** degli
   handle segue l'ordine del file: per un DXF `fileOrder` dei gruppi letti con
   `readGroups`, come oggi; per un DWG `fileOrder` del `GroupFile` che
   `readDwgFull` ha costruito (`DwgRead::groups`, nell'ordine di AutoCAD),
   mai una seconda lettura dei byte come DXF.
2. **Che cosa non entra** (ADR 0006, punto 2; D2 e D2b): le entità grezze del
   DWG non si possono portare nel disegno di arrivo, perché i loro dati sono
   solo nei bit del file d'origine. Da `DwgRead::rawByOwner`:
   - le grezze di `*Model_Space`, il contenuto del blocco;
   - le grezze dei blocchi che entrano nel disegno di arrivo con il simbolo
     (`nested`): un `3DSOLID` dentro un blocco inserito nel simbolo si
     perderebbe senza dirlo. Un blocco che il disegno di arrivo ha già non
     entra (si usa la sua definizione), quindi le sue grezze non contano;
   - le grezze di **appartenenza sconosciuta** (chiave 0, PT10, punto 1.5):
     possono far parte del contenuto (D2b);
   - le grezze dello spazio carta e degli altri layout restano fuori come
     oggi le non gestite dello spazio carta, e non contano: non sono parte
     del blocco. Una grezza senza gruppi non ha il 67, quindi lo spazio si
     prende da `rawByOwner`, non dai gruppi.

   `BlockImport` riceve:

   ```cpp
   /// Raw DWG entities of the content (model space and the nested blocks
   /// that enter) that cannot be inserted, by DXF name.
   std::map<std::string, int> leftOut;
   /// Raw DWG entities whose owner is unknown: they may belong to the
   /// content (decision D2b), by DXF name.
   std::map<std::string, int> unknownOwner;
   ```

   e il blocco si fa senza di loro.
3. **`-INSERT`** accetta un file `.dwg` come un `.dxf`. Con `leftOut` o
   `unknownOwner` non vuoti, dopo la lettura del file e **prima** di
   `applyImport` (niente cambia nel disegno), uno stadio nuovo di
   `InsertCommand` (`Stage::Confirm`, con il `BlockImport` letto, il nome e
   `redefine` tenuti finché non si risponde) chiede, nelle tre forme:
   - solo `leftOut`:
     `3 objects of <file> cannot be inserted: 3DSOLID 2, REGION 1. Insert the block without them? [Yes/No] <No>:`
   - solo `unknownOwner`:
     `2 objects of <file> have an unknown owner and may belong to the block, which may be incomplete: 3DSOLID 1, MESH 1. Insert the block without them? [Yes/No] <No>:`
   - tutti e due, in quest'ordine, in una domanda sola:
     `3 objects of <file> cannot be inserted: 3DSOLID 2, REGION 1. 2 objects have an unknown owner and may belong to the block, which may be incomplete: 3DSOLID 1, MESH 1. Insert the block without them? [Yes/No] <No>:`

   Al singolare `1 object … cannot be inserted`, `1 object has an unknown
   owner`; i tipi in ordine alfabetico. *Yes* (o `Y`) va avanti senza di loro:
   `applyImport` e poi il punto d'inserimento, come oggi. *No* (o `N`),
   Invio ed Esc annullano l'inserimento senza cambiare niente (come l'avviso
   della D3 per il salvataggio): il comando finisce. Una risposta che non è
   una delle due parole dà `Invalid option keyword.` e la stessa domanda.
   **Esc alla domanda** non lascia niente, nemmeno la definizione; **Esc al
   punto d'inserimento**, dopo *Yes* con `nome=percorso`, fa come oggi
   (`m_keepOnCancel`): la definizione letta resta, con le tabelle, in un passo
   `Insert` senza inserimento. La domanda va in `command_descriptions.cpp`
   con le altre di `-INSERT`.

## Regole della tappa che valgono qui

- Si conserva tutto ciò che si può; ciò che non si può portare lo si dice e lo
  si fa scegliere, prima di cambiare il disegno (ADR 0006, punto 2; D2, D2b).
- Messaggi in inglese, nella forma di quelli che ci sono.
- File comuni: nessuno.

## Test richiesti

- `importBlock` di un DWG costruito con un'entità gestita e una grezza nello
  spazio modello: `leftOut`, il blocco senza la grezza; con un `INSERT` di un
  blocco che ha una grezza: `leftOut` la conta se il blocco entra, non la
  conta se il disegno di arrivo ha già il blocco; una grezza dello spazio
  carta: non conta e non entra; una di appartenenza sconosciuta:
  `unknownOwner`.
- La rinumerazione di un DWG nell'ordine del suo `GroupFile`: gli handle
  nuovi uguali a quelli dell'importazione del gemello DXF.
- `-INSERT` con `leftOut`, con `unknownOwner` e con tutti e due (le tre
  domande, il singolare): *Yes*, *No*, Invio, Esc alla domanda, una risposta
  sbagliata (il messaggio e la stessa domanda); dopo *Yes* con
  `nome=percorso`, Esc al punto d'inserimento (la definizione resta); dopo
  *No*, Invio o Esc il documento uguale a prima e nessun passo di
  annullamento.

## Fatto quando

- I casi di RT28 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/import-blocco/dwg-simbolo/domande.tgq
; cambia con #<issue di PT28>
B = BLOCK-IMPORT source=dwg-simbolo-contatto-2018
C = BLOCK-IMPORT source=dwg-simbolo-contatto-2018-dxf
? import-error B
? import-definition B
? import-definition C
? import-nested B
? import-layers B
? import-text-styles B
? import-unit-factor B
? import-next-id B
? import-groups B <handle di un ATTDEF del simbolo>
U = BLOCK-IMPORT source=dwg-simbolo-contatto-2018 target-units=6
? import-unit-factor U
# casi/import-blocco/dwg-grezzi/script.tgs
LINE
0,0
10,0

; cambia con #<issue di PT28>
-INSERT
@sources/dwg-acis-2018
No
-INSERT
@sources/dwg-acis-2018
Forse
!esc
-INSERT
grezzi=@sources/dwg-acis-2018
Yes
!esc
-INSERT
@sources/dwg-acis-2018
Yes
0,0
1
1
0
!report
```

Prima di PT28 le definizioni `BLOCK-IMPORT` su un DWG leggono i byte come
DXF e falliscono, e `-INSERT` rifiuta il file: il confine sta prima della
prima riga che cambia, nei due casi (piano, «Casi che cambiano con i
comandi»).

Righe da controllare: l'importazione del DWG uguale a quella del suo gemello
(criterio di chiusura «`-INSERT` di un DWG dà lo stesso blocco del DXF
gemello»), con le domande dell'importazione della 0.8 (PT19) su `B` e `C`.
Le risposte di `B` e `C` sono le stesse **salvo il nome**:
`import-definition B` risponde `name="dwg-simbolo-contatto-2018"` e quella di
`C` `name="dwg-simbolo-contatto-2018-dxf"`, perché il nome della definizione
principale è quello della fonte senza estensione (domande.md, «Importazione
di un file come blocco»). Gli attesi si ricavano dal gemello e dall'ADR 0045,
punto 7 (`$INSBASE` 3,75,2,15 e `$INSUNITS` 4 del gemello 2018: le entità
spostate di −`$INSBASE`, `units=4`, il fattore 0,001 verso i metri con
`target-units=6`; gli handle rinumerati nell'ordine del file), senza
Tecnigrafo. Nel secondo caso: *No* (niente cambia), una risposta sbagliata
(`Invalid option keyword.` e la stessa domanda) seguita da Esc (niente
cambia), *Yes* con `nome=percorso` seguito da Esc al punto (la definizione
`grezzi` resta, senza inserimento), *Yes* fino in fondo (il blocco senza
`3DSOLID` e `REGION`), nel rapporto; la domanda della D2 con i conteggi di
`dwg-acis-2018` (`unhandled` dell'oracolo sul gemello e i grezzi di RT10).

- **Strumenti:** `BLOCK-IMPORT source=` e le sue domande (0.8, PT19), che
  leggono con `importBlock`: un DWG passa da qui senza strumenti nuovi.
  `? blocks B` non esiste: `B` è un'importazione, non un disegno.
- **Dipendenze:** PT28; i tipi di `dwg-simbolo-contatto` (PT15, PT16, PT17) e
  l'intestazione (PT12, `$INSBASE` e `$INSUNITS`), in «Dipende da» di PT28.
- **Fonte:** il gemello DXF di AutoCAD e l'ADR 0045, punto 7; per i conteggi
  della domanda, i grezzi di `dwg-acis-2018` di RT10.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** ADR 0045, punto 7; ADR 0006, punto 2; le decisioni
  D2 e D2b.
