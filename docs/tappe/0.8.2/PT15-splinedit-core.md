# [0.8.2-PT15] `core`: operazioni di `SPLINEDIT`

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** non servono: nessun comando chiama ancora queste funzioni;
  le verifica RT16 con il comando di PT16, che le usa. Test di unità con i
  dati di `autocad-splinedit` e dell'archivio dei casi di solid-space
- **Dipende da:** PT13, PT14 (e con lui PT10, `controlSpline`),
  Matleyx78/solid-space#376 (PS5), Matleyx78/solid-space#391 (PS10),
  Matleyx78/solid-space#397 (PS12): i pacchetti della tappa gemella `ss-0.4` che
  realizzano le funzioni che usa (piano della 0.8.2, sezione 6)
- **Modulo:** `core`
- **Da leggere:** [ADR 0059](../../adr/0059-spline.md), punti 4 e 6; le
  decisioni D7, D12 e D14 del piano; in `third_party/solid-space` le
  intestazioni qui sotto; le schede [PT14](PT14-spline-fit.md) (`fittedSpline`,
  `fitInputOf`) e [PT13](PT13-selezione-snap.md) (`closestPosition`);
  [dxf-di-prova.md](dxf-di-prova.md) (`autocad-splinedit`, colonne F e V, e
  `autocad-splinedit-2`); `core/include/tg/core/spline.hpp`

## Intestazioni di solid-space che usa

