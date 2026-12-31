# [3.0-PT13] I documenti del modulo `schematic` e i criteri di chiusura

- **Tappa:** 3.0 — [piano](../3.0-modello-degli-schemi.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: nessun comportamento; l'esempio completo è già verificato con RT11 e RT12
- **Dipende da:** PT11, PT12
- **Modulo:** `schematic` e documenti
- **Da leggere:** [ADR 0066](../../adr/0066-modello-degli-schemi.md); i criteri di chiusura del
  [piano](../3.0-modello-degli-schemi.md), sezione 3; `docs/formati/cadx.md` come modello

## File

- `tests/schematic/model_test.cpp`
- `docs/formati/schemi.md` (nuovo): il contratto per chi disegna i simboli
- `docs/ARCHITETTURA.md`: la riga del modulo e la freccia

## Cosa fare

1. **I criteri di chiusura** del piano: la pull request ha una tabella con il caso o il
   test che verifica ciascuno. Se uno non ce l'ha, è un buco da segnalare.
2. **`docs/formati/schemi.md`:** ogni attributo `TG_…` che il modello legge, dove sta, che
   valori ha, un esempio; i layer; il cartiglio, le etichette e la cornice; che cosa
   succede se manca. Rimanda all'ADR per i perché e non lo ripete.
3. **`docs/ARCHITETTURA.md`:** `schematic` nella tabella dei moduli e nel grafo.

## Regole della tappa che valgono qui

- Nessuna modifica a `schematic/src/`: un difetto che si trova qui è una issue.
- `docs/ARCHITETTURA.md` lo cambia anche PT7 della 0.8.6 (#1382), che sarà unito molto
  prima.

## Test richiesti

- Il documento dopo `buildModel` è uguale alla copia di prima, sui due disegni.
- Due `buildModel` di seguito danno lo stesso modello.

## Fatto quando

- Tutti i criteri di chiusura hanno il loro caso o test; la CI è verde.
