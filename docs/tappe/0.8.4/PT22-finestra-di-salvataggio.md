# [0.8.4-PT22] `app`: salvare in DWG dalla finestra, e il formato dei disegni nuovi

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: interfaccia sopra comandi verificati; test Qt e prova manuale
- **Dipende da:** PT20, #1366
- **Modulo:** `app`
- **Da leggere:** [ADR 0021](../../adr/0021-comandi-dei-file.md); [ADR 0041](../../adr/0041-documenti-e-ambienti.md), punto 3; `app/src/document_types.cpp`, `app/src/main_window.cpp` (`chooseFile`, `saveDocumentAs`), `app/src/settings_dialog.cpp`; le schede [PT7](PT7-avviso-di-perdita.md) e [PT20](PT20-comandi-di-salvataggio.md)

## File

- `app/src/document_types.cpp`, `app/src/document_types.hpp`
- `app/src/main_window.cpp`, `app/src/main_window.hpp`
- `app/src/settings_dialog.cpp`, `app/src/settings_dialog.hpp`
- `cmd/src/commands/file_commands.cpp` e la sua intestazione (solo per togliere
  `saveRefusal`, che nessuno chiama più)
- `tests/app/file_menu_test.cpp`, `tests/app/environments_test.cpp`, e il test della
  finestra delle impostazioni

## Cosa fare

1. **Salva con nome** ha un filtro per formato, in quest'ordine: `DWG 2018 (*.dwg)`,
   `DWG 2013 (*.dwg)`, `DWG 2010 (*.dwg)`, `DXF (*.dxf)`, `Tecnigrafo (*.cadx)`. Il
   filtro scelto dà l'estensione e, per un DWG, la versione: la finestra risponde da sola
   alla domanda della versione di PT20. Un DXF e un `.cadx` si scrivono nella versione
   letta, 2018 per un disegno nuovo ([F15](../fuori-tappa/F15-salvare-nella-versione-letta.md),
   #1443): la finestra non la sceglie.
2. **Il filtro proposto** (D9): `DWG 2018` per un disegno aperto da un DWG, `DXF` da
   un DXF, `.cadx` da un `.cadx`; per un disegno nuovo quello dell'impostazione.
3. **L'impostazione** «Formato dei disegni nuovi» nella finestra delle impostazioni, con
   gli stessi cinque valori e `.cadx` come valore iniziale, in `QSettings`
   (`files/newDrawingFormat`). Un valore sconosciuto vale `.cadx`.
4. **L'avviso di perdita** è una finestra con tutti i messaggi di perdita del
   comando (oggetti omessi per tipo, stili di tabella ridotti e, da
   [PT24](PT24-da-dxf-a-dwg.md), testi in forma semplice per tipo) e due
   bottoni, *Save* e *Cancel*, con *Cancel* predefinito. Risponde alla domanda
   di PT7; non la anticipa mai.
5. `asksToReplace` riconosce solo la domanda della sostituzione, come oggi: un'altra
   domanda sconosciuta annulla il salvataggio e lo dice.
6. Il titolo, i file recenti e la chiusura con modifiche valgono per un DWG come per gli
   altri formati.

## Regole della tappa che valgono qui

- `main_window.cpp` lo cambia anche 0.8.6-PT4 (#1366): per questo la dipendenza.
- Testi dell'interfaccia in inglese con `tr()`, come gli altri.

## Test richiesti

- Ogni filtro dà l'estensione e la risposta giusta alla domanda della versione, contro un
  comando di prova: non serve un DWG scritto.
- **File scritto davvero**, con ciò che c'è da PT20: un DWG non modificato nella sua
  versione, un DXF 2000 che resta 2000, un disegno nuovo in DXF 2018, un `.cadx`. Un
  disegno nuovo salvato in DWG dà ancora l'errore di `writeDwg`, che la finestra mostra:
  la scrittura la provano PT24 e la prova manuale, passo 4.
- L'impostazione salvata e riletta, e un valore rovinato.
- L'avviso: *Save*, *Cancel*, `Esc`; niente avviso per un disegno senza grezzi.
- `Ctrl+S` su un DWG aperto: nessuna finestra, stessa versione.

## Fatto quando

- I test Qt passano su Linux e Windows; la prova manuale ha i suoi passi (piano, sezione 7).
