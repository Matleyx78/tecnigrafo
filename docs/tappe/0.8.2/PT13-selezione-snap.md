# [0.8.2-PT13] `core`: la spline nella selezione e negli snap

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.2-RT13]` (#…), agente codex, fascia forte: la
  facciata (clic, finestra, attraversamento, snap, intersezioni, dati che
  solid-space rifiuta); i punti dall'archivio dei casi di solid-space per
  `spline.hpp`, `any_curve.hpp`, `arc_length.hpp` e `any_tangency.hpp`,
  citando il caso ([ADR 0030](../../adr/0030-solid-space-kernel-di-tecnigrafo.md),
  punto 14), e da `autocad-spline-snap.dxf`
- **Dipende da:** PT12, RT13, Matleyx78/solid-space#371 (PS2),
  Matleyx78/solid-space#379 (PS6), Matleyx78/solid-space#382 (PS7),
  Matleyx78/solid-space#385 (PS8), Matleyx78/solid-space#388 (PS9): i pacchetti
  della tappa gemella `ss-0.4` che realizzano le funzioni che usa (piano della
  0.8.2, sezione 6)
- **Modulo:** `core`
- **Da leggere:** [ADR 0059](../../adr/0059-spline.md), punto 3 (con la riga
  **Corretto:** di D12); [ADR 0033](../../adr/0033-nuovi-snap-e-tracciamento-polare.md),
  punti 3–5; [ADR 0057](../../adr/0057-snap-vicino-prolungamento-parallelo.md),
  punto 2; [ADR 0035](../../adr/0035-taglio-offset-raccordi-unione.md), punto
  23; in `third_party/solid-space` le intestazioni qui sotto; la scheda
  [PT12](PT12-ponte.md); la scheda della 0.8
  [PT50](../0.8/PT50-ellisse-selezione-snap.md) (come è entrata l'ellisse, che
  la spline segue); `core/include/tg/core/spline.hpp`, `intersections.hpp`,
  `snap_points.hpp`, `document_query.hpp`, `fillet.hpp` (`tangentPoints`)

## Intestazioni di solid-space che usa

Il contratto accettato con gli ADR 0019–0023 di solid-space e rivisto in
[`[0.4-CS]` #333](https://github.com/Matleyx78/solid-space/issues/333), al
commit [`5ea4b19`](https://github.com/Matleyx78/solid-space/commit/5ea4b1966f629be4e4ce12fbc9be7c453190fcd3)
di `main` di solid-space (2026-12-02, #365):

- `spline.hpp`: `endpoints`, `bounds`, `meetsRectangle`, `withinRectangle`,
  `nearest`, `SplineNearest`;
- `any_curve.hpp`: `intersect`, `AnyIntersections`, `AnyIntersectionPoint`,
  `AnyOverlap`;
- `arc_length.hpp`: `length` e `pointAtDistance` della spline (lo snap
  *Medio*);
- `any_tangency.hpp`: `tangentsFrom`, `perpendicularFeet`, `SplineSolutions`.

## Prima di cominciare

- **Sottomodulo.** Il pacchetto sposta `third_party/solid-space` al commit della
  riga «Sottomodulo di solid-space» della issue: quello che chiude l'ultimo dei
  pacchetti di solid-space che realizzano le intestazioni qui sopra (i pacchetti
  PS della riga «Dipende da»). Se la riga manca, fermati
  ([contratto.md](../../agenti/contratto.md)).
- Prima della pull request confronta le intestazioni al commit di destinazione
  con quelle di `5ea4b19` ([contratto.md](../../agenti/contratto.md), «Prima
  della pull request, se sposti il sottomodulo»).

## Che cosa resta fuori

- La spline nei comandi di modifica, anche come bordo di `TRIM` ed `EXTEND`:
  `cutsAlong` la lascia fuori come oggi l'ellisse (PT18).
- *Centro* e *Quadrante* sulla spline: non ci sono (ADR 0059, punto 3).
- Due spline con un tratto in comune, in `intersect` e nello snap
  *Intersezione*: `intersect()` di `any_curve.hpp` al commit della issue non
  termina, e la correzione è chiesta a solid-space
  ([solid-space#466](https://github.com/Matleyx78/solid-space/issues/466)).
  I loro test passano a PT18, che usa le stesse intersezioni
  ([DECISIONI.md](../../DECISIONI.md), 2026-12-06, «PT13 senza i tratti
  comuni fra due spline»).

## File

- `third_party/solid-space` (il sottomodulo, spostato al commit della issue)
- `core/include/tg/core/spline.hpp`, `core/src/spline.cpp` (catena PT5 → PT6
  → PT10 → PT13 → PT17)
- `core/include/tg/core/intersections.hpp`, `core/src/intersections.cpp`
  (catena PT13 → PT18)
- `core/src/fillet.cpp` (solo `tangentPoints`), `core/src/document_query.cpp`
  (*Vicino* sulla spline)
- `core/src/solid_space_bridge.*` (file comune, se servono funzioni)
- `docs/verifica/domande.md` (la riga `SPLINE` della tabella dei tipi)
- `tests/core/spline_query_test.cpp` (nuovo), `tests/CMakeLists.txt` (file
  comune)
- `tests/verifica/in-attesa/0.8.2-RT13.txt` (da cancellare)

## Cosa fare

### 1. Clic, finestra e attraversamento

In `spline.hpp` (le funzioni per tipo di PT5 cambiano corpo, e se ne
aggiungono due):

```cpp
/// Distance from `point` to the spline as given, never its extension
/// (docs/adr/0059, point 3): solid-space's nearest(), within its declared
/// error. Infinite for a spline solid-space refuses (D12).
/// Precondition: supported(spline).
[[nodiscard]] double distance(const Spline& spline, const Vec2& point);
/// The point of the spline nearest to `point` (nearest()); an end of an open
/// spline is the end of endpoints(), bit for bit. Among candidates almost at
/// the same distance any may come back (the band of nearest()).
/// std::nullopt for a spline solid-space refuses. Precondition: supported().
[[nodiscard]] std::optional<Vec2> closestPoint(const Spline& spline, const Vec2& point);
/// The same, with its position: Location and parameter of SplinePosition
/// (bridge::positionOf). For choosing by a pick (TRIM, BREAK, LENGTHEN,
/// SPLINEDIT Add), not an exact decision (docs/adr/0035, point 5).
[[nodiscard]] std::optional<CurvePoint> closestPosition(const Spline& spline, const Vec2& point);
/// Crossing selection, borders included: meetsRectangle(). False for a
/// spline solid-space refuses. An empty rectangle is false.
[[nodiscard]] bool intersects(const Spline& spline, const BBox& rectangle);
```

`nearest`, `withinRectangle` e `meetsRectangle` possono diagnosticare anche
una spline accettata: valgono rispettivamente `inf`/`std::nullopt`, `false` e
`false`. Questo non attiva il ripiego D12, riservato alla spline rifiutata.

- **Ingombro** (`boundingBox`, `extentOf`): `bounds()` di solid-space, che
  contiene la curva e non i punti di controllo; per una spline rifiutata
  l'inviluppo dei punti di controllo, come prima del contratto (D2).
- **Finestra** (`isInsideOf`): `withinRectangle()`; per una spline rifiutata
  l'inviluppo dei punti di controllo nel rettangolo, bordi compresi (D12: la
  si sceglie con la finestra, la si sposta, la si cancella).
- `distanceOf` e `intersectsOf` chiamano `distance` e `intersects`.
- Le forme `Spline` della geometria generata (inserimenti, PT6) rispondono con
  le stesse funzioni.

### 2. Snap

`appendSnapPointsOf` della spline, come i modi chiedono (ADR 0059, punto 3):

- ***Fine***: i due estremi di `endpoints()` di una spline aperta
  (`isClosed()` di PT12 falso); una chiusa non ne ha.
- ***Medio***: `pointAtDistance(spline, MeasuredFrom::start, L / 2)`, con `L`
  il `length()` di solid-space; su una chiusa dall'inizio, come dice
  `arc_length.hpp`.
- ***Perpendicolare*** (con `from`): i punti di `perpendicularFeet(from,
  spline)`; i tratti (`SplineStretch`) non danno punti, come i tratti comuni
  non danno intersezioni (ADR 0033, punto 3).
- ***Tangente***: `tangentPoints(point, entity)` (`fillet.hpp`) dà per una
  spline i punti di `tangentsFrom(point, spline)`, senza i tratti; lo snap
  prende il più vicino al puntatore, come per gli altri tipi.
- ***Vicino***: `findSnap` prende `closestPoint` anche sulla spline, come
  sull'ellisse (ADR 0057, punto 2).
- Una spline rifiutata (D12) non dà punti di snap.

### 3. Intersezioni

`intersect(a, extendA, b, extendB)` di `intersections.hpp` accetta la spline
quando una delle due è una spline:

- `g::intersect` di `any_curve.hpp`, con `bridge::anyCurveOf` e, per una
  polilinea, `bridge::anyPiecesOf` pezzo per pezzo, come per l'ellisse (PT50
  della 0.8): un vertice comune a due pezzi consecutivi si elenca una volta,
  sul pezzo che segue; punti di pezzi diversi che non sono un vertice comune
  non si uniscono;
- l'ordine è quello di solid-space lungo `a`: `intersect()` di
  `any_curve.hpp` è simmetrico (#342), quindi con la spline come `b` l'ordine
  è lungo `a` anche lui (il commento di `Intersections::crossings` lo dice,
  accanto alla regola dell'ellisse che resta com'è);
- posizioni con `bridge::positionOf`, con la curva di ciascuna: la stazione
  per linee, archi, cerchi e pezzi di polilinea, il parametro per ellissi e
  spline (PT12); `Contact` come oggi, senza `SameCurve`, che con una spline
  non c'è;
- tratti comuni da `AnyOverlap` (`whole` come il contratto), con una spline
  e una curva di un altro tipo; due spline con un tratto in comune restano
  fuori da PT13 («Che cosa resta fuori»: solid-space#466, PT18);
- `Extension::Extended` per una spline aperta sono i due raggi lungo le
  tangenti agli estremi (spline.hpp); per una chiusa, la curva;
- `omittedBeyondDomain` maggiore di 0, o una diagnosi: `complete` falso; una
  spline rifiutata (D12) non incontra niente e dà `complete` falso.
Scambiare `a` e `b` non significa invertire la lista: il kernel scambia le
posizioni, conserva i bit dei punti e riordina lungo la nuova `a`.

Lo snap *Intersezione* (`findSnap`) prende così le intersezioni con le spline,
con le regole di oggi; i tratti comuni non danno punti. Lo snap
*Intersezione* vicino a due spline sovrapposte resta fuori, con i suoi test
(PT18).

### 4. La riga `SPLINE` delle domande

Nella tabella «Come ogni tipo di entità risponde» di domande.md:

| Tipo | `length` | `distance`, `closest` | `snaps` |
|---|---|---|---|
| `SPLINE` | `none` fino a PT23 | dalla curva, mai dai raggi; a pari distanza (entro l'errore di solid-space) uno qualsiasi dei punti più vicini: i casi non ne usano; `inf` e `none` per una spline che solid-space rifiuta | estremi di una spline aperta, medio; perpendicolare e tangente con `from=` |

## Regole della tappa che valgono qui

- La valutazione di PT6 (`pointAt`) serve solo allo schermo (D1): nessuna
  funzione di questa scheda la usa.
- **D12**: una spline che solid-space rifiuta si sceglie solo con la finestra,
  senza snap; nessuna funzione la passa a solid-space oltre a
  `acceptedBySolidSpace`.
- File comuni: `core/src/solid_space_bridge.*`, `tests/CMakeLists.txt`;
  `docs/verifica/domande.md` (solo la riga `SPLINE`).

## Test richiesti

- `spline_query_test.cpp`:
  - distanza, punto vicino e posizione da fuori, da un punto sulla curva, da un
    punto oltre l'estremo di una aperta (l'estremo, bit per bit come
    `endpoints()`);
  - `intersects` e `isInsideOf`: un rettangolo che taglia la curva, uno che
    contiene la curva ma ha un punto di controllo ben fuori dal rettangolo, uno
    dentro una chiusa senza toccarla;
  - una spline rifiutata (D12): finestra con l'inviluppo dei punti di
    controllo, distanza infinita, nessuno snap, `intersect` incompleto;
  - gli snap *Fine*, *Medio*, *Perpendicolare*, *Tangente*, *Vicino* su una
    aperta e su una chiusa; una spline dritta vista dalla sua retta (un
    tratto: nessun punto);
  - `intersect` con una linea, un arco, un cerchio, un'ellisse, una polilinea
    con un vertice sulla spline (una volta), un'altra spline che la incrocia
    senza tratti in comune; la spline come `a` e come `b`; `Extended` con un
    raggio. Due spline con un tratto in comune non si provano qui (PT18);
  - diagnosi di `nearest` e dei due predicati su una spline accettata; scambio
    degli argomenti senza semplice inversione della lista; due passaggi nello
    stesso punto su pezzi diversi restano distinti, mentre il solo vertice
    comune appartiene al pezzo seguente;
  - `pickEntity` e `selectInRectangle` con una spline e con un inserimento che
    ne genera una.

## Fatto quando

- I casi di RT13 passano, compresi quelli di `autocad-spline-snap.dxf`.
- La CI è verde.

## Prova a secco dei riferimenti

```text
# casi/spline/snap-aperte/domande.tgq
; source: autocad-spline-snap (SA, dal log dell'oracolo)
SA = SPLINE degree=3 … (la riga di SA copiata dal log dell'oracolo)
? snap 14.526,26.682 aperture=1 modes=end
? snap 51.879,28.069 aperture=1 modes=mid
? snap 43.438,36.756 aperture=1 modes=nea
? snap 78.402,51.426 aperture=1 modes=per from=66.2,77.1
? snap 83.781,51.236 aperture=1 modes=tan from=21.6,81.3
? closest SA 43.438,36.756
? crosses SA 40,20 60,40
? inside SA 0,0 120,70
```

Lo stesso per SB–SE; per le righe a y 100, 200 e 300 le domande `snap` con
`modes=int` (SX e SR con linea, arco, cerchio, ellisse, polilinea e spline; le
due chiuse), con le curve definite dal log dell'oracolo. In un caso a parte una
spline rifiutata scritta a mano (un nodo interno ripetuto grado + 1 volte fra
due punti diversi): `distance` `inf`, `snaps` `none`, `inside` con l'inviluppo
dei punti di controllo.

- **Strumenti:** domande di `main` (`snap` con `from=`, `closest`, `crosses`,
  `inside`, `distance`, `snaps`); l'oracolo per i dati della spline (PT2).
- **Dipendenze:** la riga `SPLINE` delle domande (PT7) e dell'oracolo (PT2),
  su `main`; le altre entità vengono da `main`.
- **Fonte:** i punti attesi sono gli estremi delle `LINE` di
  `autocad-spline-snap.dxf`, letti con l'oracolo (coincidono con i punti di
  `vlax-curve-*` entro 5e-4: si confrontano con quella tolleranza, non bit per
  bit); `closest`, `distance` e le intersezioni dall'archivio dei casi di
  solid-space, citando il caso.
- **Risposte condivise:** la riga `SPLINE` della tabella dei tipi di
  domande.md cambia per `distance`, `closest`, `inside`, `crosses` e `snaps`:
  i casi di RT8 e RT10 che fanno quelle domande su una spline si correggono
  qui, con `; cambia con #<PT13>` e la riga nel file di `in-attesa/`. Nessuna
  riga del rapporto cambia.
- **Regole già scritte:** ADR 0059, punto 3, e D12; ADR 0033, punti 3–5 (i
  tratti non danno punti, le priorità); domande.md, «Come ogni tipo di entità
  risponde».
