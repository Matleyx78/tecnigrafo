# [0.8.2-PT11] Revisione delle interfacce: schede dopo il contratto

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** impegnativa
- **Agente:** codex
- **Modello e impegno:** forte; impegno alto
- **Riferimenti:** non servono: è una revisione di documenti; verbale nella
  issue
- **Dipende da:** —
- **Modulo:** nessuno: il lavoro sta nella issue, non in una pull request
- **Da leggere:** la lista di controllo di
  [CONTRATTI.md di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/CONTRATTI.md),
  punti 1–11; gli ADR [0059](../../adr/0059-spline.md) e
  [0060](../../adr/0060-curve-nei-comandi-di-modifica.md) per intero;
  [ADR 0035](../../adr/0035-taglio-offset-raccordi-unione.md), punti 1, 5,
  10, 13, 17–20 e 23; [ADR 0052](../../adr/0052-ellisse.md), punti 4 e 6;
  le decisioni D11–D18 del piano e [DECISIONI.md](../../DECISIONI.md),
  2026-12-02; in solid-space, al commit
  [`5ea4b19`](https://github.com/Matleyx78/solid-space/commit/5ea4b1966f629be4e4ce12fbc9be7c453190fcd3),
  `spline.hpp`, `arc_length.hpp`, `any_curve.hpp`, `free_offset.hpp`,
  `any_tangency.hpp`, `spline_fit.hpp` e gli ADR 0019–0023; le schede qui
  sotto e il codice di `core` e `cmd` che toccano;
  [dxf-di-prova.md](dxf-di-prova.md)

## Perché

Le schede qui sotto, scritte dopo la revisione del contratto della gemella
([`[0.4-CS]` #333](https://github.com/Matleyx78/solid-space/issues/333)),
aggiungono funzioni nuove a `core` e cambiano quelle dei comandi di modifica
(`intersect`, `cutsAlong`, `partOf`, `extendTo`, `offsetEntity`, `fillet`,
`join`), che i comandi chiamano. Prima che partano si controllano con la lista
([tappe/0000-modello.md](../0000-modello.md), sezione 6). Chi le ha scritte ha
passato la lista sulle intestazioni di solid-space che citano; questa
revisione controlla le interfacce di Tecnigrafo e come passano i risultati di
solid-space da una funzione all'altra, e porta al responsabile solo i buchi
veri.

## Che cosa si rivede

| Scheda | Interfacce nuove o cambiate | Come usa le altre |
|---|---|---|
| [PT12](PT12-ponte.md) | `CurvePosition::parameter`; nel ponte `splineOf`, `splineFrom`, `anyCurveOf`, `anyPiecesOf`, `positionOf`, `splinePositionOf`; `acceptedBySolidSpace`, `isClosed` della spline | `spline.hpp`, `any_curve.hpp`; PT6 |
| [PT13](PT13-selezione-snap.md) | `distance`, `closestPoint`, `closestPosition`, `intersects`, `isInsideOf` della spline; `intersect` e `tangentPoints` con la spline; gli snap | `nearest`, `bounds`, `withinRectangle`, `meetsRectangle`, `intersect` di `any_curve.hpp`, `pointAtDistance`, `tangentsFrom`, `perpendicularFeet` |
| [PT14](PT14-spline-fit.md) | `fitSplineOf`, `FitRequest` | `fitSpline`; PT10 |
| [PT15](PT15-splinedit-core.md) | le operazioni di `splinedit.hpp` | `fitSpline`, `kinkSpline`, `insertKnot`, `elevateDegree`, `toPolyline`; `closestPosition` di PT13 |
| [PT16](PT16-splinedit.md) | il comando `SPLINEDIT` | PT15; `joinIntoSpline` di PT21 |
| [PT17](PT17-grip.md) | `gripPointsOf`, `moveGripOf` della spline | PT15 |
| [PT18](PT18-trim-extend.md) | `cutsAlong`, `nearestPosition`, `partOf`, `extendTo` con ellissi e spline | `intersectAlong`, `part`, `nearest` |
| [PT19](PT19-offset.md) | `OffsetResult::more`, `offsetEntity` con ellissi e spline; il lato (D13) | `offsetCurve` di `free_offset.hpp`, `nearest` |
| [PT20](PT20-fillet.md) | `fillet` con ellissi e spline | `fillet` di `any_tangency.hpp`; `partOf`, `extendTo` di PT18 |
| [PT21](PT21-join.md) | `join`, `joinToSource` con ellissi e spline; `joinIntoSpline` | `onSameEllipse`, `joinToSpline`, `endpoints` |
| [PT22](PT22-break-lengthen-curve.md) | `breakEntity`, `lengthOf`, `lengthened` con ellissi e spline | `part`, `nearest`, `length`, `pointAtDistance`; PT3, PT4, PT18 |
| [PT23](PT23-proprieta.md) | le proprietà della spline; `~length` dell'ellisse | `length`, `area` di `arc_length.hpp` |

## Come

Ogni punto della lista, per ogni tipo e funzione e per ogni passaggio da una
all'altra. Insisti su:

- **Che cosa arriva al chiamante** (punto 11): le posizioni di solid-space
  (`AnyPosition`, `SplinePosition`) passate a `partOf`, `extendTo` e `part()`
  senza essere ricostruite da punti arrotondati (#359); le stazioni e i
  parametri usati solo per mettere il clic fra i tagli (ADR 0035, punto 5),
  mai per decidere;
- **le fasce** della spline e dell'ellisse (spline.hpp, «What is exact and
  what is rounded»): dove una scheda tratta come certo un esito che il
  contratto lascia libero nella fascia, e dove un riferimento ne dipenderebbe;
- **D12**: che ogni funzione di selezione, snap e modifica tratti allo stesso
  modo una spline che solid-space rifiuta, e che le trasformazioni restino
  esatte;
- **D13**: il lato di `OFFSET` letto da Tecnigrafo sulla tangente nel punto più
  vicino, e il caso del punto sulla curva;
- i segnali del gruppo 70 e i punti di passaggio che ogni comando conserva o
  toglie, contro i file di [dxf-di-prova.md](dxf-di-prova.md);
- gli esiti che diventano messaggi: ogni diagnosi e ogni esito di solid-space
  ha il suo messaggio di AutoCAD, e nessuno cambia il disegno a metà.

Il verbale va nella issue, con un elenco per scheda. I buchi li decide il
responsabile in [DECISIONI.md](../../DECISIONI.md), e una pull request li
applica alle schede e chiude la issue (tappe/0000-modello.md, sezione 6). Un
buco che sta nel contratto di solid-space e non nella scheda segue la strada
di [contratto.md](../../agenti/contratto.md), «Un buco nel contratto».

## Fatto quando

- Il verbale è nella issue e ogni scheda della tabella ha il suo elenco, anche
  vuoto.
