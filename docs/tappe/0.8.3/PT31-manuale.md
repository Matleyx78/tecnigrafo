# [0.8.3-PT31] Manuale e catalogo di parità della tappa

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** facile
- **Agente:** codex
- **Modello e impegno:** leggero; impegno basso
- **Riferimenti:** non servono: documentazione
- **Dipende da:** PT27, PT28, PT29, PT30
- **Modulo:** `docs/manuale`, `docs/parita`
- **Da leggere:** la scheda della 0.8.2 [PT29](../0.8.2/PT29-manuale.md);
  l'[ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md); le schede
  [PT27](PT27-open.md), [PT28](PT28-insert-dwg.md) e [PT29](PT29-app-mcp.md);
  `docs/formati/dwg.md` (PT30)

## File

- `docs/manuale/comandi.md` (e le altre pagine del manuale che parlano dei
  file)
- `docs/parita/comandi.md`

## Cosa fare

1. Nel manuale: `OPEN` di un DWG 2010, 2013 e 2018, le versioni rifiutate e
   che cosa fare (salvarle in DWG 2010 o più recente, o in DXF); il rapporto
   delle entità non gestite e degli oggetti tenuti come dati DWG; che un
   disegno letto da un DWG nella 0.8.3 non si salva (D1) e che il salvataggio
   arriva con la 0.8.4; `-INSERT` di un DWG e la domanda sulle entità che non
   si possono portare (D2); le spline per punti di passaggio, che da un DWG
   tengono i loro punti (2026-12-14); il rimando alla lista dei grezzi di
   `docs/formati/dwg.md`.
2. Nel catalogo di parità: `OPEN` e `INSERT` con il DWG in lettura; il
   riepilogo; `SAVE`, `QSAVE` e `SAVEAS` restano senza DWG fino alla 0.8.4.

## Regole della tappa che valgono qui

- Nessuna.

## Test richiesti

- Nessuno; `scripts/controlla.sh --solo formato`.

## Fatto quando

- Manuale e catalogo dicono quello che la tappa fa; la CI è verde.
