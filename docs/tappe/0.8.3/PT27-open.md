# [0.8.3-PT27] `cmd`: `OPEN` di un DWG, il rapporto e il salvataggio rifiutato

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT27]` (#…), agente codex, fascia leggera
- **Dipende da:** PT1 (revisione delle interfacce); PT12, PT15–PT26 (i tipi:
  il rapporto conta i grezzi, che cambiano con ogni tipo decodificato, quindi i
  casi di RT27 valgono a tipi finiti); RT27
- **Modulo:** `cmd`
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti
  10 e 12; [ADR 0021](../../adr/0021-comandi-dei-file.md), punti 2 e 4;
  `cmd/src/commands/file_commands.cpp` (`NewCommand::open`,
  `SaveCommand::start`, `chooseName`); `io/include/tg/io/dwg.hpp` (PT3); la
  scheda [PT3](PT3-bit-nel-documento.md)

## File

- `cmd/src/commands/file_commands.cpp`,
  `cmd/include/tg/cmd/commands/file_commands.hpp` (`saveRefusal`, punto 3)
- `tests/cmd/file_commands_test.cpp` (i casi nuovi)

## Cosa fare

1. **`OPEN` di un `.dwg`**: per estensione (`.dwg`, in qualunque caso) legge
   con `io::readDwg`; un nome `@sources/…`, che non ha estensione, è un DWG se
   `io::looksLikeDwg` lo dice dai byte. Il messaggio dei tipi accettati
   diventa `only .cadx, .dwg and .dxf files are supported.` (anche in `SAVE`,
   dove `.dwg` resta rifiutato fino alla 0.8.4: lì il messaggio resta quello di
   oggi).
2. **Il rapporto** (ADR 0062, punto 10): dopo la riga di oggi delle entità non
   gestite (che conta anche le entità grezze del DWG, PT3), una riga per i
   grezzi di `report.raw`, con la stessa forma:
   `12 objects kept as DWG data: ACAD_EVALUATION_GRAPH 8, ACSH_BOX_CLASS 1, …`
   (`1 object kept as DWG data: …` al singolare), in ordine alfabetico; nessuna
   riga se non ce ne sono. Poi gli avvisi, come oggi. Usare i due conteggi
   di PT10 anche per i nomi illeggibili e le sequenze: in `unhandled`
   un'entità per sequenza di `ENTITIES`, in `raw` tutti gli oggetti solo
   nei bit, anche nei blocchi. Gli errori di lettura con
   il messaggio di `io` (`Cannot open <nome>: DWG version AC1021 is not
   supported: …`).
3. **Il salvataggio (decisione D1):** `QSAVE`, `SAVE` e `SAVEAS` di un disegno
   letto da un DWG (`raw().dwg` presente) si rifiutano subito, prima di
   chiedere il nome, con
   `Cannot save <nome>: saving a drawing read from a DWG file is not available yet.`
   Il disegno resta aperto e modificato. Lo stesso alla domanda «Save changes
   to …?» di `NEW`, `OPEN` di un altro file e della chiusura, se la risposta è
   *Yes*: il salvataggio non avviene e il comando si ferma come per un
   salvataggio non riuscito. Con la 0.8.4 la regola cade (avviso della D3).
   Il controllo è una funzione pubblica di `cmd`, perché l'interfaccia lo
   chieda **prima** della finestra di Salva con nome (PT29):

   ```cpp
   /// The message that refuses to save `document` as `name`, or nullopt when
   /// it can be saved (decision D1 of docs/tappe/0.8.3-dwg-lettura.md: a
   /// drawing read from a DWG is not saved before 0.8.4).
   [[nodiscard]] std::optional<std::string> saveRefusal(const core::Document& document,
                                                        std::string_view name);
   ```

   `SaveCommand::start` e la domanda «Save changes?» la usano; nessun altro
   codice ripete la regola.

## Regole della tappa che valgono qui

- Messaggi in inglese, nella forma di quelli che ci sono.
- File comuni: nessuno.

## Test richiesti

- `OPEN` di un DWG finto (un `FileAccess` di prova con i byte di
  `dwg-versioni-rifiutate`, o un file troncato): i messaggi; un `@sources/`
  DWG; un DXF letto come prima.
- Il rapporto con `report.raw` vuoto, con un tipo, con molti; il singolare.
- Con i soli grezzi `LAYER 12` e `LINE 20` del modello (PT10), in ordine
  `1 entity not supported: LINE 1`, `2 objects kept as DWG data: LAYER 1, LINE 1`,
  poi gli avvisi, fra cui
  `object 20 (LINE) kept as DWG data: LAYER 12 cannot be read`.
  Con la linea dentro un blocco manca la prima riga. Con il solo inserimento
  `DF` del modello reso grezzo dall'attributo `E2`, la prima riga è
  `1 entity not supported: INSERT 1`.
- `QSAVE`, `SAVE`, `SAVEAS` e la domanda di `NEW` su un documento con
  `raw().dwg`: il messaggio, il documento ancora modificato; `saveRefusal` con
  e senza `raw().dwg`.

## Fatto quando

- I casi di RT27 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/apertura/open-dwg/script.tgs
LINE
0,0
10,0

; cambia con #<issue di PT27>
OPEN
@sources/dwg-acis-2018
!report
OPEN
@sources/dwg-non-gestiti-2010
!report
LINE
0,0
10,0

QSAVE
OPEN
@sources/dwg-versioni-rifiutate-2004
!report
OPEN
@sources/dwg-blocchi-2018
!report
OPEN
@sources/dwg-quote-2010
!report
OPEN
@sources/dwg-testi-2013
!report
OPEN
@sources/dwg-ellissi-2018
```

