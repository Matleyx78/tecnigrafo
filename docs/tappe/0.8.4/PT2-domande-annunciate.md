# [0.8.4-PT2] `script`: domande del DWG in scrittura, annunciate

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** facile
- **Agente:** codex
- **Modello e impegno:** leggero; impegno medio
- **Riferimenti:** non servono: cambia il catalogo delle domande; lo provano i test di `script`
- **Dipende da:** #1401 (F14, che cambia `file_questions.cpp` e `domande.md`); le issue della 0.8.6 che toccano `question_table.cpp` o `domande.md` e che all'apertura sono in lavoro (#1387, #1389)
- **Modulo:** `script` (più `docs/verifica/domande.md`)
- **Da leggere:** [verifica/domande.md](../../verifica/domande.md), "I DWG"; `script/src/question_table.hpp`; `script/src/questions.cpp` (dove una riga con funzione `nullptr` diventa "non ancora"); [ADR 0037](../../adr/0037-controllo-anticipato-dei-riferimenti.md), punto 4

## File

- `docs/verifica/domande.md` (sezione "I DWG")
- `script/src/question_table.hpp`, `script/src/question_table.cpp`,
  `script/src/questions.cpp`
- `script/src/dwg_questions.cpp`, `script/src/dwg_questions.hpp`,
  `script/src/file_questions.cpp`
- `tests/script/dwg_questions_test.cpp`, `tests/script/case_check_test.cpp`

## Cosa fare

1. **Il catalogo** descrive tre cose nuove:

   | Domanda | Risposta | Significato |
   |---|---|---|
   | `rebuild W [types=A,B]` | `same`, o `<TIPO> <handle> <codice>; …; missing <TIPO> <n>; none <TIPO>` | ogni oggetto decodificato si ricostruisce dai **soli** gruppi DXF e i gruppi si confrontano (`io::rebuildDwg`) |
   | `losses D as=<formato>` | `none`, o `<TIPO> <n>; …` in ordine alfabetico, poi `basic TABLESTYLE "<nome>"; …` | che cosa si perde salvando `D` in `dxf`, `cadx`, `dwg2010`, `dwg2013` o `dwg2018` (`io::saveLosses`) |
   | `roundtrip D [as=…]` | come oggi | accetta anche `as=dwg2010`, `as=dwg2013`, `as=dwg2018`; per un disegno `DWG` senza `as=` scrive nella versione letta |

   `rebuild` non risponde mai `same` a vuoto: un tipo chiesto con `types=` di cui il file
   non ha nessun oggetto decodificato dà `none <TIPO>`; un tipo che non si sa ancora
   riempire, `missing <TIPO> <n>`. Con `types=HEADER`, e senza `types=`, confronta anche
   le variabili d'intestazione, con il nome al posto dell'handle e del codice
   (`HEADER $DIMSCALE`). Interi, handle, testi e reali copiati sono uguali
   esattamente; i reali calcolati entro 1e-9 assoluto, salvo le fasce N1 e N2 di
   REGOLE-NUMERICHE.md.
2. **La definizione di "identico" per un DWG**, nel catalogo:
   - **stessa versione, da DWG:** ogni oggetto grezzo e ogni sezione conservata ha
     gli stessi byte; ogni altro oggetto, riletto, dà gli stessi gruppi DXF entro
     le tolleranze; stesse classi, nello stesso ordine; i handle non cambiano.
     Fanno eccezione `$HANDSEED` e la sezione `AcDb:AppInfo`, che è la firma di
     Tecnigrafo (ADR 0062, punto 14);
   - **da DXF, `.cadx` o un'altra versione:** il DWG riletto dà le stesse entità
     nella forma del rapporto (il confronto di `versions`), e gli stessi layer,
     tipi di linea, stili e blocchi. Ciò che si perde non è una
     differenza ma si dice in fondo, come in `losses`: `identical; lost ACAD_TABLE 1`.
3. **Le funzioni.** Le righe di `question_table.cpp` puntano da subito alle
   funzioni in `dwg_questions.cpp` e `file_questions.cpp`, che per ora rispondono
   "non ancora". Oggi "non ancora" si dice solo con la funzione `nullptr`: si
   aggiunge a `QuestionResult` un terzo caso, `NotYet`, che `questions.cpp` tratta
   come una domanda annunciata. Così PT5 (`rebuild`), PT7 (`losses`) e PT17 (`roundtrip`) realizzano le risposte **senza
   toccare `question_table.cpp`**, che la 0.8.6 cambia nello stesso periodo.
4. `roundtrip` di un `DWG`, oggi `error: writing DWG files is not implemented
   yet`, diventa `NotYet`. Nessun caso unito ha quella risposta attesa: cercarlo
   prima di cambiarla.

## Regole della tappa che valgono qui

- Non si toccano `script/src/case_check.cpp`, `tests/verifica/CMakeLists.txt` né
  `.github/`.
- Nessun file `.cpp` nuovo in `script`.

## Test richiesti

- Un caso in attesa con `rebuild`, `losses` o `roundtrip W` dà "pending", non
  "INVALID"; fuori attesa fallisce con `question not implemented yet`.
- Un argomento sbagliato (`as=dwg2007`, un tipo vuoto) dà l'errore degli
  argomenti, anche se la risposta non c'è ancora.

## Fatto quando

- I test passano, i casi già uniti sono invariati e la CI è verde.
