# [0.8.2-PT9] `render`: la spline nella vista, con i tipi di linea

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: si vede solo nelle immagini; pittore di prova,
  prova manuale
- **Dipende da:** PT6
- **Modulo:** `render`
- **Da leggere:** [ADR 0059](../../adr/0059-spline.md), punto 2 (decisione D1);
  [ADR 0052](../../adr/0052-ellisse.md), punto 3;
  [ADR 0036](../../adr/0036-tolleranze-di-tecnigrafo.md), punto 3 (tolleranze
  in pixel); `render/src/generated_drawing.cpp` e `.hpp` (`ellipsePoints`,
  `isFullEllipse`, `dashedCurve`: l'ellisse fa già così);
  `core/include/tg/core/spline.hpp` (`domain`, `pointAt`, di PT6)

## File

- `render/src/generated_drawing.cpp`, `render/src/generated_drawing.hpp`
- `tests/render/spline_drawing_test.cpp` (nuovo), `tests/CMakeLists.txt` (file
  comune)

## Cosa fare

1. **I punti per lo schermo:**

   ```cpp
   /// The continuous branches of `spline` in drawing coordinates, in domain
   /// order and close enough for the screen: on every non-empty knot span, as
   /// many steps as its control polygon needs for the chord error to stay
   /// within `maxChordError`, at most kMaxSplineSegments in all. An internal
   /// knot whose multiplicity is greater than the degree ends one branch and
   /// starts another; both one-sided values from core::pointAt are included.
   /// Every other knot value occurs in its branch. For drawing only
   /// (docs/adr/0059, point 2).
   [[nodiscard]] std::vector<std::vector<core::Vec2>> splinePoints(
       const core::Spline& spline, double maxChordError);
   ```

   Il numero di passi di un intervallo viene dalla lunghezza del suo poligono
   di controllo e dalla tolleranza (una stima prudente, come per l'ellisse:
   scritta nel commento). Il risultato ha un tratto distinto per ogni ramo
   continuo: a un nodo discontinuo conserva entrambi i limiti e non inserisce
   una corda fra loro. Ogni spezzata è aperta; una spline chiusa si chiude da
   sé, perché l'ultimo punto del suo tratto è il primo.
2. **Disegno:** la spline come i tratti separati dei suoi punti, senza linee
   fra rami, nella vista e nell'anteprima dei comandi; **tipi di linea** su
   ciascun tratto, come `dashedCurve` fa per l'ellisse (il motivo corre sui vertici, quindi
   lungo
   la lunghezza d'arco a meno della tolleranza in pixel). Con la scala del tipo
   di linea e la scala globale come le altre curve.
3. Niente altro in `render`: i grip e lo snap della spline arrivano dopo il
   contratto.

## Regole della tappa che valgono qui

- La valutazione è quella di `core::pointAt`, compreso il sovraccarico per i
  due lati dei nodi discontinui (PT6): `render` non ha un suo de Boor.
- File comuni: `tests/CMakeLists.txt`.

## Test richiesti

- `spline_drawing_test.cpp`, con il pittore di prova: S1 di
  `autocad-spline-passaggi` (dati copiati) ha come primo e ultimo punto il
  primo e l'ultimo punto di controllo, e i suoi punti stanno entro la
  tolleranza dalla curva calcolata con `pointAt` in punti intermedi; VC si
  chiude; il numero di punti cresce quando la tolleranza cala e non supera il
  massimo; C1 di `autocad-curve-tipi-linea` con `TRATTO` dà tratti di 5 e
  vuoti di 2 lungo la spezzata; la spline di grado 1 con nodi
  `0,0,1,1,2,2` e controlli `(0,0),(1,0),(10,0),(11,0)` disegna due tratti,
  terminando il primo in `(1,0)` e iniziando il secondo in `(10,0)`, senza
  corda fra i due e col tipo di linea applicato separatamente.

## Fatto quando

- I test passano; la CI è verde; la prova manuale (punto 1 del piano) lo
  mostra.
