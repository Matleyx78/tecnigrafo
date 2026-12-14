# [0.8.3-PT29] `app` e `mcp`: i DWG nella finestra Apri e nel canale MCP

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** facile
- **Agente:** codex
- **Modello e impegno:** leggero; impegno basso
- **Riferimenti:** non servono: filtro e testi sopra `OPEN`, che verificano
  RT27 e i test Qt e del canale
- **Dipende da:** PT1 (revisione delle interfacce), PT10 (`readDwg`)
- **Modulo:** `app` e `mcp`: due ritocchi piccoli sopra `OPEN`, senza file in
  comune (piano, «Motivi»)
- **Da leggere:** [ADR 0041](../../adr/0041-documenti-e-ambienti.md), punto 7
  (i tipi di documento); [ADR 0051](../../adr/0051-canale-mcp-dell-assistente.md);
  `app/src/document_types.hpp` e `.cpp` (`DocumentType::extensions`, il tipo
  disegno), `app/src/main_window.cpp` (`chooseFile`),
  `mcp/src/session_tools.cpp` (le descrizioni di `open` e `save_as`); la
  decisione D1 del piano

## File

- `app/src/document_types.hpp`, `app/src/document_types.cpp`
- `app/src/main_window.cpp` (solo `chooseFile` e la ricerca del tipo per
  estensione)
- `mcp/src/session_tools.cpp`
- `tests/app/document_tabs_test.cpp` o il test dei tipi di documento, e
  `tests/mcp/session_test.cpp` (i casi nuovi)

## Cosa fare

1. **`DocumentType::openExtensions`**: `QStringList openExtensions; ///<
   extensions the type opens but does not save yet ("dwg" until 0.8.4)`. Il
   tipo disegno ha `{"dwg"}`. La finestra Apri le offre (`DWG (*.dwg)`, dopo
   le altre del tipo, e nel filtro di tutti i file del tipo); la finestra
   Salva no. La ricerca del tipo per estensione le guarda tutte e due. La 0.8.4
   sposterà `dwg` fra `extensions`.
2. **Il tipo disegno apre un `.dwg`** con `OPEN`, come apre un `.dxf` (la
   lettura e i messaggi sono di PT27).
3. **MCP:** le descrizioni di `open` dicono `.dxf, .dwg or .cadx`; quelle di
   `save_as` restano `.dxf or .cadx`.

## Regole della tappa che valgono qui

- Nessuna logica nuova in `app`: legge e scrive solo attraverso `cmd` (ADR
  0041).
- File comuni: nessuno.

## Test richiesti

- Il filtro della finestra Apri con `*.dwg`, quello della finestra Salva senza;
  la ricerca del tipo per `dwg`.
- La descrizione dello strumento `open` del canale.

## Fatto quando

- I test passano; la CI è verde.
