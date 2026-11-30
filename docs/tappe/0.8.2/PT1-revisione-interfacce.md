# [0.8.2-PT1] Revisione delle interfacce: la `SPLINE` nel modello, `BREAK`, `LENGTHEN` e `SPLINE` per vertici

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
  punti 1–11; gli ADR [0058](../../adr/0058-spline.md) e
  [0059](../../adr/0059-curve-nei-comandi-di-modifica.md) per intero;
  [ADR 0044](../../adr/0044-entita-composte-e-geometria-generata.md), punti 1
  e 2; [ADR 0052](../../adr/0052-ellisse.md), punti 2–4 (come è fatta
  l'ellisse, che la spline imita); [ADR 0035](../../adr/0035-taglio-offset-raccordi-unione.md),
  punti 5 e 23; [REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezioni 1–3,
  punti 8–10 (le regole N1–N3 decise il 2026-11-30); le schede qui sotto e il codice che
  toccano; [dxf-di-prova.md](dxf-di-prova.md)

## Perché

Le schede qui sotto aggiungono un tipo al variant delle entità e a quello della
geometria generata, che ogni modulo visita, e funzioni nuove di `core` che i
comandi chiamano: prima che partano si controllano con la lista
([tappe/0000-modello.md](../0000-modello.md), sezione 6). Chi le ha scritte ha
già passato la lista sul codice che chiamano (la pull request del piano lo dice
scheda per scheda); questa revisione parte da lì e porta al responsabile solo i
buchi veri.

## Che cosa si rivede

| Scheda | Interfacce nuove | Come usa le altre |
|---|---|---|
| [PT5](PT5-scheletro.md) | `core::Spline`, le costanti dei segnali, il tipo nel variant `Entity` e in `GeneratedShape`, le funzioni per tipo | ADR 0044, punto 1; le visite dei moduli |
| [PT6](PT6-spline-core.md) | `supported`, `pointAt`, `domain`, `transformed`, `withoutFitData`, le funzioni per tipo con il comportamento prima del contratto | `transformedShape`, `explodeInsert`, `entityTypeName` |
| [PT3](PT3-break.md) | `breakEntity`, `BreakResult` | `closestPoint`, `nearestPosition`, `partOf` (`curve_parts.hpp`) |
| [PT4](PT4-lengthen.md) | `lengthOf`, `includedAngleOf`, `lengthened`, `LengthenChange` | `length()` delle entità, `partOf`, `extendTo` |
| [PT10](PT10-spline-cv.md) | `controlSpline` | PT6; il protocollo dei comandi |

## Come

Ogni punto della lista, per ogni tipo e funzione e per ogni passaggio da una
all'altra. Insisti su:

- che cosa vuol dire una `Spline` valida e che cosa resta non gestito
  (grado, nodi, pesi, Z, normale), e se il lettore di PT8 e i controlli di PT6
  dicono la stessa cosa;
- i segnali del gruppo 70 che il modello conserva e quelli che cambia
  (`withoutFitData`, `controlSpline`), contro i file di AutoCAD di
  [dxf-di-prova.md](dxf-di-prova.md);
- la valutazione per lo schermo di PT6 (D1): che nessuna decisione la usi
  (selezione, snap, comandi);
- i due punti di `BREAK` e l'estremo di `LENGTHEN`, proiettati da Tecnigrafo:
  ordine, pareggi, il cerchio e la polilinea chiusa, i pezzi degeneri; le
  regole N1–N3 (REGOLE-NUMERICHE.md, sezione 3, punti 8–10);
- che cosa arriva al chiamante (punto 11): dove una scheda passa avanti una
  stazione arrotondata come se fosse esatta (#359).

Il verbale va nella issue, con un elenco per scheda. I buchi li decide il
responsabile in [DECISIONI.md](../../DECISIONI.md), e una pull request li
applica alle schede e chiude la issue (tappe/0000-modello.md, sezione 6).

## Fatto quando

- Il verbale è nella issue e ogni scheda della tabella ha il suo elenco, anche
  vuoto.
