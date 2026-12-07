# [0.8.2-PT18] `core` e `cmd`: `TRIM` ed `EXTEND` con ellissi e spline

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.2-RT18]` (#…), agente codex, fascia forte: i
  pezzi che restano e i prolungamenti; i punti e le posizioni dall'archivio dei
  casi di solid-space per `any_curve.hpp` e `spline.hpp`, citando il caso
  ([ADR 0030](../../adr/0030-solid-space-kernel-di-tecnigrafo.md), punto 14),
  e da `autocad-curve-modifica` (T1–T4, X1–X4) e `autocad-curve-modifica-2`
  (T1–T5, X1–X3)
- **Dipende da:** PT13, RT18, Matleyx78/solid-space#382 (PS7),
  Matleyx78/solid-space#391 (PS10), Matleyx78/solid-space#394 (PS11),
  Matleyx78/solid-space#470 (PS18): i pacchetti della tappa gemella `ss-0.4`
  che realizzano le funzioni che usa (piano della 0.8.2, sezione 6). PS18
  corregge le intersezioni di due spline con un tratto in comune, che al commit
  di PT13 non terminano ([DECISIONI.md](../../DECISIONI.md), 2026-12-06, «PT13
  senza i tratti comuni fra due spline»); nasce dalla richiesta solid-space#466,
  che si chiude solo dopo la prova con questo pacchetto e quindi non è una
  dipendenza
- **Modulo:** `core` (tagli e pezzi) e `cmd` (il clic fra i tagli)
- **Da leggere:** [ADR 0060](../../adr/0060-curve-nei-comandi-di-modifica.md),
  punti 1 e 8; [ADR 0035](../../adr/0035-taglio-offset-raccordi-unione.md),
  punti 4–6 e 23; [ADR 0059](../../adr/0059-spline.md), punto 4 (chi toglie i
  punti di passaggio); la decisione D12; in `third_party/solid-space` le
  intestazioni qui sotto; le schede [PT12](PT12-ponte.md) e
  [PT13](PT13-selezione-snap.md); `core/include/tg/core/intersections.hpp`,
  `curve_parts.hpp`; `cmd/src/commands/trim_extend_commands.cpp`

## Intestazioni di solid-space che usa

Il contratto accettato con gli ADR 0019–0023 di solid-space e rivisto in
[`[0.4-CS]` #333](https://github.com/Matleyx78/solid-space/issues/333), al
commit [`5ea4b19`](https://github.com/Matleyx78/solid-space/commit/5ea4b1966f629be4e4ce12fbc9be7c453190fcd3)
di `main` di solid-space (2026-12-02, #365):

- `any_curve.hpp`: `intersectAlong`, `AnyHostIntersections`, `AnyCut`,
  `AnyCutterOverlap`; `intersect` e `AnyOverlap` per due spline con un tratto
  in comune (il punto 5 di «Cosa fare»), corretti da solid-space#470 (PS18);
- `spline.hpp`: `part`, `nearest`, `bounds`;
- `ellipse.hpp`: `nearest`, `endpoints` (già usati dalla 0.8).

## Prima di cominciare

- **Sottomodulo.** Il pacchetto sposta `third_party/solid-space` al commit della
  riga «Sottomodulo di solid-space» della issue: quello che chiude l'ultimo dei
  pacchetti di solid-space che realizzano le intestazioni qui sopra (i pacchetti
  PS della riga «Dipende da»), cioè quello che chiude solid-space#470 (PS18). Se
  la riga manca, fermati ([contratto.md](../../agenti/contratto.md)).
- Prima della pull request confronta le intestazioni al commit di destinazione
  con quelle di `5ea4b19` ([contratto.md](../../agenti/contratto.md), «Prima
  della pull request, se sposti il sottomodulo»).

## File

- `third_party/solid-space` (il sottomodulo, spostato al commit della issue)
- `core/include/tg/core/intersections.hpp`, `core/src/intersections.cpp`
  (catena PT13 → PT18)
- `core/include/tg/core/curve_parts.hpp`, `core/src/curve_parts.cpp` (catena
  PT18 → PT20, PT22)
- `core/include/tg/core/tolerance.hpp`, `core/src/tolerance.cpp` (il commento e
  i rami di `isDegenerate`, catena PT18 → PT20, PT22)
- `core/src/solid_space_bridge.*` (file comune, se servono funzioni)
- `cmd/src/commands/trim_extend_commands.cpp`
- `tests/core/curve_parts_test.cpp`, `tests/core/intersections_test.cpp` (le
  righe nuove), `tests/core/spline_query_test.cpp` (le righe nuove, da PT13), `tests/core/tolerance_test.cpp` (le righe nuove),
  `tests/cmd/trim_extend_command_test.cpp` (le righe nuove)
- `tests/verifica/in-attesa/0.8.2-RT18.txt` (da cancellare)

## Cosa fare

### 1. I tagli (`cutsAlong`)

Ellissi, archi d'ellisse e spline fanno da bordo e da ospite (ADR 0060, punto
1; cambia il commento di `cutsAlong`, che oggi le lascia fuori):

- con un'ellisse o una spline fra ospite e bordi, `intersectAlong` di
  `any_curve.hpp` (`bridge::anyCurveOf`; una polilinea fra i bordi dà un bordo
  per pezzo, con l'indice dell'entità; una polilinea ospite si taglia pezzo per
  pezzo, e un vertice comune a due pezzi è un taglio solo, sul pezzo che
  segue, come oggi); senza, la funzione di oggi, che `any_curve.hpp`
  garantisce uguale bit per bit;
- posizioni con `bridge::positionOf`, che mette la misura nel campo giusto
  per il tipo dell'ospite: la stazione per linee, archi, cerchi e pezzi di
  polilinea (come oggi, quindi `comesBefore` di una linea ospite con un bordo
  d'ellisse o di spline non cambia), il parametro per ellissi e spline;
  l'ordine dei tagli resta quello di solid-space;
- un bordo che condivide un tratto con l'ospite va in `overlapping`, come oggi;
  un bordo rifiutato (`skipped`), una spline che solid-space rifiuta (D12) o
  `omittedBeyondDomain` danno `complete` falso;
- `Extension::Extended` dell'ospite è quella di `any_curve.hpp`: l'ellisse
  intera per un arco d'ellisse, i due raggi per una spline aperta (i tagli sui
  raggi sono `BeforeStart` o `AfterEnd`).

### 2. Il clic (`nearestPosition`)

La precondizione «non un'ellisse» cade:

- **spline:** `closestPosition` di PT13;
- la firma restituisce `std::optional<CurvePosition>`: una diagnosi della
  proiezione è `std::nullopt` e il comando rifiuta l'operazione, senza
  fabbricare una posizione predefinita;
- **ellisse:** il punto e la `Location` di `nearest()` di solid-space; il
  parametro lo calcola Tecnigrafo dal punto, con `robust::atan2` nelle
  coordinate degli assi dell'ellisse, portato in `[0, 2π)`. Serve solo a
  mettere il clic fra i tagli: è la scelta dell'utente, non una decisione
  (ADR 0035, punto 5).

In `trim_extend_commands.cpp`, `comesBefore` confronta per l'ellisse
`(parameter − startParameter)` portato in `[0, 2π)`, perché un arco può
passare per 0, e per la spline il parametro; `isClosedCurve` vale anche per
un'ellisse intera e per una spline chiusa (`isClosed` di PT12); `endsOf` dà gli
estremi di un arco d'ellisse e di una spline aperta (`endpoints()` di
solid-space).

### 3. I pezzi (`partOf`) e i prolungamenti (`extendTo`)

In `curve_parts.hpp` (il commento di ognuna elenca i tipi nuovi):

- **`partOf`, arco d'ellisse:** da `from` a `to` in senso antiorario, con
  `startParameter` e `endParameter` presi dai parametri delle posizioni, bit
  per bit (quelli dell'arco dove manca un estremo). **Ellisse intera:** come il
  cerchio, i due estremi richiesti, `AcrossStart` quando il pezzo passa per il
  parametro 0. Due parametri uguali: `Empty` con `Direct`, `NotRepresentable`
  con `AcrossStart` (un arco non diventa mai un'ellisse intera).
- **`partOf`, spline:** `part()` di solid-space con `bridge::splinePositionOf`
  (dove manca un estremo, `AtStart` con il primo parametro del dominio o
  `AtEnd` con l'ultimo); `AcrossStart` su una chiusa è il tratto che passa per
  l'inizio (`part()`, «Closed spline»). Il risultato con `bridge::splineFrom`:
  i segnali dell'originale senza `kSplineClosed` e `kSplinePeriodic`, poi
  `droppingFitData` (PT12) nel modo del parametro nuovo `drop` (ADR 0059,
  punto 4). `degenerateCurve` dà `Empty`; ogni altra diagnosi
  `NotRepresentable`.
- `PartCourse::SamePlace` dà `Empty` prima di chiamare `part`, anche su una
  chiusa: non può aprire e restituire per errore la curva intera.
- **Il parametro `drop`:** `partOf` ed `extendTo` ricevono in fondo
  `FitDataDrop drop = FitDataDrop::Purge`, che conta solo per una spline:
  `TRIM` lascia `Purge` (`70` 8, T4), `EXTEND` passa `Edit` (`70` 1288, X4 e
  X2, X3 di `autocad-curve-modifica-2`).
- **`extendTo`, arco d'ellisse:** lungo la sua ellisse, il parametro nuovo è
  quello della posizione (`AfterEnd` per tutti e due gli estremi, come per
  l'arco); parametri uguali: `NotRepresentable`. **Spline aperta:** `part()`
  dall'altro estremo fino alla posizione sul raggio, poi come `partOf`, con il
  suo `drop`.
  L'ellisse intera e la spline chiusa non si prolungano (precondizione).

### 4. I comandi

- `TRIM` ed `EXTEND` prendono ellissi e spline come oggetti e come bordi; un
  pezzo degenere per la regola delle tolleranze non resta (ADR 0036, punto 5).
- `core::isDegenerate(Entity, ToleranceRule)` aggiunge rami per `Ellipse` e
  `Spline`, senza passare da `bridge::curveOf`; il commento diventa «the curve
  of a line, arc, circle, ellipse or spline … A polyline and a text: false». Una
  funzione privata
  `curveDiameter` calcola la massima distanza fra due punti della curva:
  analiticamente per l'ellisse e, per la spline, con suddivisione dei tratti e
  `bounds()` di solid-space come limite superiore finché la differenza dal
  migliore limite inferiore non supera epsilon(M). Il pezzo è degenere se il
  limite superiore è entro epsilon(M); nella fascia larga epsilon(M) fra i due
  limiti l'esito è libero e i casi non lo impongono. Dati che solid-space
  rifiuta restano non degeneri, come oggi. Non si usa la corda: un pezzo che
  torna all'inizio ma sporge di 10 non è degenere.
- Un'ellisse intera tagliata diventa un arco d'ellisse, un `ELLIPSE` (ADR
  0060, punto 1); fra due linee, il clic toglie la calotta dal suo lato (T4,
  T5 di `autocad-curve-modifica-2`).
- Una spline che solid-space rifiuta (D12): come oggetto, `Cannot trim that
  object.` / `Cannot extend that object.`; come bordo non taglia, come oggi i
  dati fuori dominio (ADR 0035, punto 23).

### 5. Due spline con un tratto in comune (da PT13)

`intersect(a, extendA, b, extendB)` di `intersections.hpp` con due spline è di
PT13, ma due spline con un tratto in comune restano fuori da PT13 perché
`intersect()` di `any_curve.hpp` non terminava (richiesta solid-space#466). Qui,
con il sottomodulo al commit che chiude solid-space#470 (PS18), quel caso dà i
tratti comuni da `AnyOverlap` (`whole` come il contratto: vero solo per due
spline chiuse che coincidono), come la scheda di PT13 chiede per le altre curve,
e lo snap *Intersezione* vicino a due spline sovrapposte risponde, con le regole
di oggi (i tratti comuni non danno punti). Gli stessi calcoli servono ai tagli
(`intersectAlong`, `AnyCutterOverlap`).

## Regole della tappa che valgono qui

- Le posizioni di solid-space vanno a `partOf` ed `extendTo` così come sono;
  le stazioni e i parametri servono solo a mettere il clic fra i tagli (#359).
- EXTEND prende dalla lista del kernel il primo taglio sul raggio interessato,
  `BeforeStart` o `AfterEnd`, senza ricostruirne l'ordine dai parametri. Nel
  ramo misto, una spline rifiutata e punti omessi restano diagnosi; un vecchio
  bordo ridotto esattamente a un punto è soltanto innocuo.
- **D12**, come sopra.
- File comuni: `core/src/solid_space_bridge.*`, `tests/CMakeLists.txt`.

## Test richiesti

- `intersections_test.cpp`: `cutsAlong` con un'ellisse ospite e bordo, una
  spline ospite e bordo, una polilinea con una spline, i raggi di una spline
  estesa, una spline rifiutata.
- `spline_query_test.cpp` (i test spostati da PT13): `intersect` fra due
  spline identiche aperte (un solo `AnyOverlap` dall'inizio alla fine, `whole`
  falso), fra due spline chiuse identiche (un solo `AnyOverlap`, `whole` vero),
  fra una spline e la sua copia con i punti di controllo in ordine inverso, e
  fra due spline dritte con un tratto comune parziale (un solo `AnyOverlap`);
  `findSnap` con *Intersezione* vicino a due spline sovrapposte risponde
  (nessun punto dal tratto comune).
- `curve_parts_test.cpp`: `partOf` di un arco d'ellisse, di un'ellisse intera
  (con `AcrossStart`), di una spline aperta e chiusa; `extendTo` di un arco
  d'ellisse dai due estremi, di una spline sul raggio dai due estremi;
  parametri uguali e `SamePlace` su una chiusa (risultato `Empty`, senza
  chiamare `part`); un tratto con corda nulla ma sporgenza 10 non è scartato;
  diagnosi di `nearestPosition` dà `std::nullopt`.
- `tolerance_test.cpp`: un arco d'ellisse con semiassi entro epsilon(M) e una
  spline con i punti di controllo entro epsilon(M) sono degeneri; una spline
  aperta che torna all'inizio ma sporge di 10 e una spline rifiutata da
  solid-space non sono degeneri.
- `trim_extend_command_test.cpp`: un arco d'ellisse che passa per 0 tagliato
  dalle due parti; T4 e T5; EXTEND di una spline dai due estremi; una linea
  ospite tagliata da un'ellisse e da una spline, con il clic da una parte e
  dall'altra di un taglio interno (T1, T2 di `autocad-curve-modifica`).

## Fatto quando

- I casi di RT18 passano.
- La CI è verde.

## Prova a secco dei riferimenti

```text
# casi/trim/curve-autocad/script.tgs
OPEN
ingresso.dxf
TRIM