Il contratto accettato con gli ADR 0019–0023 di solid-space e rivisto in
[`[0.4-CS]` #333](https://github.com/Matleyx78/solid-space/issues/333), al
commit [`5ea4b19`](https://github.com/Matleyx78/solid-space/commit/5ea4b1966f629be4e4ce12fbc9be7c453190fcd3)
di `main` di solid-space (2026-12-02, #365):

- `spline.hpp`: `insertKnot`, `elevateDegree`;
- `spline_fit.hpp`: `kinkSpline`, `toPolyline` (e `fitSpline` attraverso
  `fittedSpline` di PT14).

## Prima di cominciare

- **Sottomodulo.** Il pacchetto sposta `third_party/solid-space` al commit della
  riga «Sottomodulo di solid-space» della issue: quello che chiude l'ultimo dei
  pacchetti di solid-space che realizzano le due intestazioni (i pacchetti PS
  della riga «Dipende da»). Se la riga manca, fermati
  ([contratto.md](../../agenti/contratto.md)).
- Prima della pull request confronta le intestazioni al commit di destinazione
  con quelle di `5ea4b19` ([contratto.md](../../agenti/contratto.md), «Prima
  della pull request, se sposti il sottomodulo»).

## File

- `third_party/solid-space` (il sottomodulo, spostato al commit della issue)
- `core/include/tg/core/splinedit.hpp`, `core/src/splinedit.cpp` (nuovi)
- `core/src/solid_space_bridge.*` (file comune, se servono funzioni)
- `core/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)
- `tests/core/splinedit_test.cpp` (nuovo)

## Cosa fare

In `splinedit.hpp`, una funzione per operazione (ADR 0059, punto 6). Ognuna
prende una spline che `acceptedBySolidSpace` accetta (D12: le altre il comando
le rifiuta prima) e dà la spline nuova, o `std::nullopt` quando solid-space
rifiuta la costruzione. Le proprietà dell'entità non passano di qui: il
comando sostituisce la spline nel suo record. I segnali e i dati che restano
sono quelli dei file di AutoCAD, operazione per operazione; la colonna «File»
dice dove li legge il riferimento.

| Funzione | Che cosa fa | Punti di passaggio | File |
|---|---|---|---|
| `closedSpline(s)` | per passaggi: `fittedSpline` di `fitInputOf(s)` chiusa (3115, D14); per vertici: `controlSpline(controlPoints, degree, true)` di PT10, la periodica uniforme sul poligono chiuso dei punti di controllo, scritta agganciata con la giunzione sul penultimo punto (grado 3) o a metà del lato penultimo–ultimo (grado 2), `70` 2059; i nodi di partenza non contano | restano (per vertici non ci sono) | F1; `1A0`, `1A2`, `1A5`, `1A8` di `autocad-splinedit-2` |
| `openedSpline(s)` | per passaggi: `fittedSpline` aperta degli stessi punti, senza l'ultimo se coincide con il primo (F2 torna come la base; S6 di `autocad-spline-passaggi` ne tiene quattro; vedi sotto); per vertici: richiede il doppione del primo come ultimo punto, poi toglie quel punto e l'ultimo nodo interno; senza doppione dà `std::nullopt`. Gli altri dati restano, `70` 8 (K3: 0,0,0,0,1,2,3,5,5,5,5). Il ripristino speciale subito dopo *Close* appartiene al comando PT16 | restano | F2; `1A4`, `1A7` |
| `reversedSpline(s)` | punti di controllo e pesi al contrario; nodi `u' = u_0 + u_last − u`, al contrario; punti di passaggio al contrario; tangenti scambiate e di verso opposto; segnali com'erano | restano | F6 |
| `refittedSpline(s, fit)` | `fittedSpline(fit)` con la Z di `s`: *Fit data* *Add*, *Delete*, *Move*, *Tangents*, *toLerance* (il comando cambia `fit`). I nodi sono quelli del metodo della spline (D18): dopo *Add* AutoCAD mette il nodo nuovo a metà fra i vicini (F7), Tecnigrafo no | quelli nuovi | F7, F8, F10, F12, F13 |
| `kinkedSpline(s, index)` | `kinkSpline` del punto di passaggio `index`; `droppingFitData(…, Edit)` (`70` 1288) | via (`Edit`) | F9 |
| `purgedSpline(s)` | `withoutFitData` (PT6) | via (`Purge`) | F11 |
| `splineWithKnotAt(s, pick)` | `insertKnot` al parametro di `closestPosition(s, pick)` (PT13): *Refine* *Add* | via | V1 |
| `splineWithoutControlPoint(s, index)` | *Refine* *Delete*: via il punto `index`, il suo peso (se ci sono i pesi) e il nodo `t[min(index + grado, ultimo nodo interno)]`; gli altri punti, i loro pesi e `70` restano | via | V2; `1A9`, `1AA`, `1AB`, `1AC` |
| `splineWithOrder(s, order)` | `elevateDegree(order − 1)`: *Refine* *Elevate order* (AutoCAD chiede l'ordine, grado + 1); l'ordine va da quello corrente (nessun cambio) a 11 (`kMaxSplineDegree` + 1) | via | V3 |
| `splineWithControlPoint(s, index, point)` | *Move vertex* e *Refine* *Move*: il punto di controllo `index` va in `point`; su una spline col primo punto uguale all'ultimo, il punto 0 si muove con l'ultimo e con i due vicini (1 e n − 2) dello stesso vettore, come `1A6` (grado 3; gli altri gradi non sono provati e seguono la stessa regola) | via | V4, V6; `1A6` |
| `splineWithWeight(s, index, weight)` | *Refine* *Weight*: pesi tutti 1 se mancano, poi il peso nuovo; `kSplineRational` acceso, `kSplinePeriodic` spento | via | V5; R1–R4 di `autocad-spline-razionali` |
| `polylineOf(s, precision)` | *convert to Polyline*: la `Polyline` di `toPolyline`, chiusa se la spline è chiusa, larghezze e bulge 0, Z della spline come elevazione | — | F4, F5 |

- «Via» senza altro vuol dire `droppingFitData(…, FitDataDrop::Purge)` (PT12),
  come i file (`70` 8 o 12).
- **Punti di passaggio di `openedSpline`** (corretto il 2026-12-29,
  [DECISIONI.md](../../DECISIONI.md), «*Open* di una spline chiusa per punti
  di passaggio»): l'ultimo punto si scarta **solo se coincide con il primo**
  (gli stessi due `double`), come nei DXF di AutoCAD, che ripetono la
  giunzione; tutti gli altri restano, nel loro ordine. Una chiusa disegnata in
  Tecnigrafo o letta da un DWG non ha il punto ripetuto e li tiene tutti. In
  tutti e due i casi la curva aperta finisce nell'ultimo punto distinto: il
  tratto di ritorno alla giunzione non c'è più. Vale anche per la proprietà
  *Closed* messa a no, che chiama la stessa funzione.
- Le righe che passano da `fittedSpline` (PT14) ne prendono anche
  `fitByTecnigrafo` (D11): acceso con una tolleranza diversa da 0.
- Ogni funzione che produce una spline la restituisce solo se
  `acceptedBySolidSpace` la accetta; altrimenti dà `std::nullopt`.
- `splineWithKnotAt` usa la posizione già restituita da `closestPosition`, non
  la ricalcola; gli estremi del dominio non sono inseribili. Elevare allo stesso
  ordine è un no-op che conserva anche i dati di passaggio.
- Un indice fuori dai punti, un peso non finito o non maggiore di 0, un ordine
  fuori da `grado + 1 … 11`, un nodo che `insertKnot` rifiuta (ripetuto più
  del grado): `std::nullopt`.
- I dati di *Close*, *Open*, *Delete* e *Move vertex* su spline per vertici
  sono quelli di `autocad-splinedit-2` (dxf-test-file#32, AutoCAD LT 2026;
  [dxf-di-prova.md](dxf-di-prova.md)).

## Regole della tappa che valgono qui

- I passi sui dati (invertire, togliere i punti di passaggio, cambiare un peso,
  spostare un punto di controllo, togliere un punto) sono di Tecnigrafo; le
  costruzioni (chiusura, interpolazione, inserimento di un nodo, elevazione
  del grado, conversione in polilinea, spigolo) di solid-space (ADR 0059,
  punto 6).
- **D12**: una spline che solid-space rifiuta non arriva qui.
- **D14**: la chiusura di una spline per passaggi è periodica, con 3115.
- File comuni: `core/src/solid_space_bridge.*`, `core/CMakeLists.txt`,
  `tests/CMakeLists.txt`.

## Test richiesti

- `splinedit_test.cpp`: *Delete* su una razionale (un peso in meno, gli altri
  uguali); ogni riga della tabella con la base di
  `autocad-splinedit` (colonna F per passaggi, V per vertici) e il risultato
  del file (segnali e nodi esatti; punti di controllo entro l'errore di
  solid-space o bit per bit dove è un passo sui dati); i rifiuti; una spline
  razionale invertita (pesi al contrario); la chiusa di grado 2 con nodi
  `0,1,2,3,4,5,6` e vertici `(-10,0),(10,0),(0,10),(0,-10)` non si apre;
  spostare `(10,0)` su `(0,0)` nella spline lineare e impostare un peso a
  `2000000` con gli altri a 1 danno `std::nullopt`; nodo all'estremo rifiutato
  e elevazione allo stesso ordine bit per bit.
- `tests/io/dxf_spline_test.cpp`: S6 di `autocad-spline-passaggi` (`91`, `70`
  1067, cinque punti di passaggio con il primo ripetuto alla fine), letta dal
  DXF e aperta con `openedSpline` e con la proprietà *Closed*: restano i
  quattro punti `(103.7, 55.4)`, `(121.5, 74.8)`, `(142.9, 69.3)`,
  `(151.8, 49.7)`, in quest'ordine, e la curva finisce in `(151.8, 49.7)`. Lo
  stesso risultato senza il punto ripetuto.

## Fatto quando

- I test passano; nessun caso di verifica cambia.
- La CI è verde.
