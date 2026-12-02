# [0.8.2-PT6] `core`: la `SPLINE` nel modello

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** non servono: nessun lettore e nessun comando crea ancora
  spline; i casi arrivano con RT8 (lettura, trasformazioni, `EXPLODE` degli
  inserimenti) e RT10; test di unità
- **Dipende da:** PT1 (revisione delle interfacce), PT5
- **Modulo:** `core`
- **Da leggere:** [ADR 0059](../../adr/0059-spline.md), punti 1–4;
  [ADR 0052](../../adr/0052-ellisse.md), punti 2–4, e
  `core/include/tg/core/ellipse.hpp`, `core/src/ellipse.cpp` (come è fatta
  l'ellisse, che la spline imita); `core/include/tg/core/generated.hpp`
  (`transformedShape`), `core/src/generated.cpp` (`transformedConic`),
  `core/src/explode.cpp` (`explodeAffine`), `core/include/tg/core/text_affine.hpp`
  (`similarityOf`), `core/include/tg/core/math.hpp` (`hypot`);
  [dxf-di-prova.md](dxf-di-prova.md), «Che cosa si è visto nei disegni»; la
  scheda [PT5](PT5-scheletro.md) (il tipo); le schede sorelle
  [PT8](PT8-spline-dxf.md) e [PT9](PT9-spline-render.md), che usano queste
  funzioni

## File

- `core/include/tg/core/spline.hpp`, `core/src/spline.cpp`
- `core/src/generated.cpp` (la parte di `transformedShape` per la spline)
- `tests/core/spline_test.cpp` (nuovo), `tests/CMakeLists.txt` (file comune)

## Cosa fare

1. **Valida** (ADR 0059, punto 1): `supported(const Spline&)` è vero quando
   il grado è da 1 a 10; i punti di controllo sono almeno grado + 1; i nodi
   sono tanti quanti punti di controllo più grado più 1, finiti e non
   decrescenti, e `knots[degree] < knots[controlPoints.size()]`; `weights` è
   vuoto oppure ha un peso per punto, finito e maggiore di 0; ogni coordinata,
   tangente, tolleranza e la Z sono finite. Normale e Z dei singoli punti le
   controlla il lettore (PT8), che decide che cosa resta non gestito. Il
   segnale razionale e i pesi possono non concordare: qualsiasi vettore di
   pesi valido si conserva e si usa anche senza il bit 4; i segnali descrivono
   il file e non cambiano la curva.
2. **Valutazione per lo schermo** (ADR 0059, punto 2; decisione D1):

   ```cpp
   /// The parameter range of the curve: knots[degree] to
   /// knots[controlPoints.size()]. Precondition: supported(spline).
   [[nodiscard]] std::array<double, 2> domain(const Spline& spline);

   /// The side from which to evaluate an internal knot.
   enum class KnotSide { Before, After };
   /// The point of parameter `u`, clamped into domain(), by de Boor's
   /// algorithm in homogeneous coordinates (weights, when there are any).
   /// For drawing on screen only (docs/adr/0059, point 2): no selection, snap
   /// or command decides with it. Precondition: supported(spline).
   [[nodiscard]] Vec2 pointAt(const Spline& spline, double u);
   /// The one-sided value at `u`: Before uses the last non-empty knot span
   /// ending at an internal knot, After the first one beginning there. Away
   /// from an internal knot both sides equal pointAt(). For drawing only,
   /// with the same precondition as pointAt().
   [[nodiscard]] Vec2 pointAt(const Spline& spline, double u, KnotSide side);
   ```

   Con `u` uguale alla fine del dominio vale l'ultimo intervallo non vuoto; una
   spline agganciata dà nei due estremi il primo e l'ultimo punto di
   controllo, bit per bit. Un nodo interno è discontinuo quando la sua
   molteplicità è maggiore del grado; PT9 usa i due lati di `pointAt` per
   conservare esattamente entrambi i limiti.
3. **Togliere i punti di passaggio** (ADR 0059, punto 4):

   ```cpp
   /// The spline without its fit data, as AutoCAD drops it: no fit points,
   /// tangents or fit tolerance, and none of bits 1024, 32, 64 and 128 in
   /// flags; fitByTecnigrafo false; knots, control points and weights
   /// unchanged.
   [[nodiscard]] Spline withoutFitData(Spline spline);
   ```
4. **Trasformazioni** (ADR 0059, punto 4; decisione D4):

   ```cpp
   /// The spline that the affine map `m` makes of `spline`: the control
   /// points mapped; under a similarity (similarityOf) also the fit points,
   /// and the tangents through the linear part, made unit vectors again with
   /// hypot; under any other map withoutFitData(), which removes only the
   /// four fit-data bits and leaves every other, including unknown, flag.
   /// Weights are always unchanged; flags are unchanged only under a
   /// similarity. Knots are unchanged too, except that a similarity of scale s
   /// multiplies by s the knots of a spline that keeps fit points and has
   /// kSplineKnotsChord, as AutoCAD writes them (docs/adr/0059, point 4).
   /// Precondition: supported(spline).
   [[nodiscard]] Spline transformed(const Spline& spline, const Transform2D& m);
   /// The same under a similarity known as such (the commands): fit data
   /// kept, through similarity.matrix(), without asking similarityOf.
   [[nodiscard]] Spline transformed(const Spline& spline, const Similarity& similarity);
   ```

   `transformedShape` (`generated.cpp`) manda la spline per questa funzione
   sotto ogni mappa, come l'ellisse; una mappa singolare non dà niente.
   `transformedOf` (le similitudini dei comandi) e `explodeAffine` (gli
   inserimenti con scala non uniforme, che passano da `transformedShape`) la
   usano senza righe proprie. Esplodendo un inserimento a scala 1 la spline
   tiene i punti di passaggio (`autocad-break-lengthen`; decisione D4
   corretta il 2026-12-01): `explodeInsert` non ha righe proprie per la
   spline.
5. **Prima del contratto** (ADR 0059, punto 3; decisione D2), le funzioni per
   tipo di PT5 fanno così:
   - `boundingBox` e `extentOf`: l'ingombro dei punti di controllo (contiene la
     curva, perché i pesi sono positivi); `generateOf` dà la spline com'è, con
     le proprietà effettive, come l'ellisse;
   - `isInsideOf`: vero quando l'ingombro dei punti di controllo sta nel
     rettangolo, bordi compresi;
   - `distanceOf` restituisce l'infinito e `intersectsOf` falso: niente clic e
     niente attraversamento, come l'ellisse prima del suo contratto;
   - nessun punto di snap e nessun grip (`gripPointsOf` vuoto,
     `moveGripOf` senza grip);
   - `transformedOf`: `transformed` con la `Similarity`, nessun rifiuto.

   Le cambiano PT13 (selezione e snap) e PT17 (grip), sul contratto di
   solid-space.
