# [0.8.3-PT28] `io` e `cmd`: `-INSERT` di un DWG come blocco

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT28]` (#…), agente codex, fascia leggera
- **Dipende da:** PT1 (revisione delle interfacce), PT15, PT16, PT17 (le
  entità del simbolo: linee, attributi, inserimenti), RT28
- **Modulo:** `io` (`block_import`) e `cmd` (`-INSERT`), come i pacchetti
  `core` e `cmd` delle tappe passate: le due parti sono la stessa funzione
- **Da leggere:** [ADR 0045](../../adr/0045-blocchi-e-attributi.md), punto 7;
  [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 4 e 10;
  `io/include/tg/io/block_import.hpp` e `io/src/block_import.cpp`
  (`importBlock`, il modello dello spazio modello con le entità non gestite),
  `cmd/src/commands/insert_command.cpp` (`kExtension`, il nome del file);
  la scheda [PT3](PT3-bit-nel-documento.md); i gemelli `dwg-simbolo` e
  `dwg-simbolo-contatto`

## File

- `io/include/tg/io/block_import.hpp`, `io/src/block_import.cpp`
- `cmd/src/commands/insert_command.cpp`
- `tests/io/block_import_test.cpp`, `tests/cmd/insert_command_test.cpp` (i
  casi nuovi)

## Cosa fare

1. **`importBlock` da un DWG**: legge il file con `readDwg` se il nome finisce
   con `.dwg` (o se `looksLikeDwg` lo dice, per `@sources/`), con `readDxf`
   altrimenti; tutto il resto come oggi (ADR 0045, punto 7: base,
   `$INSBASE`, unità, rinumerazione, nomi che esistono già).
2. **Le entità grezze del DWG** (decisione D2): le entità dello spazio modello
   senza gruppi (PT3) non si possono portare nel disegno di arrivo, perché i
   loro dati sono solo nei bit del file d'origine. `BlockImport` riceve
   `std::map<std::string, int> leftOut; ///< raw DWG entities that cannot be
   inserted, by DXF name`, e il blocco si fa senza di loro.
3. **`-INSERT`** accetta un file `.dwg` come un `.dxf`; con `leftOut` non vuoto
   chiede, prima di cambiare il disegno:
   `3 objects of <file> cannot be inserted: 3DSOLID 2, REGION 1. Insert the block without them? [Yes/No] <No>:`
   *Yes* va avanti senza di loro; *No*, Invio o Esc annullano l'inserimento,
   senza cambiare niente (come l'avviso della D3 per il salvataggio).

## Regole della tappa che valgono qui

- Si conserva tutto ciò che si può; ciò che non si può portare lo si dice e lo
  si fa scegliere (ADR 0006, punto 2; D2).
- File comuni: nessuno.

## Test richiesti

- `importBlock` di un DWG costruito con un'entità gestita e una grezza:
  `leftOut`, il blocco senza la grezza.
- `-INSERT` con `leftOut`: *Yes*, *No*, Invio, Esc.

## Fatto quando

- I casi di RT28 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/import-blocco/dwg-simbolo/domande.tgq
; oracle: ezdxf
B = BLOCK-IMPORT source=dwg-simbolo-contatto-2018
C = BLOCK-IMPORT source=dwg-simbolo-contatto-2018-dxf
? blocks B
? <le domande di importazione di PT19 della 0.8, su B e su C>
# casi/import-blocco/dwg-grezzi/script.tgs
-INSERT
@sources/dwg-acis-2018
No
-INSERT
@sources/dwg-acis-2018
Yes
0,0
1
1
0
```

Righe da controllare: l'importazione del DWG uguale a quella del suo gemello DXF
(criterio di chiusura «`-INSERT` di un DWG dà lo stesso blocco del DXF
gemello»), con le domande dell'importazione della 0.8 su `B` e `C`; la domanda
della D2 con *No* (niente cambia) e con *Yes* (il blocco senza `3DSOLID` e
`REGION`) nel rapporto.

- **Strumenti:** `BLOCK-IMPORT source=` e le sue domande (0.8, PT19), che
  leggono con `importBlock`: un DWG passa da qui senza strumenti nuovi.
- **Dipendenze:** PT28; i tipi di `dwg-simbolo-contatto` (PT15, PT16, PT17).
- **Fonte:** il gemello DXF di AutoCAD, importato con lo stesso codice: le due
  importazioni devono dare le stesse risposte.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** ADR 0045, punto 7; la decisione D2.
