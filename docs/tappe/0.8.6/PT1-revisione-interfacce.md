# [0.8.6-PT1] Revisione delle interfacce: punti e rette, le misure, `STRETCH`, `DIVIDE`, le larghezze

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** impegnativa
- **Agente:** codex
- **Modello e impegno:** forte; impegno alto
- **Riferimenti:** non servono: è una revisione di documenti; verbale nella issue
- **Dipende da:** —
- **Modulo:** nessuno: il lavoro sta nella issue, non in una pull request
- **Da leggere:** la lista di controllo di
  [CONTRATTI.md di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/CONTRATTI.md),
  punti 1–11; l'[ADR 0064](../../adr/0064-punti-e-rette-illimitate.md) per
  intero; [ADR 0044](../../adr/0044-entita-composte-e-geometria-generata.md),
  punti 1 e 2; [ADR 0007](../../adr/0007-indice-spaziale.md); le schede qui sotto
  e il codice che toccano

## File

- Nessuno.

## Cosa fare

Ogni punto della lista, per ogni tipo e funzione nuova e per ogni passaggio da
una all'altra. Le schede da rivedere:

| Scheda | Interfacce nuove |
|---|---|
| [PT3](PT3-tipi-core.md) | `Point`, `XLine`, `Ray`, `PointStyle`; le entità senza ingombro in `Document::query()`; `carrierOf()` |
| [PT5](PT5-misure.md) | `areaOf`, `perimeterOf`, `signedAreaOf` |
| [PT7](PT7-zoom-pan-regen.md) | `fittedView`, con le due scale inverse (pixel per unità, unità per pixel); `drawingLimits` |
| [PT8](PT8-stretch.md) | `stretchedIn`, con la finestra di ogni oggetto che arriva da `SelectionInput` |
| [PT17](PT17-divide-measure.md) | `divisionPoints`, `measurePoints` |
| [PT21](PT21-larghezze.md) | `widthRegions` |

Insisti su:

- **il secondo punto della retta portante** (ADR 0064, punto 4; `carrierOf`): con
  una base a coordinate grandi e una direzione lunga 1, `base + direzione` si
  arrotonda e la retta ruota. Controlla che la regola N1
  ([REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 1, punto 9) tenga
  l'errore entro quello delle altre costruzioni, e che cosa succede vicino a
  `kMaxCoordinate`;
- chi chiama `Document::query()` ed `extents()` (`document_query.cpp`,
  `command_runner.cpp`, `cad_view.cpp`) e che cosa vede con una retta senza
  ingombro, da sola e dentro un inserimento;
- che cosa vuol dire una retta valida e che cosa resta non gestito, uguale fra il
  lettore di PT13 e `supported()` di PT3;
- `solid-space`: che non serva davvero nessuna richiesta (piano, sezione 5).

## Regole della tappa che valgono qui

- I buchi li decide il responsabile in [DECISIONI.md](../../DECISIONI.md), e una pull request li applica alle schede e chiude la issue.

## Test richiesti

- Nessuno.

## Fatto quando

- Il verbale è nella issue, con un elenco per scheda, anche vuoto.
