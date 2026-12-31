# [3.0-PT1] Revisione delle interfacce del modulo `schematic`

- **Tappa:** 3.0 — [piano](../3.0-modello-degli-schemi.md)
- **Issue:** #…
- **Difficoltà:** impegnativa
- **Agente:** codex
- **Modello e impegno:** forte; impegno alto
- **Riferimenti:** non servono: è una revisione di documenti; verbale nella issue
- **Dipende da:** —
- **Modulo:** nessuno: il lavoro sta nella issue, non in una pull request
- **Da leggere:** la lista di controllo di
  [CONTRATTI.md di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/CONTRATTI.md),
  punti 1–11; l'[ADR 0066](../../adr/0066-modello-degli-schemi.md) per intero; le schede qui sotto

## File

- Nessuno.

## Cosa fare

Ogni punto della lista, per ogni tipo e funzione nuova e per ogni passaggio da una
all'altra. Le interfacce sono quasi tutte in una scheda sola:

| Scheda | Interfacce nuove |
|---|---|
| [PT3](PT3-aggancio-domande.md) | `QuestionExtension`, `ExtensionQuestion`, `ExtensionContext` |
| [PT4](PT4-scheletro-e-domande.md) | tutti i tipi del modello, le funzioni di ogni passo, `buildModel`, il catalogo `sch-…` |
| [PT5](PT5-sigle.md)–[PT12](PT12-liste.md) | che cosa fa ogni passo, con i suoi avvisi |

Insisti su:

- **chi legge che cosa:** ogni passo riceve solo ciò che i passi prima hanno prodotto.
  Controlla che niente serva prima di essere calcolato, e che nessuna informazione si
  perda fra un passo e l'altro (il fluido di una sigla, il dominio di una porta, la
  parte di un componente);
- **gli avvisi:** ogni avviso dell'ADR ha un solo passo che lo emette e un nome solo;
- **l'ordine:** stesso ingresso, stessa uscita. Nessun elenco deve dipendere da un
  contenitore non ordinato;
- **i casi degeneri:** disegno vuoto, simbolo senza porte, filo di lunghezza zero, due
  fili sovrapposti, un cartiglio con i due angoli uguali, una sigla vuota;
- **che basti `core`:** che cosa manca nelle sue intestazioni pubbliche, se manca.

## Regole della tappa che valgono qui

- I buchi li decide il responsabile in [DECISIONI.md](../../DECISIONI.md), e una pull
  request li applica alle schede e chiude la issue.

## Test richiesti

- Nessuno.

## Fatto quando

- Il verbale è nella issue, con un elenco per scheda, anche vuoto.
