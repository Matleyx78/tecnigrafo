# [3.0-PT13] Lo schema d'esempio da capo a fondo e i documenti del modulo

- **Tappa:** 3.0 — [piano](../3.0-modello-degli-schemi.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[3.0-RT13]` (#…), agente codex
- **Dipende da:** PT11, PT12, RT13
- **Modulo:** `schematic` e documenti
- **Da leggere:** [ADR 0066](../../adr/0066-modello-degli-schemi.md); i criteri di chiusura del
  [piano](../3.0-modello-degli-schemi.md), sezione 3; `docs/formati/cadx.md` come modello

## File

- `schematic/src/` (solo i difetti che l'esempio fa vedere)
- `docs/formati/schemi.md` (nuovo): il contratto per chi disegna i simboli
- `docs/ARCHITETTURA.md`: la riga del modulo e la freccia

## Cosa fare

1. **I casi di RT13** sui due disegni d'esempio insieme: distinta, lista dei fili, piano
   dei morsetti, rimandi, avvisi. I pezzi sono già verificati uno per uno: qui si vede se
   stanno insieme. Un difetto si corregge nel file del suo passo, e la pull request dice
   quale.
2. **`docs/formati/schemi.md`:** ogni attributo `TG_…` che il modello legge, dove sta, che
   valori ha, un esempio; i layer; il cartiglio, le etichette e la cornice; che cosa
   succede se manca. Rimanda all'ADR per i perché e non lo ripete.
3. **`docs/ARCHITETTURA.md`:** `schematic` nella tabella dei moduli e nel grafo.

## Regole della tappa che valgono qui

- Se un caso di RT13 contraddice un caso già unito, è un riferimento da contestare, non
  codice da adattare ([pacchetto.md](../../agenti/pacchetto.md)).
- `docs/ARCHITETTURA.md` lo cambia anche PT7 della 0.8.6 (#1382), che sarà unito molto
  prima.

## Test richiesti

- Il documento dopo `buildModel` è uguale alla copia di prima, sui due disegni.
- Due `buildModel` di seguito danno lo stesso modello.

## Fatto quando

- I casi di RT13 passano, tutti i criteri di chiusura hanno il loro caso, la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/schemi/esempio-completo/domande.tgq
E = DXF source=schemi-elettrico
P = DXF source=schemi-pneumatico
S = SCHEMATIC E P
? sch-bom S -> …
? sch-wires S -> …
? sch-terminals S "=A1+Q1-X1" -> …
? sch-xrefs S "=A1+M1-1V1" -> …
? sch-warnings S kinds=wrong-xref,orphan-slave,near-miss,unnumbered-wire -> …
```

- **Strumenti:** le domande annunciate da PT4.
- **Dipendenze:** i due disegni d'esempio. RT13 ricava le liste **dal disegno**, con ezdxf e a occhio dalla stampa, senza guardare le risposte degli altri RT: è il controllo indipendente che il criterio di chiusura chiede.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** tutte quelle delle schede PT5–PT12.
