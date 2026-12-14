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

- `cmd/src/commands/file_commands.cpp`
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
   riga se non ce ne sono. Poi gli avvisi, come oggi. Gli errori di lettura con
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

## Regole della tappa che valgono qui

- Messaggi in inglese, nella forma di quelli che ci sono.
- File comuni: nessuno.

## Test richiesti

- `OPEN` di un DWG finto (un `FileAccess` di prova con i byte di
  `dwg-versioni-rifiutate`, o un file troncato): i messaggi; un `@sources/`
  DWG; un DXF letto come prima.
- Il rapporto con `report.raw` vuoto, con un tipo, con molti; il singolare.
- `QSAVE`, `SAVE`, `SAVEAS` e la domanda di `NEW` su un documento con
  `raw().dwg`: il messaggio, il documento ancora modificato.

## Fatto quando

- I casi di RT27 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/apertura/open-dwg/script.tgs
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
```

In un caso a parte, `casi/dwg/gemelli/domande.tgq`, i **casi finali** dei
criteri di chiusura: per ogni gruppo di `dwg/`, in 2010, 2013 e 2018,
`twin D T` **senza** `types=`, con le eccezioni dichiarate delle schede (`A7` di
`dwg-spline`, 280 e 281 di due varianti di `dwg-stile-tabella`) e i conteggi
`raw`, `not-in-dwg` e `dwg-only` dai risultati di dwg-analisi (come in RT10 e
RT20); `versions` fra le tre versioni di ogni gruppo; `raw` senza `types=`.
Ogni riga è già verificata dai RT dei tipi: qui si controlla che non resti
niente fuori, ed è il posto giusto perché RT27 viene dopo l'ultimo tipo.

Righe del rapporto da controllare: in `messages:` le righe delle entità non
gestite e dei grezzi di `dwg-acis-2018` e `dwg-non-gestiti-2010` (le seconde a
tipi finiti: `ACAD_TABLE`, i grezzi della D4; nel 2010 anche i dizionari che
restano grezzi, se ce ne sono), il rifiuto di `QSAVE`, il messaggio della
versione rifiutata; `statistics:` e `entities:` del disegno aperto;
`documents:`. E in un secondo caso il nome `.dwg` di un file del caso (un file
`file=` troncato a 6 byte): `Cannot open …: damaged DWG file: the file header
is incomplete`.

- **Strumenti:** `OPEN` con `@sources/` e il rapporto di `main`; i DWG nelle
  fonti da RT10.
- **Dipendenze:** PT27; i tipi decodificati di PT12–PT26 (nel «Dipende da» di
  PT27, e il RT lo dice nel caso).
- **Fonte:** i grezzi per tipo dai risultati di dwg-analisi a `e8a419e` e
  dalla D4 (ADR 0062, punto 11); le entità non gestite dall'oracolo sul gemello
  (`? unhandled`, in un caso a parte).
- **Risposte condivise:** `messages:` di `OPEN` sui disegni DXF non cambia (la
  riga dei grezzi c'è solo per i DWG). Il messaggio dei tipi accettati cambia:
  cercato in tutti i casi già uniti (`only .cadx and .dxf files are
  supported`), si aggiornano nella stessa pull request, con `; cambia con #<PT27>`.
- **Regole già scritte:** ADR 0021 (comandi dei file); ADR 0062, punti 10 e
  12; PT7, punto 3 (i messaggi dei file danneggiati); la decisione D1.
