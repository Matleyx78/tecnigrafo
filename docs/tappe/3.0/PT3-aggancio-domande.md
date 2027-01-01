# [3.0-PT3] `script` e `mcp`: definizioni e domande registrate da fuori

- **Tappa:** 3.0 — [piano](../3.0-modello-degli-schemi.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: nessuna risposta cambia; test di unità con una famiglia di prova
- **Dipende da:** #1405 (0.8.4-PT2, che aggiunge `NotYet` e cambia gli stessi file)
- **Modulo:** `script` (più il passaggio in `mcp`)
- **Da leggere:** [ADR 0066](../../adr/0066-modello-degli-schemi.md), punto 12; `script/src/questions.cpp` (`readDefinition`,
  `readQuestion`); `script/src/question_table.hpp` (`QuestionResult`, `NotYet`);
  [0.8.4-PT2](../0.8.4/PT2-domande-annunciate.md), punto 3; `script/include/tg/script/case_check.hpp`;
  `mcp/src/case_tools.cpp`; [verifica/domande.md](../../verifica/domande.md), «Errori»

## File

- `script/include/tg/script/question_extension.hpp` (nuovo)
- `script/include/tg/script/questions.hpp`, `script/src/questions.cpp`
- `script/src/question_table.hpp`: solo lo spostamento di `NotYet` (punto 4)
- `script/include/tg/script/case_check.hpp`, `script/src/case_check.cpp`
- `mcp/include/tg/mcp/session.hpp`, `mcp/src/case_tools.cpp`
- `tests/script/questions_test.cpp`, `tests/script/case_check_test.cpp`

## Cosa fare

1. **L'interfaccia:**

   ```cpp
   /// What an extension sees of a question file, at the line being read.
   struct ExtensionContext {
       /// The document of the definitions above the line.
       const core::Document& definitions;
       /// The drawing of a definition "D = DXF ...", CADX or DWG; nullptr if
       /// no definition above has that name.
       std::function<const core::Document*(std::string_view name)> drawing;
       /// The entity of `definitions` a definition above the line made ("V1 =
       /// INSERT ..."), and the way back; std::nullopt and "" without one.
       std::function<std::optional<core::EntityId>(std::string_view name)> entity;
       std::function<std::string(core::EntityId id)> entityName;
   };

   /// Wrong text or arguments: the file is malformed.
   struct ExtensionError {
       std::string message;
   };

   /// How the answers of a question compare: as one line, or as items
   /// separated by ';' in any order.
   enum class AnswerOrder : std::uint8_t { Fixed, Any };

   struct ExtensionQuestion {
       AnswerOrder order{AnswerOrder::Fixed};
       bool implemented{true};
   };

   /// A family of definitions and questions that script does not know
   /// (docs/adr/0066, point 12). Stateless: the objects belong to the file.
   class QuestionExtension {
   public:
       virtual ~QuestionExtension() = default;
       /// The object of "N = <text>"; std::nullopt when the text is not one
       /// of this family.
       [[nodiscard]] virtual std::optional<std::variant<std::any, ExtensionError>> define(
           std::string_view text, const ExtensionContext& context) const = 0;
       /// The question `name`, or std::nullopt.
       [[nodiscard]] virtual std::optional<ExtensionQuestion> question(
           std::string_view name) const = 0;
       /// The answer. `object` gives the object of a definition of this
       /// family by name, or nullptr. NotYet: the catalogue describes it, the
       /// program does not have it yet (point 4).
       [[nodiscard]] virtual std::variant<std::string, ExtensionError, NotYet> answer(
           std::string_view name, std::span<const std::string_view> arguments,
           const std::function<const std::any*(std::string_view)>& object,
           const ExtensionContext& context) const = 0;
   };

   using QuestionExtensions = std::vector<std::shared_ptr<const QuestionExtension>>;
   ```

2. `answerQuestions`, `answerQuestionsUntilFrontier`, `CheckOptions` e
   `mcp::SessionOptions` ricevono un `QuestionExtensions`, vuoto per difetto. `checkCase`,
   `check_case` e `ask` lo passano fino in fondo.
3. **L'ordine di ricerca:** prima ciò che `script` conosce, poi le estensioni nell'ordine
   dato. Un'estensione non può cambiare una domanda di `script`. Il nome di una
   definizione è unico fra tutte le famiglie.
4. **Una domanda annunciata** (`implemented` falso) si comporta come quelle di
   `kQuestions` con la funzione nulla: `error: question not implemented yet`, caso non
   superato, mai non valido, e **saltata** in un caso in attesa. Vale lo stesso per una
   risposta `NotYet`: una domanda può esserci per certi argomenti e non ancora per altri.

   **`NotYet` è quello di 0.8.4-PT2, non un secondo tipo.** Lì sta in
   `script/src/question_table.hpp`, che un'estensione non può includere: la sua
   definizione si sposta in `question_extension.hpp`, e `question_table.hpp` la include.
   `questions.cpp` tratta la risposta di un'estensione nello stesso punto in cui tratta
   quella di una domanda di `script`: nessun secondo ramo per il «non ancora».
5. **Senza estensioni non cambia niente:** stesse risposte, stessi errori, stessi codici
   di uscita.

## Regole della tappa che valgono qui

- **Non si toccano** `script/src/question_table.cpp` (0.8.6-PT13, #1387, e 0.8.4),
  `script/src/file_questions.cpp`, `script/src/dwg_questions.cpp`, `mcp/src/session.cpp` e
  `mcp/src/session_tools.cpp` (0.8.4): i disegni letti stanno già in `questions.cpp`, e
  `ask` e `check_case` in `case_tools.cpp`. Se ne serve uno, fermati e scrivilo.
- `script/src/questions.cpp`, `script/src/question_table.hpp` e
  `tests/script/case_check_test.cpp` li cambia anche 0.8.4-PT2, che **passa prima**: si
  parte dal suo codice in `main`.
- `script/src/questions.cpp` lo cambia anche PT14 della 0.8.6 (#1389), per lo snap
  *Nodo*: l'ordine si guarda all'apertura (piano, sezione 6, «File in comune con le altre
  linee»).

## Test richiesti

- Una famiglia di prova con una definizione, una domanda in ordine, una in qualunque
  ordine e una annunciata: risposta giusta, sbagliata, argomenti sbagliati, nome già
  usato, controllo anticipato di un caso in attesa.
- La domanda di prova riceve il nome di una definizione (`V1 = INSERT …`) e risponde con lo
  stesso nome; un nome che non c'è; il nome di un'entità dentro un `!block`, che non vale.
- Una risposta `NotYet` di un'estensione in un caso in attesa: saltata, e le domande dopo si
  confrontano.
- Gli stessi casi con `check_case` di `mcp`: stesso esito.
- I test di 0.8.4-PT2 sul «non ancora» passano senza modifiche.
- Senza la famiglia, la sua definizione è l'errore di oggi.

## Fatto quando

- La CI è verde e nessun caso di verifica cambia.
