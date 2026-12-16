# [0.8.3-PT29] `app` e `mcp`: i DWG nella finestra Apri, il Salva con nome rifiutato e il canale MCP

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** facile
- **Agente:** codex
- **Modello e impegno:** leggero; impegno basso
- **Riferimenti:** non servono: filtro, testi e rifiuto sopra `OPEN` e
  `SAVEAS`, che verificano RT27 e i test Qt e del canale
- **Dipende da:** PT27 (`OPEN` di un DWG e `cmd::saveRefusal`; dopo la
  revisione PT1 e `readDwg` di PT10): la finestra Apri offre i `.dwg` solo
  quando `OPEN` li apre
- **Modulo:** `app` e `mcp`: tre ritocchi piccoli sopra `OPEN` e `SAVEAS`,
  senza file in comune (piano, «Motivi»)
- **Da leggere:** [ADR 0041](../../adr/0041-documenti-e-ambienti.md), punto 7
  (i tipi di documento); [ADR 0051](../../adr/0051-canale-mcp-dell-assistente.md);
  `app/src/document_types.hpp` e `.cpp` (`DocumentType::extensions`, il tipo
  disegno), `app/src/main_window.cpp` (`chooseFile`, `saveDocument`,
  `saveDocumentAs`), `cmd/include/tg/cmd/commands/file_commands.hpp`
  (`saveRefusal`, PT27),
  `mcp/src/session_tools.cpp` (le descrizioni di `open` e `save_as`); la
  decisione D1 del piano

## File

- `app/src/document_types.hpp`, `app/src/document_types.cpp`
- `app/src/main_window.cpp` (`chooseFile`, la ricerca del tipo per
  estensione, la diagnosi di `openDocument` e `saveDocumentAs`)
- `mcp/src/session_tools.cpp`
- `tests/app/document_tabs_test.cpp` o il test dei tipi di documento, e
  `tests/mcp/session_test.cpp` (i casi nuovi)
- `tests/app/environments_test.cpp` (la diagnosi del menu Apri)

## Cosa fare

1. **`DocumentType::openExtensions`**: `QStringList openExtensions; ///<
   extensions the type opens but does not save yet ("dwg" until 0.8.4)`. Il
   tipo disegno ha `{"dwg"}`. La finestra Apri le offre (`DWG (*.dwg)`, dopo
   le altre del tipo, e nel filtro di tutti i file del tipo); la finestra
   Salva no. La ricerca del tipo per estensione le guarda tutte e due.
   Per un'estensione sconosciuta `MainWindow::openDocument` elenca in ordine
   per ogni tipo le sue `extensions` e poi le sue `openExtensions`. Restano
   invariati i messaggi di salvataggio. La 0.8.4 sposterà `dwg` fra `extensions`.
2. **Il tipo disegno apre un `.dwg`** con `OPEN`, come apre un `.dxf` (la
   lettura e i messaggi sono di PT27).
3. **Salva con nome dal menu (decisione D1):** `MainWindow::saveDocumentAs`
   chiede la finestra Salva **prima** di chiamare il comando, e potrebbe
   chiedere anche di sostituire un file: per un disegno letto da un DWG il
   rifiuto arriverebbe tardi, in `SaveCommand::start`. All'inizio di
   `saveDocumentAs`, prima della finestra, si chiede `cmd::saveRefusal`
   (PT27) sul documento della sessione: se rifiuta, il messaggio di PT27 si
   mostra come gli altri messaggi di avvio (`showStartMessage`), nessuna
   finestra si apre, niente si scrive, e la funzione dà `false`. Il menu Salva
   di un disegno che ha già un file passa da `saveWithType`, quindi dal
   comando, che rifiuta da sé (PT27); lo stesso la domanda «Save changes?»
   alla chiusura.
4. **MCP:** le descrizioni di `open` dicono `.dxf, .dwg or .cadx`; quelle del
   salvataggio restano `.dxf or .cadx`.

## Regole della tappa che valgono qui

- Nessuna logica nuova in `app`: legge e scrive solo attraverso `cmd` (ADR
  0041).
- File comuni: nessuno.

## Test richiesti

- Il filtro della finestra Apri con `*.dwg`, quello della finestra Salva senza;
  la ricerca del tipo per `dwg`.
- `EnvironmentsTest.AFileOfAnExtensionNoTypeHasOpensNothing`: per `notes.txt`
  nessuna apertura e una sola riga
  `Cannot open %1: only .cadx, .dxf, .dwg and .tgtest files are supported.`
  con il percorso al posto di `%1`.
- Salva con nome dal menu su un disegno con `raw().dwg`: il messaggio, nessuna
  finestra (il test conta le chiamate alla finestra), il file non scritto;
  su un disegno letto da un DXF la finestra si apre come oggi.
- La descrizione dello strumento `open` del canale.

## Fatto quando

- I test passano; la CI è verde.
