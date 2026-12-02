# [0.8.2-PT24] `app`: la spline nel pannello Proprietà

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: la logica è nel modello di `core`, già
  verificato da RT23; test Qt e prova manuale
- **Dipende da:** PT23
- **Modulo:** `app`
- **Da leggere:** [ADR 0059](../../adr/0059-spline.md), punto 7; la scheda
  [PT23](PT23-proprieta.md) (le proprietà, in ordine); la scheda della 0.8.1
  [PT25](../0.8.1/PT25-pannello.md) (come il pannello mostra le proprietà dei
  tipi della 0.8); `app/src/property_grid.hpp` e `.cpp` (il vertice corrente
  di polilinee e `SOLID`), `app/src/properties_panel.cpp`, `app/src/cad_view.hpp`
  (`m_currentVertex`, il segno del vertice corrente)

## File

- `app/src/property_grid.hpp`, `app/src/property_grid.cpp`
- `app/src/properties_panel.hpp`, `app/src/properties_panel.cpp` (se il segno
  del vertice corrente passa da lì)
- `tests/app/properties_panel_test.cpp` (le righe nuove)

## Cosa fare

Il gruppo Geometria di una spline mostra le proprietà di `core::ownProperties`
(PT23), come per gli altri tipi della 0.8, con i nomi del pannello di AutoCAD
e due righe sfogliabili come per le polilinee e `SOLID`:

- **Dati:** *Method*, *Degree*, *Closed*, *Knot parameterization*, *Fit
  tolerance*, *Start tangent* e *End tangent* (X e Y), le ultime quattro solo
  quando ci sono; *Length* e *Area* in sola lettura.
- **Control Vertices:** *Current Vertex* con le frecce, poi *Vertex X*, *Vertex
  Y* e *Weight* del vertice scelto (`controlK` e `weightK` di PT23), modificabili.
- **Fit Points:** con i punti di passaggio, *Current fit point* con le frecce,
  poi *Fit point X* e *Fit point Y* (`fitK`), modificabili.
- Il vertice e il punto di passaggio correnti si segnano nella vista come il
  vertice corrente di una polilinea (`m_currentVertex`); sfogliare uno dei due
  sposta il segno su quello.
- Una proprietà in sola lettura per PT23 (tutte, per una spline che
  solid-space rifiuta, D12) non si modifica; un rifiuto di `withOwnProperty`
  lascia il valore com'era, come oggi.

## Regole della tappa che valgono qui

- Il pannello non calcola niente: valori e rifiuti vengono da `core` (PT23).
- `app/src/builtin_actions.cpp` lo cambia solo PT28.

## Test richiesti

- `properties_panel_test.cpp`: le righe di una spline per passaggi (con i
  punti di passaggio) e di una per vertici (senza), con le frecce che si
  fermano al primo e all'ultimo punto; una modifica di *Vertex X*, di
  *Weight* e di *Closed*; una spline rifiutata (tutto in sola lettura).

## Fatto quando

- I test passano; la prova manuale del piano (sezione 7, passo 2) è possibile.
- La CI è verde.
