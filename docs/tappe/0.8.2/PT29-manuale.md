# [0.8.2-PT29] Manuale e catalogo di parità della tappa

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** facile
- **Agente:** codex
- **Modello e impegno:** leggero; impegno basso
- **Riferimenti:** non servono: documentazione
- **Dipende da:** PT28
- **Modulo:** `docs/manuale`, `docs/parita`
- **Da leggere:** la scheda della 0.8.1 [PT38](../0.8.1/PT38-manuale.md); gli
  ADR [0059](../../adr/0059-spline.md) e
  [0060](../../adr/0060-curve-nei-comandi-di-modifica.md)

## File

- `docs/manuale/` (le pagine dei comandi)
- `docs/parita/comandi.md`

## Cosa fare

1. Nel manuale: `SPLINE` (i due metodi, le tre parametrizzazioni, la
   tolleranza), `SPLINEDIT` (con *Refine* e *Move vertex*, e la nota sui nomi
   della versione con l'interfaccia di AutoCAD, *Edit vertex*), `BREAK`,
   `LENGTHEN`; ellissi e spline in `TRIM`, `EXTEND`, `OFFSET`, `FILLET`,
   `JOIN` ed `EXPLODE`; gli snap sulla spline (i retini con lati curvi sono
   passati alla 0.8.5 con D9). Le differenze scritte negli ADR: la spline
   dell'`OFFSET` è approssimata entro la tolleranza; con una tolleranza di
   passaggio i punti di controllo possono differire da quelli di AutoCAD (D3);
   *Fit data* di `SPLINEDIT` più semplice (D18: solo con i punti di
   passaggio, uno spigolo per volta, i nodi del metodo dopo *Add*); i pezzi di
   `BREAK` senza punti di passaggio (D15).
2. Nel catalogo di parità: le righe della 0.8.2 da «assente» a «presente», con
   ciò che resta fuori (*Object*, il menu dei grip, `BLEND`, le spline 3D).

## Regole della tappa che valgono qui

- Nessuna.

## Test richiesti

- Nessuno; `scripts/controlla.sh --solo formato`.

## Fatto quando

- Ogni comando nuovo è nel manuale e nel catalogo; la CI è verde.
