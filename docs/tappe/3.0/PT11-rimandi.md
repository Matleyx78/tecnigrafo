# [3.0-PT11] `schematic`: i rimandi

- **Tappa:** 3.0 — [piano](../3.0-modello-degli-schemi.md)
- **Issue:** #…
- **Difficoltà:** facile
- **Agente:** codex
- **Modello e impegno:** leggero; impegno medio
- **Riferimenti:** issue `[3.0-RT11]` (#…), agente claude
- **Dipende da:** PT10, RT11
- **Modulo:** `schematic`
- **Da leggere:** [ADR 0066](../../adr/0066-modello-degli-schemi.md), punto 9; [PT4](PT4-scheletro-e-domande.md); [PT7](PT7-fogli.md)

## File

- `schematic/include/tg/schematic/cross_reference.hpp`,
  `schematic/src/cross_reference.cpp`
- `schematic/questions/cross_reference_questions.cpp`
- `tests/schematic/cross_reference_test.cpp`

## Cosa fare

1. **Il testo:** `/1.3` nello stesso `=` e `+`; altrimenti `=A2+Q1/1.3`, con le sole parti
   diverse. Il paragone è fra il foglio di chi rimanda e quello di destinazione, senza le
   cornici.
2. **Senza cartiglio** il simbolo non ha un rimando.
3. **Chi rimanda a chi:** ogni simbolo di un componente agli altri; uno `slave` al `master`;
   una parte al suo componente e viceversa; un rimando di foglio al suo compagno.
4. **Il controllo di `TG_XREF`,** se non è vuoto, in `checkCrossReferences`, che
   `buildModel` chiama già:
   - uno `slave`, una parte o un rimando di foglio: il testo è quello del punto 1,
     altrimenti `wrong-xref`;
   - un `master`: `TG_XREF` nella libreria elenca i morsetti dei contatti
     (`13-14 23-24`), non i rimandi. Si controlla che ogni coppia sia di un suo contatto;
     una in più, o una che manca, è `wrong-xref`.
5. **Con `ambiguous-slave`** (PT9) il contatto non ha rimandi, e il `TG_XREF` suo e delle
   bobine con la stessa sigla non si controlla: l'avviso c'è già.
6. Il soggetto dell'avviso è la sigla del simbolo, `: ` e il testo calcolato.

## Regole della tappa che valgono qui

- Il file delle domande di questo passo dichiara realizzati i suoi tipi di avviso
  ([PT4](PT4-scheletro-e-domande.md), sezione 4): prima `sch-warnings` non li sa chiedere.
- Il disegno non si corregge: l'avviso dice il testo giusto.

## Test richiesti

- L'elettrovalvola dell'ADR: `+Q1/2.c` dalla valvola, `+M1/3.c` dalla bobina nella cornice.
- Stesso foglio, fogli diversi, `=` diverso, `+` diverso; un componente senza cartiglio.
- Due bobine con la stessa sigla e un contatto, tutti con `TG_XREF`: nessun `wrong-xref`.
- `TG_XREF` giusto, sbagliato e vuoto, per `slave`, `master` e rimando di foglio.

## Fatto quando

- I casi di RT11 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/schemi/rimandi/domande.tgq
E = DXF source=schemi-elettrico
P = DXF source=schemi-pneumatico
S = SCHEMATIC E P
? sch-xrefs S "=A1+Q1-K1" -> …
? sch-xrefs S "=A1+M1-1V1" -> …
? sch-warnings S kinds=wrong-xref -> …
```

- **Strumenti:** le domande annunciate da PT4.
- **Dipendenze:** i due disegni d'esempio; quello elettrico ha apposta un `TG_XREF` sbagliato; PT10 per i rimandi di foglio.
- **Risposte condivise:** nessuna: le domande sono nuove, e gli avvisi si chiedono con `kinds=`.
- **Regole già scritte:** la colonna di PT7.
