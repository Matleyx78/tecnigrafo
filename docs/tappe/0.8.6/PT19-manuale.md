# [0.8.6-PT19] Manuale e catalogo di parità della tappa

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** facile
- **Agente:** codex
- **Modello e impegno:** leggero; impegno basso
- **Riferimenti:** non servono: documentazione
- **Dipende da:** PT16, PT18, PT21
- **Modulo:** `docs/manuale`, `docs/parita`
- **Da leggere:** la scheda [0.8.2-PT29](../0.8.2/PT29-manuale.md);
  [ADR 0064](../../adr/0064-punti-e-rette-illimitate.md); il piano, «Decisioni del
  responsabile»

## File

- `docs/manuale/` (le pagine dei comandi)
- `docs/parita/comandi.md`

## Cosa fare

1. Nel manuale i 18 comandi, `PDMODE`, `PDSIZE`, lo snap *Nodo* e le rette nei
   comandi di modifica. Le differenze scelte: `PAN` a due punti, `REVCLOUD` con
   archi sempre regolari (in AutoCAD `REVCLOUDARCVARIANCE` a 0) e senza mano libera, `ARRAY` senza *Path*, `MATCHPROP` senza
   *Settings*, *Thickness* e trasparenza, `STRETCH` che stira anche i retini non
   associativi e sposta il testo di una quota senza la sua linea, niente comandi
   trasparenti.
2. Nel catalogo di parità: le 18 righe da «assente» a «presente» o «completo», con
   ciò che resta fuori; le larghezze delle polilinee ora disegnate; il riepilogo.

## Regole della tappa che valgono qui

- Nessuna.

## Test richiesti

- Nessuno; `scripts/controlla.sh --solo formato`.

## Fatto quando

- Ogni comando nuovo è nel manuale e nel catalogo; la CI è verde.
