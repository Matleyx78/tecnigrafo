# [0.8.2-PT12] `core`: ellisse e spline nel ponte con solid-space

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: traduzioni di dati senza comportamento nuovo
  per chi usa il programma; test di unità
- **Dipende da:** PT6, PT8 (il codec: da qui in poi i casi aprono DXF con
  spline), PT10 (`core/src/spline.cpp`, che PT10 cambia prima), PT11 (revisione
  delle interfacce), Matleyx78/solid-space#371 (PS2): i pacchetti della tappa
  gemella `ss-0.4` che realizzano le funzioni che usa (piano della 0.8.2,
  sezione 6)
- **Modulo:** `core`
- **Da leggere:** [ADR 0059](../../adr/0059-spline.md), punti 1 e 3 (con la
  riga **Corretto:** di D12); [ADR 0035](../../adr/0035-taglio-offset-raccordi-unione.md),
  punti 1 e 23; in `third_party/solid-space` le intestazioni qui sotto;
  `core/src/solid_space_bridge.hpp` e `.cpp`, `core/include/tg/core/intersections.hpp`
  (`CurvePosition`), `core/include/tg/core/spline.hpp` (di PT5 e PT6)

## Intestazioni di solid-space che usa

Il contratto accettato con gli ADR 0019–0023 di solid-space e rivisto in
[`[0.4-CS]` #333](https://github.com/Matleyx78/solid-space/issues/333), al
commit [`5ea4b19`](https://github.com/Matleyx78/solid-space/commit/5ea4b1966f629be4e4ce12fbc9be7c453190fcd3)
di `main` di solid-space (2026-12-02, #365):

- `solid_space/geom2d/spline.hpp` (`Spline`, `SplinePosition`, `magnitude`,
  `isClosed`);
- `solid_space/geom2d/any_curve.hpp` (`AnyCurve`, `AnyPosition`: solo i tipi).

I commenti delle intestazioni dicono che cosa è esatto e che cosa è
arrotondato: la scheda li cita e non li ripete.

## Prima di cominciare

- **Sottomodulo.** Il pacchetto sposta `third_party/solid-space` al commit della
  riga «Sottomodulo di solid-space» della issue: quello che chiude il pacchetto
  di solid-space che realizza `spline.hpp` (il pacchetto PS della riga «Dipende
  da»). Se la riga manca, fermati ([contratto.md](../../agenti/contratto.md)).
- Prima della pull request confronta le due intestazioni al commit di
  destinazione con quelle di `5ea4b19` ([contratto.md](../../agenti/contratto.md),
  «Prima della pull request, se sposti il sottomodulo»).

## File

- `third_party/solid-space` (il sottomodulo, spostato al commit della issue)
- `core/src/solid_space_bridge.hpp`, `core/src/solid_space_bridge.cpp` (file
  comune: da qui in poi ogni pacchetto aggiunge solo le sue funzioni)
- `core/include/tg/core/intersections.hpp` (il campo di `CurvePosition`)
- `core/include/tg/core/spline.hpp`, `core/src/spline.cpp` (le funzioni dei
  punti 3 e 4)
- `tests/core/solid_space_bridge_test.cpp` (nuovo, o le righe nuove se c'è
  già), `tests/CMakeLists.txt` (file comune)

## Cosa fare

### 1. La posizione su un'ellisse o su una spline

In `intersections.hpp`, il commento di `Location` diventa: «as solid-space gives
it: exact for lines, arcs, circles and polylines, within the band of spline.hpp
for a spline; never deduced from stations».

In `CurvePosition` (`intersections.hpp`), dopo `station`:

```cpp
/// For an ellipse, the parameter t of solid-space (AnyPosition::parameter,
/// in [0, 2π) for a point of the carrying ellipse); for a spline, the
/// parameter u (SplinePosition::parameter, on the curve or on a ray of its
/// extension); 0 for the other curves. Rounded, like station: never used to
/// decide; partOf() and extendTo() take the ends of an elliptical arc and of
/// a spline from it, and TRIM uses it only to place a pick among the cuts
/// (docs/adr/0035, point 5).
double parameter{0.0};
```

Il commento di `station` cambia la frase sull'ellisse: per l'ellisse e la
spline la stazione è 0, e la misura lungo la curva è `parameter`. Le
intersezioni con un'ellisse di oggi (PT50 della 0.8) mettono già in
`parameter` quello che solid-space dà da qui in poi; finché non passano da
`any_curve.hpp` (PT13) resta 0.

### 2. Il ponte

In `solid_space_bridge.hpp`, in ordine alfabetico con le altre:

```cpp
/// The curve of an entity as an AnyCurve: curveOf() for a Line, an Arc and a
/// Circle, ellipseOf() for an Ellipse, splineOf() for a Spline.
/// std::nullopt for a Polyline (anyPiecesOf()) and for the types without a
/// curve. Nothing is checked.
[[nodiscard]] std::optional<g::AnyCurve> anyCurveOf(const Entity& entity);

/// The pieces of a polyline as AnyCurve alternatives, one per
/// Polyline::segment(), as piecesOf().
[[nodiscard]] std::vector<g::AnyCurve> anyPiecesOf(const Polyline& polyline);

/// A position of solid-space on `curve`, the segment `segment` of an entity:
/// its Location, unchanged, and AnyPosition::parameter where it belongs by the kind of
/// curve (any_curve.hpp, AnyPosition): for a line, an arc, a circle and a
/// polyline segment it is the station of curves.hpp, so it goes to station
/// and parameter stays 0; for an ellipse and a spline it goes to parameter
/// and station stays 0.
[[nodiscard]] CurvePosition positionOf(const g::AnyPosition& position, const g::AnyCurve& curve,
                                       std::size_t segment = 0);
[[nodiscard]] CurvePosition positionOf(const g::SplinePosition& position);

/// The spline of solid-space for a Spline of Tecnigrafo (docs/adr/0059,
/// point 1): degree, knots, control points and weights, the same doubles;
/// weights as stored (empty, or one per control point) whatever the flags
/// say. Flags, fit data, tolerances and Z stay in Tecnigrafo.
[[nodiscard]] g::Spline splineOf(const Spline& spline);

/// A Spline of Tecnigrafo for a spline built by solid-space (part(),
/// insertKnot(), elevateDegree(), fitSpline(), kinkSpline(), joinToSpline(),
/// the pieces of offsetCurve()): the same doubles; `flags` as given, with
/// kSplineRational set when weights is not empty and cleared otherwise;
/// no fit data, the tolerances of AutoCAD (1e-9 and 1e-10) and `z`.
[[nodiscard]] Spline splineFrom(const g::Spline& spline, std::uint32_t flags, double z);

/// The position on a spline that part() takes, from a CurvePosition on it:
/// its Location and its parameter.
[[nodiscard]] g::SplinePosition splinePositionOf(const CurvePosition& position);
```

La conversione di `g::Location` in `Location` esiste già in
`intersections.cpp`: se serve qui, si sposta nel ponte, senza cambiarla.
`Location` e la misura sono dati della posizione restituita dal kernel: non
identificano un passaggio e non si usano per fondere o riordinare tagli distinti,
anche quando due valori arrotondati di `parameter` coincidono.

### 3. La spline che solid-space rifiuta (D12)

In `spline.hpp`:

```cpp
/// True when solid-space accepts the curve of the spline: magnitude() and
/// isClosed() of spline.hpp of solid-space give no diagnosis. A supported
/// spline that solid-space refuses (an inner knot repeated so that the curve
/// breaks, a coordinate or knot beyond 2^50, a weight ratio beyond 2^20, a
/// curve that is a single point) is drawn, kept, transformed and chosen with
/// a window, but never picked, snapped or modified (decision D12,
/// docs/DECISIONI.md, 2026-12-02). Precondition: supported(spline).
[[nodiscard]] bool acceptedBySolidSpace(const Spline& spline);

/// True when the curve is closed: its exact start and end are the same point
/// (isClosed() of solid-space), whatever kSplineClosed says.
/// Precondition: acceptedBySolidSpace(spline).
[[nodiscard]] bool isClosed(const Spline& spline);
```

Il segnale `kSplineClosed` dice come la spline è nata e resta un dato del file
(ADR 0059, punto 1); quale pezzo resta in `TRIM`, `BREAK`, `LENGTHEN` e
`JOIN` lo decide la curva, con `isClosed`.

### 4. Come i comandi tolgono i punti di passaggio

I file di AutoCAD mostrano due modi (ADR 0059, punto 4;
[dxf-di-prova.md](dxf-di-prova.md)): `TRIM`, *Purge*, *Refine* e un peso
cambiato tolgono anche il bit 1024 (`70` 8 da 1064: T4 di
`autocad-curve-modifica`, F11 di `autocad-splinedit`); `EXTEND`, `FILLET`,
`BREAK`, `LENGTHEN` *Total* e *Kink* lo tengono e accendono il bit 256 (`70`
1288 da 1064: X4, F4, il secondo pezzo di `BREAK` e *Total* di
`autocad-curve-modifica`, F9 di `autocad-splinedit`). In `spline.hpp`:

```cpp
/// How a command drops the fit data of a spline, as the files of AutoCAD
/// show (docs/adr/0059, point 4). Both remove the fit points, the tangents
/// and the fit tolerance and clear bits 32, 64 and 128; Purge also clears
/// kSplineFitMethod (TRIM, Purge, Refine, a weight: 70 = 8 from 1064); Edit
/// keeps kSplineFitMethod, when it is set, and sets bit 256 (EXTEND, FILLET,
/// BREAK, LENGTHEN Total, Kink: 70 = 1288 from 1064). fitByTecnigrafo
/// becomes false. Knots, control points, weights and the other bits stay.
enum class FitDataDrop : std::uint8_t { Purge, Edit };
[[nodiscard]] Spline droppingFitData(Spline spline, FitDataDrop how);
```

`withoutFitData` di PT6 resta ed è `droppingFitData(spline,
FitDataDrop::Purge)`.

## Regole della tappa che valgono qui

- Il ponte traduce soltanto: nessuna soglia, nessun confronto fra punti
  arrotondati (ADR 0035, punto 1).
- **D12** ([DECISIONI.md](../../DECISIONI.md), 2026-12-02): le funzioni del
  punto 3 sono quelle che PT13, PT15, PT17–PT23 chiamano prima di passare una
  spline a solid-space.
- File comuni: `core/src/solid_space_bridge.*` (da qui in poi ogni pacchetto
  aggiunge solo le sue funzioni, in ordine alfabetico), `tests/CMakeLists.txt`.

## Test richiesti

- `solid_space_bridge_test.cpp`: `splineOf` e `splineFrom` andata e ritorno
  bit per bit (con e senza pesi; i segnali e la Z dati); `anyCurveOf` per ogni
  tipo; `anyPiecesOf` di una polilinea con un arco; `positionOf` con ogni
  `Location` e per ogni tipo di curva (la misura in `station` per linea, arco,
  cerchio e pezzo di polilinea, in `parameter` per ellisse e spline);
  `splinePositionOf`.
- `droppingFitData` nei due modi, da S1 (1064 → 8 e 1288) e da una spline per
  vertici (8 resta 8).
- `acceptedBySolidSpace` e `isClosed`: una spline di `autocad-spline-vertici`
  (V3), una chiusa (VC), una con il segnale `kSplineClosed` ma aperta, una con
  un nodo interno ripetuto grado + 1 volte fra due punti diversi (rifiutata),
  la stessa fra due punti uguali (lo spigolo di *Kink*, accettata), una con un
  peso 2^21 volte un altro (rifiutata).
- `positionOf` e `splinePositionOf` conservano ogni `Location` e misura; due
  posizioni distinte con lo stesso `parameter` arrotondato restano due tagli,
  nello stesso ordine.

## Fatto quando

- I test passano; nessun caso di verifica cambia.
- La CI è verde.
