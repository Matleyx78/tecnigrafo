# [0.8.2-PT5] `core`: scheletro della `SPLINE`

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** non servono: nessun lettore e nessun comando crea ancora
  spline; test di unità, casi di verifica invariati
- **Dipende da:** PT1 (revisione delle interfacce)
- **Modulo:** `core` (più le righe delle visite negli altri moduli, perché
  compilino)
- **Da leggere:** [ADR 0059](../../adr/0059-spline.md), punto 1;
  [ADR 0044](../../adr/0044-entita-composte-e-geometria-generata.md), punti 1
  e 2; [ADR 0004](../../adr/0004-modello-geometrico-2d.md);
  `core/include/tg/core/ellipse.hpp` e `solid.hpp` (le funzioni per tipo, come
  le ha l'ellisse), `entity_record.hpp`, `generated.hpp`, `document.hpp`;
  la scheda della 0.8 [PT6](../0.8/PT6-scheletro-core.md), punti 2 e 4 (come
  si aggiunge un tipo non ancora realizzato); la scheda sorella
  [PT6](PT6-spline-core.md), che realizza il tipo

## File

- `core/include/tg/core/spline.hpp`, `core/src/spline.cpp` (nuovi)
- `core/include/tg/core/entity_record.hpp`, `core/include/tg/core/generated.hpp`,
  `core/include/tg/core/document.hpp`, `core/src/document.cpp`
- le visite di `core`: `core/src/generated.cpp`, `proximity.cpp`,
  `snap_points.cpp`, `grips.cpp`, `similarity.cpp`, `dashes.cpp`,
  `explode.cpp`, `insert.cpp`, `document_query.cpp`, `entity_properties.cpp`
- le righe che fanno compilare le altre visite, senza comportamento nuovo:
  `render/src/generated_drawing.cpp`, `render/src/scene_renderer.cpp`,
  `render/src/linework.cpp`, `script/src/report.cpp`,
  `script/src/question_table.cpp`, `script/src/property_questions.cpp`,
  `script/src/new_entities_format.cpp`, `io/src/dxf_entities.cpp`, e ogni altra
  visita che senza il tipo nuovo non compila
- `core/CMakeLists.txt` (file comune)
- `tests/core/spline_skeleton_test.cpp` (nuovo), `tests/CMakeLists.txt` (file
  comune)

Sono più di quindici file, ma quasi tutti con una riga: è lo scheletro, come
PT6 della 0.8, e toglie questi file dalle catene del resto della tappa.

## Cosa fare

1. **Il tipo** (ADR 0059, punto 1), in `spline.hpp`:

   ```cpp
   /// Bits of group 70 of a SPLINE (docs/adr/0059, point 1). The model keeps
   /// the whole value: bits it does not name are written back as read.
   inline constexpr std::uint32_t kSplineClosed = 1;
   inline constexpr std::uint32_t kSplinePeriodic = 2;
   inline constexpr std::uint32_t kSplineRational = 4;
   inline constexpr std::uint32_t kSplinePlanar = 8;
   inline constexpr std::uint32_t kSplineLinear = 16;
   inline constexpr std::uint32_t kSplineKnotsChord = 32;
   inline constexpr std::uint32_t kSplineKnotsSquareRoot = 64;
   inline constexpr std::uint32_t kSplineKnotsUniform = 128;
   inline constexpr std::uint32_t kSplineFitMethod = 1024;

   /// DXF SPLINE in the plane (docs/adr/0059). The curve is the NURBS of
   /// `degree` given by knots, controlPoints and weights; the fit data say how
   /// it was made.
   struct Spline {
       int degree{3};                       ///< 71, 1 to 10
       std::uint32_t flags{kSplinePlanar};  ///< 70, every bit kept
       std::vector<double> knots;           ///< 72 and 40, in file order
       std::vector<Vec2> controlPoints;     ///< 73 and 10/20
       std::vector<double> weights;         ///< 41: empty, or one per control point
       std::vector<Vec2> fitPoints;         ///< 74 and 11/21
       std::optional<Vec2> startTangent;    ///< 12/22, as in the file
       std::optional<Vec2> endTangent;      ///< 13/23, as in the file
       double knotTolerance{1e-9};          ///< 42, AutoCAD's value
       double controlTolerance{1e-10};      ///< 43
       std::optional<double> fitTolerance;  ///< 44, present with fit data
       double z{0.0};                       ///< 30 and 31: the common Z
       /// Not in the file: the control points were interpolated by
       /// Tecnigrafo with a fit tolerance above 0 (decision D11): the DXF
       /// writer leaves the fit data out, so that AutoCAD keeps this curve.
       bool fitByTecnigrafo{false};

       friend bool operator==(const Spline&, const Spline&) = default;
   };
   ```

2. **Nei variant.** `Entity` diventa `std::variant<Polyline, Line, Circle,
   Arc, Text, Solid, Ellipse, MText, AttributeDefinition, Insert, Dimension,
   Hatch, Spline>`; `GeneratedShape` riceve `Spline` dopo `Ellipse`. I tipi
   che oggi restano fuori dalle forme che rispondono da sé (`kShapeOfItsOwn`
   in `generated.cpp`) ricevono la spline accanto a `Solid` ed `Ellipse`.
3. **Tipo non ancora realizzato** (ADR 0044, punto 1): `bool supported(const
   Spline&)` restituisce `false`; la cambia PT6. Ogni funzione per tipo ha la
   precondizione `supported` e un corpo che non è mai raggiunto, come quelle
   dell'ellisse in `ellipse.hpp`: `boundingBox`, `distanceOf`, `isInsideOf`,
   `intersectsOf`, `appendSnapPointsOf` (forma), `generateOf`, `extentOf`,
   `distanceOf`, `isInsideOf`, `intersectsOf`, `appendOwnSnapPointsOf`,
   `transformedOf`, `gripPointsOf`, `moveGripOf` (entità). Le firme sono quelle
   dell'ellisse con `const Spline&`.
4. **Le visite.** Ogni visita di `Entity` o di `GeneratedShape` tratta la
   spline come un tipo che non c'è ancora: in `core` chiama le funzioni del
   punto 3; negli altri moduli una riga senza comportamento (il rapporto e il
   lettore delle domande la scrivono con PT7, il codec DXF con PT8, il disegno
   con PT9). `entityTypeName` dà `"SPLINE"`, il nome DXF, come per gli altri
   tipi (il `static_assert` di `entity_properties.cpp`, #913).

## Regole della tappa che valgono qui

- Nessun comportamento nuovo: nessun caso di verifica cambia, e una spline nei
  file resta non gestita fino a PT8.
- File comuni: `core/CMakeLists.txt`, `tests/CMakeLists.txt`. Gli altri file
  di questa scheda, dopo il merge, sono di PT6–PT9.

## Test richiesti

- `spline_skeleton_test.cpp`: una `Spline` predefinita non è supportata e
  `isSupported` lo dice; l'uguaglianza confronta ogni campo; `entityTypeName`
  dà `"SPLINE"`; il variant ha il tipo all'indice dopo `Hatch`.

## Fatto quando

- La CI è verde, con tutti i casi di verifica invariati.