6. `supported` diventa vero: da qui `Document` accetta spline, ma nessun
   lettore né comando le crea ancora (PT8, PT10).

## Regole della tappa che valgono qui

- Niente funzioni trigonometriche né `sqrt` di `<cmath>` dove `math.hpp` ha
  le sue (`hypot`).
- La valutazione serve solo allo schermo (D1): nessuna decisione la usa, e il
  commento di `pointAt` lo dice.
- File comuni: `tests/CMakeLists.txt`.

## Test richiesti

- `spline_test.cpp`:
  - `supported` vero per le spline dei file di prova (S1, V5, R1, VC, G1, con
    i loro dati copiati) e falso per ogni condizione del punto 1, una per
    volta;
  - `domain` di una spline agganciata e di una con nodi non agganciati;
  - `pointAt`: agli estremi di S1 il primo e l'ultimo punto di controllo bit
    per bit; la quadratica di grado 2, nodi `0,0,0,1,1,1`, controlli
    `(1,0),(1,1),(0,1)`, pesi `1,√2/2,1` e `70=8` è supportata e a `u=0.5`
    dà `(√2/2,√2/2)` entro 1e-15, non `(0.75,0.75)`; G1 (grado 1) dà i
    vertici ai nodi; la spline discontinua di grado 1, nodi
    `0,0,1,1,2,2`, controlli `(0,0),(1,0),(10,0),(11,0)`, a `u=1` dà
    `(1,0)` con `KnotSide::Before` e `(10,0)` con `KnotSide::After`;
  - `withoutFitData` su S2 (tangenti e tolleranza) e su K2 (bit 64 e 1024);
  - `transformed`: una rotazione di S2 conserva nodi e punti di passaggio e
    ruota le tangenti; uno specchio le riflette; `SCALE` 1,37 di SF di
    `autocad-break-lengthen` dà i suoi nodi moltiplicati (0 → 83,4574) e SV gli
    stessi nodi; la scala `(2, 1)` della spline per
    passaggi del blocco `SPLINE_BLK` di `autocad-spline-blocco`, spostata in
    60,50, dà quella esplosa di I2 (stessi nodi, `70` 8, nessun punto di
    passaggio); verificare esplicitamente `70=1064` prima e `70=8` dopo la
    scala non uniforme, con nodi invariati, mentre una similitudine conserva
    tutti i segnali;
  - `transformedShape` con una mappa singolare non dà niente;
  - finestra e ingombro dell'inviluppo; distanza infinita.

## Fatto quando

- I test di unità passano; la CI è verde, con tutti i casi di verifica
  invariati.
