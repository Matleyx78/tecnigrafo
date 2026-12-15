# [0.8.3-PT33] `script`: l'annuncio delle domande dei DWG

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** facile
- **Agente:** claude
- **Modello e impegno:** leggero; impegno basso
- **Riferimenti:** non servono: solo annunci, che rispondono "not implemented
  yet" e che i casi dei RT usano da subito
- **Dipende da:** —
- **Modulo:** `script` (più `docs/verifica/domande.md`)
- **Da leggere:** [LAVORO-IN-PARALLELO.md](../../LAVORO-IN-PARALLELO.md),
  «Preparare il piano» (gli strumenti dei riferimenti su `main` o nell'onda 0);
  [docs/verifica/domande.md](../../verifica/domande.md), «File»;
  `script/src/question_table.cpp` (le righe con `function` vuota: le domande
  annunciate della 0.7 e della 0.8.1), `script/src/announced_questions.cpp`,
  `script/src/file_questions.cpp` (le definizioni `DXF` e `CADX`, il
  `NotImplemented` di `io` che ferma il file); la scheda
  [PT4](PT4-domande-dwg.md), che le realizza

## Perché

I riferimenti dei tipi si scrivono con le domande dei DWG, e le regole
chiedono che i loro strumenti siano su `main` o nell'onda 0. Le domande vere
(PT4) si scrivono sopra l'interfaccia di `readDwg` (PT3), che passa prima
dalla revisione PT1, quindi non possono stare nell'onda 0. Si separano come
nelle tappe passate: qui il **testo** delle domande e delle definizioni, che
basta a scrivere i casi, e una risposta "not implemented yet" (i casi restano
in attesa e il controllo anticipato si ferma lì, ADR 0037); in PT4 le
risposte vere.

## File

- `docs/verifica/domande.md` («File»: le definizioni `DWG` e le domande
  `twin`, `versions`, `recode`, `raw`, con la forma degli argomenti e delle
  risposte di [PT4](PT4-domande-dwg.md), punti 1–7, e la riga «annunciate
  fino a PT4 della 0.8.3; `twin` e `raw` senza `types=` fino a PT30»)
- `script/src/question_table.cpp` (file comune: le quattro righe, con
  `function` vuota)
- `script/src/file_questions.cpp` (la parola `DWG` nelle definizioni)
- `tests/script/questions_test.cpp` (i casi nuovi)

## Cosa fare

1. **Le domande annunciate.** `twin`, `versions`, `recode` e `raw` entrano in
   `kQuestions` con la forma della risposta di PT4 e `function` vuota, sotto
   un commento «Stage 0.8.3: announced before the reference cases are
   written»: rispondono `error: question not implemented yet`, come le
   annunciate della 0.8.1.
2. **La definizione annunciata.** `D = DWG source=<nome>` e
   `D = DWG file=<nome>` si leggono con le regole dei nomi di `DXF` e fermano
   il file con un `ParseError` che ha `notImplemented` vero ("not implemented
   yet"), come una definizione su un formato che `io` non sa ancora leggere.
   Un nome non valido resta un errore del file.
3. **Il catalogo** in `domande.md`: il testo di PT4 per le definizioni e le
   domande (argomenti, `types=`, forma delle risposte), con la riga degli
   annunci. PT4 lo completa con le regole del confronto, senza cambiare la
   forma.

## Regole della tappa che valgono qui

- Nessun comportamento nuovo oltre all'annuncio: niente `readDwg`, niente
  confronto.
- File comuni: `script/src/question_table.cpp` (PT4 dopo).

## Test richiesti

- Le quattro domande rispondono `error: question not implemented yet`; una
  domanda con un nome sbagliato resta un errore.
- `D = DWG source=x` ferma il file con `notImplemented` vero, senza errore di
  sintassi; `D = DWG source=X_1` è un nome non valido.
- `answerQuestionsUntilFrontier`: la frontiera alla definizione `DWG`.

## Fatto quando

- Le domande e la definizione sono annunciate e descritte in `domande.md`; la
  CI è verde.