<clic su T3, dal lato tolto in AutoCAD>
<clic su T4>

EXTEND

<clic su X3, vicino all'estremo prolungato>
<clic su X4>

```

Righe da controllare: le `ELLIPSE` e le `SPLINE` dopo ogni comando, con i dati
di T1–T4 e X1–X4 di `autocad-curve-modifica.dxf` letti con l'oracolo (i
parametri e i punti entro l'errore di solid-space; i segnali e l'assenza dei
punti di passaggio esatti); gli stessi casi per T1–T5 e X1–X3 di
`autocad-curve-modifica-2.dxf`. L'`ingresso.dxf` ha le entità prima dei
comandi, prese dalle ricette (le stesse coordinate), e i clic sono quelli delle
ricette.

- **Strumenti:** righe di `main`; le righe `SPLINE` (PT7) ed `ELLIPSE` del
  rapporto; l'oracolo per i dati dei file (PT2).
- **Dipendenze:** PT18; `main` per il resto.
- **Fonte:** `autocad-curve-modifica` e `autocad-curve-modifica-2`, con le
  cronologie (i messaggi); i punti di taglio dall'archivio dei casi di
  solid-space per `any_curve.hpp`, che li confronta con questi file.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** ADR 0060, punto 1; ADR 0035, punti 4–6; ADR 0059,
  punto 4; D12.
