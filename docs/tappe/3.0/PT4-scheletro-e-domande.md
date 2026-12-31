# [3.0-PT4] `schematic`: i tipi del modello, i passi vuoti e le domande annunciate

- **Tappa:** 3.0 — [piano](../3.0-modello-degli-schemi.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** non servono: annuncia le domande, che i RT usano
- **Dipende da:** PT1, PT2, PT3
- **Modulo:** `schematic`
- **Da leggere:** l'[ADR 0066](../../adr/0066-modello-degli-schemi.md) per intero; [PT3](PT3-aggancio-domande.md);
  `core/include/tg/core/insert.hpp` (`attributesOf`); il verbale di PT1

## File

- in `schematic/include/tg/schematic/` e `schematic/src/`: `warning`, `domain`, `symbol`,
  `sheet`, `designation`, `net`, `component`, `potential`, `cross_reference`, `lists`,
  `model`
- `schematic/questions/` (target `tg_schematic_questions`): `extension.hpp`,
  `extension.cpp` e un file per passo, `designation_questions.cpp`,
  `symbol_questions.cpp`, `sheet_questions.cpp`, `net_questions.cpp`,
  `component_questions.cpp`, `potential_questions.cpp`, `cross_reference_questions.cpp`,
  `list_questions.cpp`
- in `tests/schematic/` un file di test per passo, vuoto
- `schematic/CMakeLists.txt`, `tests/schematic/CMakeLists.txt`
- `script/CMakeLists.txt`, `script/tool/main.cpp`, `mcp/CMakeLists.txt`,
  `mcp/tool/main.cpp`: le domande si registrano se il modulo è compilato
- `tests/verifica/CMakeLists.txt`, `tests/mcp/equivalence_test.cpp`: l'area `schemi` si
  esegue solo con il modulo
- `docs/verifica/domande-schemi.md`: il catalogo, al posto del segnaposto

## Cosa fare

Prepara i file di tutti i passi, così i pacchetti dopo lavorano insieme e ognuno tocca
solo i suoi. Ogni funzione restituisce un risultato vuoto finché il suo pacchetto non la
realizza; `buildModel` le chiama già tutte, in quest'ordine, e dopo non si tocca più.

### 1. I tipi

```cpp
/// A drawing of the set. The document is only read, and outlives the model.
struct Drawing {
    std::string name;
    const core::Document* document;
};

/// An entity of a drawing of the set: `drawing` is its index.
struct Place {
    std::size_t drawing{0};
    core::EntityId entity;
};

struct Warning {
    WarningKind kind;
    std::string subject;        ///< the designation, name or number it is about
    std::vector<Place> places;  ///< in the order of the drawings, then of the handles
};

enum class Quantity : std::uint8_t { Potential, Pressure };
enum class PortFunction : std::uint8_t {
    Generic, Supply, Working, Exhaust, Pilot, Return, Drain
};

/// A domain is data (docs/adr/0066, point 3).
struct Domain {
    std::string id;                     ///< "electrical", "pneumatic", "hydraulic"
    std::string medium;                 ///< its value of TG_MEDIUM, or empty
    char fluidLetter{0};                ///< of ISO 1219-2:2012, or 0
    Quantity quantity{Quantity::Potential};
    std::vector<std::pair<std::string, PortFunction>> portFunctions;
    std::vector<std::string> wireLayers;
    std::vector<std::string> categories;         ///< of TG_CATEGORY, without TG_MEDIUM
    std::vector<std::string> passThroughClasses; ///< the terminal
    std::vector<std::string> repeatableClasses;  ///< the tank
    std::vector<std::string> pilotLinetypes;     ///< of a pilot or drain line
};

enum class SymbolRole : std::uint8_t {
    Simple, Master, Slave, Terminal, Sheet, FolioIn, FolioOut,
    PotentialLabel, WireLabel, LocationLabel
};

struct Port {
    int number{0};        ///< n of TG_PIN<n>
    std::string name;     ///< TG_TERM<n>, or TG_TERMINAL; may be empty
    core::Vec2 position;  ///< in the drawing
    core::Vec2 direction; ///< unit vector in the drawing, where the wire comes from
    /// None for a label, which takes the one of the wire it touches.
    std::optional<std::size_t> domain;
    PortFunction function{PortFunction::Generic};
};

struct Symbol {
    Place place;
    std::string symbolClass;  ///< TG_CLASS
    SymbolRole role{SymbolRole::Simple};
    std::optional<std::size_t> domain;  ///< none: left out of the model
    core::Vec2 base;                    ///< its insertion point
    std::vector<Port> ports;            ///< by number
    /// Every TG_ attribute, tag and value, in the order of attributesOf().
    std::vector<std::pair<std::string, std::string>> attributes;
};

struct Designation {
    std::string plant;     ///< without '='
    std::string location;  ///< without '+'
    std::string product;   ///< without '-'
    /// The domain, for a code of ISO 1219-2; empty for the others.
    std::string fluid;
};

struct Sheet {
    std::size_t drawing{0};
    std::size_t symbol{0};
    std::string number, plant, location;
    int columns{10}, firstColumn{0};
    core::Vec2 lowerLeft, upperRight;  ///< TG_AREA1 and TG_AREA2 in the drawing
    core::Vec2 columnDirection;        ///< unit vector: where the columns grow
};

/// A closed polyline on the layer of the locations, with its label.
struct Frame {
    std::size_t drawing{0};
    core::Polyline outline;
    std::string plant, location;  ///< without their signs; plant may be empty
};

struct SheetSet {
    std::vector<Sheet> sheets;
    std::vector<Frame> frames;
};

struct PortRef {
    std::size_t symbol{0};
    std::size_t port{0};  ///< index in Symbol::ports
};

enum class WireFunction : std::uint8_t { Main, Pilot };

struct Wire {
    Place place;
    WireFunction function{WireFunction::Main};  ///< never changes what is connected
};

struct Net {
    std::size_t domain{0};
    std::vector<PortRef> ports;  ///< symbol and port, in order
    std::vector<Wire> wires;
};

struct Part {
    Designation designation;
    std::vector<std::size_t> symbols;  ///< that draw it; may be empty
};

struct Component {
    Designation designation;
    std::string componentClass;
    std::vector<std::size_t> symbols;  ///< the master first
    std::vector<Part> parts;
};

struct Model {
    std::vector<Drawing> drawings;
    std::vector<Domain> domains;  ///< the indices of the other types point here
    std::vector<Symbol> symbols;
    SheetSet sheets;
    std::vector<Net> nets;        ///< after joinRepeated()
    std::vector<Component> components;
    PotentialSet potentials;
    std::vector<Warning> warnings;
};
```

`PotentialSet` ha la forma di [PT10](PT10-potenziali.md): questo pacchetto la scrive già.

### 2. I passi

```cpp
[[nodiscard]] std::vector<Domain> builtinDomains();                             // PT6
[[nodiscard]] std::vector<Symbol> readSymbols(std::span<const Drawing>,
    std::span<const Domain>, std::vector<Warning>&);                            // PT6
[[nodiscard]] SheetSet readSheets(std::span<const Drawing>,
    std::span<const Symbol>, std::vector<Warning>&);                            // PT7
[[nodiscard]] std::vector<Net> readNets(std::span<const Drawing>,
    std::span<const Domain>, std::span<const Symbol>, std::vector<Warning>&);   // PT8
[[nodiscard]] std::vector<Component> readComponents(std::span<const Domain>,
    std::span<const Symbol>, const SheetSet&, std::vector<Warning>&);           // PT9
[[nodiscard]] std::vector<Net> joinRepeated(std::vector<Net>,
    std::span<const Domain>, std::span<const Symbol>,
    std::span<const Component>);                                                // PT9
[[nodiscard]] PotentialSet readPotentials(std::span<const Drawing>,
    std::span<const Domain>, std::span<const Symbol>, std::span<const Net>,
    std::vector<Warning>&);                                                     // PT10
/// Compares every TG_XREF with the reference it should be; the model is
/// complete but for these warnings.
void checkCrossReferences(const Model&, std::vector<Warning>&);                 // PT11
[[nodiscard]] Model buildModel(std::span<const Drawing>, std::span<const Domain>);
```

`checkCrossReferences` è l'ultimo passo di `buildModel`. I rimandi calcolati (PT11) e le
liste (PT12) sono funzioni su `const Model&`. Gli avvisi del modello stanno nell'ordine dei
passi, e dentro un passo in quello dei loro primi oggetti: disegno, poi handle.

### 3. La definizione

`S = SCHEMATIC <disegno> [<disegno> …] [layer=<dominio>:"<nome>"] …` costruisce il
modello dai disegni definiti sopra con `DXF`, `CADX` o `DWG`, nell'ordine scritto.
Il nome `definitions` indica il documento delle definizioni: così un caso si scrive a
mano, con `!block`, `INSERT` e `LINE`. `layer=` aggiunge un layer di collegamento a un
dominio.

### 4. Le domande

Tutte cominciano con `sch-`. Un simbolo o un filo si scrive `D:2F`; nel documento delle
definizioni con il nome della sua definizione, `V1`, nelle domande e nelle risposte
(`ExtensionContext::entity` e `entityName`, PT3). *Ordine*: se la risposta si confronta nell'ordine.

| Domanda | Voce della risposta | Ordine | Chi |
|---|---|---|---|
| `sch-designation "<testo>" [domain=<id>]` | `plant="4" location="" product="2A1" form=iso1995`, e `fluid=pneumatic` per un codice ISO | sì | PT5 |
| `sch-same "<a>" "<b>" [domain=<id>[,<id>]]` | `yes` / `no` | sì | PT5 |
| `sch-symbols S` | `<simbolo> class=coil domain=electrical role=master` | no | PT6 |
| `sch-ports S <simbolo>` | `A1 number=1 domain=electrical function=generic at=0,0 direction=0,1` | no | PT6 |
| `sch-sheets S` | `"1" plant="A1" location="Q1" columns=10 first=0 area=20,10 410,287` | no | PT7 |
| `sch-place S <disegno> x,y` | `sheet="1" column=3 plant="A1" location="P1"`, o `none` | sì | PT7 |
| `sch-nets S` | `-K1:13 -S1:13`: le porte di un collegamento, in ordine | no | PT8 |
| `sch-pilots S` | `<filo>`, uno per ogni filo di pilotaggio o drenaggio; `none` | no | PT8 |
| `sch-components S` | `=A1+Q1-K1 class=coil symbols=4 parts=0` | no | PT9 |
| `sch-component S "<sigla>"` | `class=… symbols=<simbolo>,… ports=1,2,A1 parts==A1+M1-Y1(<simbolo>)` | sì | PT9 |
| `sch-potentials S` | `"L1" nets=3 wires=101,102` | no | PT10 |
| `sch-xrefs S "<sigla>"` | `<simbolo> /1.3` | no | PT11 |
| `sch-bom S` | una riga della distinta | sì | PT12 |
| `sch-wires S` | una riga della lista dei fili | sì | PT12 |
| `sch-terminals S "<sigla>"` | una riga del piano dei morsetti | sì | PT12 |
| `sch-warnings S kinds=<tipo>[,<tipo>…]` | `<tipo> "<soggetto>"`, o `none` | no | ogni passo, per i suoi tipi |

- **`kinds=` è obbligatorio.** Ogni pacchetto aggiunge avvisi suoi: un caso che li
  chiedesse tutti cambierebbe risposta a ogni merge.
- In `sch-nets` una porta è il `TG_REF` com'è scritto, `:` e il nome; senza sigla il
  simbolo, senza nome `pin<n>`. Così la risposta non cambia quando arrivano le sigle
  complete.
- **`sch-warnings` risponde solo quando sono realizzati tutti i tipi chiesti;** prima è
  `notImplemented`. Ogni file di domande di un passo dice se i tipi di quel passo ci sono:
  questo pacchetto scrive che non ci sono, e ogni passo cambia il suo. Senza, i casi in
  attesa che si aspettano un avviso leggerebbero `none` e fallirebbero subito, perché una
  domanda che risponde si confronta anche in attesa
  ([casi.md](../../verifica/casi.md#il-confine-di-un-caso-in-attesa)).

### 5. I tipi di avviso

| Tipo | Quando | Chi |
|---|---|---|
| `unknown-domain` | un simbolo di cui non si ricava il dominio | PT6 |
| `bad-symbol` | una porta con una direzione sconosciuta, un `TG_ROLE` sconosciuto | PT6 |
| `duplicate-sheet`, `outside-sheets`, `bad-sheet` | due fogli uguali; un simbolo fuori; un'area nulla, o un numero di colonne non valido | PT7 |
| `domain-mismatch` | porte o fili di domini diversi che si toccano | PT8 |
| `near-miss` | quasi collegati | PT8 |
| `bridged` | due porte di un simbolo sullo stesso filo | PT8 |
| `loose-wire` | un filo che non raggiunge nessuna porta | PT8 |
| `fluid-mismatch` | il codice contraddice il simbolo | PT9 |
| `duplicate-designation`, `same-label` | due componenti con la stessa sigla; la stessa sigla in aria e in olio | PT9 |
| `orphan-slave` | un contatto senza la sua bobina; il soggetto è la sigla completa cercata | PT9 |
| `ambiguous-slave` | un contatto con più bobine della sua sigla; `places`: il contatto, poi le bobine | PT9 |
| `shared-part` | una parte nominata da due componenti | PT9 |
| `unmatched-part` | una parte senza simbolo, con un solo candidato che differisce per `=` o `+` | PT9 |
| `loose-label`, `ambiguous-label`, `unnumbered-wire`, `two-numbers`, `repeated-number`, `joined-potentials`, `unpaired-folio` | punto 10 dell'ADR | PT10 |
| `wrong-xref` | un `TG_XREF` diverso da quello calcolato | PT11 |

### 6. I casi

- I casi stanno nell'area **`tests/verifica/casi/schemi/`**. Senza il modulo quell'area
  non si registra, né in `ctest` né nel confronto con `mcp`.
- Il livello 2 non li riguarda: sono solo domande.

## Regole della tappa che valgono qui

- Il catalogo è un contratto (ADR 0011, punto 3): da questo pacchetto in poi una domanda
  si aggiunge, non si cambia. Per questo aspetta la revisione di PT1.
- `docs/verifica/domande.md` non si tocca: il rimando c'è già, e lo cambiano la 0.8.6 e la
  0.8.4. Lo stesso vale per i file elencati in [PT3](PT3-aggancio-domande.md).
- Il modulo resta con la sola dipendenza da `core`: `script` lo collega solo
  `tg_schematic_questions`.

## Test richiesti

- `buildModel` su un disegno vuoto e su `elettrico-avviamento-diretto`: modello vuoto,
  documento invariato (uguale alla copia di prima).
- Ogni domanda del catalogo risponde `error: question not implemented yet`,
  `sch-warnings` con ogni tipo compreso; con argomenti sbagliati, o un tipo di avviso che
  non esiste, il caso non è valido.
- `sch-ports S V1`, con `V1` definito nel caso, arriva al simbolo giusto: la prova a secco
  di [PT6](PT6-domini-e-simboli.md) resta in attesa e non è un caso non valido.
- `S = SCHEMATIC` con un nome sconosciuto, con due disegni, con `definitions`.
- Un caso dell'area `schemi` in attesa resta in attesa, e passa per `check_case` allo
  stesso modo.

## Fatto quando

- La CI è verde, anche nel passo senza il modulo, e nessun caso di verifica cambia.