Prima di PT27 `OPEN` c'è già e rifiuta un nome senza `.dxf` o `.cadx`: il
confine `; cambia con #<issue di PT27>` sta prima del primo `OPEN` di un DWG
(piano, «Casi che cambiano con i comandi»; ADR 0037, punto 5), e la riga
prima del confine si confronta già.

Righe del rapporto da controllare: in `messages:` le righe delle entità non
gestite e dei grezzi di `dwg-acis-2018` e `dwg-non-gestiti-2010` (le seconde a
tipi finiti: `ACAD_TABLE`, i grezzi della D4; nel 2010 anche i dizionari che
restano grezzi, se ce ne sono), il rifiuto di `QSAVE`, il messaggio della
versione rifiutata; `statistics:` e `entities:` del disegno aperto;
`documents:`. Con `dwg-blocchi`, `dwg-quote`, `dwg-testi` e `dwg-ellissi` le
righe che nessuna domanda su un disegno letto dà: `text styles:`,
`dimension styles:` e `blocks:` (le definizioni della tabella, con le loro
entità: anche il blocco con l'ellisse di `dwg-ellissi`), e gli `INSERT` e le
quote di `entities:`: sono la prova del passaggio nel modello di stili, stili
di quota e blocchi ordinari (RT13, RT14, RT17). Le ellissi di `dwg-ellissi` con
normale −Z hanno il centro e l'asse del file, non specchiati (`9E`:
`center=180.4,58.3`), e i parametri di un arco invertiti (ADR 0052, punto 1; il
codice è di [PT34](PT34-ellisse-normale-negativa.md), che RT27 aspetta); `AA` è
un'ellisse intera, senza `start` ed `end`. La grafica delle quote no:
la lettura la sposta dal blocco `*D` nella quota, e il rapporto non la
mostra; la prova `twin` senza `types=` di RT30 (PT18). In un secondo caso il nome `.dwg` di un file del caso
(un file `file=` troncato a 6 byte): `Cannot open …: damaged DWG file: the
file header is incomplete`. I casi finali con i gemelli interi non sono qui:
sono di RT30 ([PT30](PT30-tempo-e-grezzi.md)).

- **Strumenti:** `OPEN` con `@sources/` e il rapporto di `main`; i DWG nelle
  fonti da RT10.
- **Dipendenze:** PT27; i tipi decodificati di PT12–PT26 (nel «Dipende da» di
  PT27, e il RT lo dice nel caso); PT34, in «Dipende da» di RT27.
- **Fonte:** i grezzi per tipo dai risultati di dwg-analisi a `e8a419e` e
  dalla D4 (ADR 0062, punto 11); le entità non gestite dall'oracolo
  (`unhandled` sul gemello, chiesto mentre si scrive il caso e non lasciato in
  un caso a parte, che passerebbe già prima di `OPEN`); le righe di stili,
  stili di quota, blocchi ed entità dai gemelli, nel formato di `rapporto.md`.
- **Risposte condivise:** `messages:` di `OPEN` sui disegni DXF non cambia (la
  riga dei grezzi c'è solo per i DWG). Il messaggio dei tipi accettati cambia
  solo in `OPEN`. Cercato in tutti i casi già uniti
  (`only .cadx and .dxf files are supported`), lo hanno due casi:
  - `apertura/open-errori-e-limiti` **cambia**: RT27 lo mette in
    `in-attesa/0.8.3-RT27.txt` con il numero di PT27, aggiunge
    `; cambia con #<issue di PT27>` accanto a `; cambia con #570`, prima di
    `OPEN piano.dwg`, e ne aggiorna l'atteso: `piano.dwg`, che non c'è, dà
    l'errore del file che non esiste (`Cannot open piano.dwg: "piano.dwg":
    does not exist`, come `inesistente.dxf`), `senza-estensione` il nuovo
    elenco (`only .cadx, .dwg and .dxf files are supported.`);
  - `salvataggio/saveas-estensioni` **resta com'è**: in `SAVEAS`
    `progetto.dwg` dà ancora `only .cadx and .dxf files are supported.`
    (punto 1).
- **Regole già scritte:** ADR 0021 (comandi dei file); ADR 0062, punti 10 e
  12; PT7, punto 3 (i messaggi dei file danneggiati); la decisione D1.
