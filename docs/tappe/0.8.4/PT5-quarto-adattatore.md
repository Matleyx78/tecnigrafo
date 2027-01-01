# [0.8.4-PT5] `io`: dai gruppi DXF ai campi del DWG

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** impegnativa
- **Agente:** claude
- **Modello e impegno:** forte; impegno alto
- **Riferimenti:** non servono: la risposta giusta della domanda `rebuild` è sempre `same`, per definizione; i casi per famiglia sono di RT8 e RT9, e qui la provano i test su `LINE`, `CIRCLE` e `ARC`
- **Dipende da:** PT1, PT2
- **Modulo:** `io` (più la risposta di `rebuild` in `script/src/dwg_questions.cpp`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 3, 8 e 16; [REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 5; `io/src/dwg/dwg_describe.hpp`, `dwg_io.hpp`, `dwg_types.hpp`, `dwg_common.hpp`, `dwg_entities_simple.hpp`; `rebuildDwg` in `dwg.hpp` (PT1)

## File

- `io/src/dwg/dwg_groups_in.hpp`, `io/src/dwg/dwg_groups_in.cpp`
- `io/src/dwg/dwg_rebuild.cpp`
- `io/src/dwg/dwg_types.hpp`, `io/src/dwg/dwg_types.cpp` (`ObjectType`, `typeToWrite`,
  `DecodedObject`, `DescribedObject`)
- `io/src/dwg/dwg_common.hpp`, `io/src/dwg/dwg_common.cpp`
- `io/src/dwg/dwg_entities_simple.hpp` (solo `LineEntity`, `CircleEntity`,
  `ArcEntity`)
- `io/src/dwg/dwg_leaders.hpp`, `io/src/dwg/dwg_styles.hpp` (solo la riga di
  provenienza che manca, ADR 0062, punto 17)
- `script/src/dwg_questions.cpp` (la risposta di `rebuild`)
- `tests/io/dwg_groups_in_test.cpp`

## Cosa fare

1. **`GroupsIn`**, il quarto adattatore della descrizione: riempie i campi di un
   oggetto con i gruppi DXF. La descrizione resta una sola: `describe(io, object)`
   non cambia, e nessun tipo riceve una seconda descrizione.
2. **Come abbina i gruppi ai campi.** La descrizione visita i campi nell'ordine dei
   **bit**, e i gruppi del DXF sono in un altro ordine (`beginOrder`, `rank`). Lo
   stesso codice, per esempio 40 o 10, torna più volte. Quindi:
   1. un primo passaggio registra ogni gruppo che `GroupsOut` darebbe, con il campo
      da cui viene, e li ordina come `GroupsOut`; registra anche i gruppi che
      `onlyIf` toglie, segnandoli **omessi**;
   2. dentro ogni sottoclasse (100) i gruppi nuovi si abbinano a quelli registrati
      per codice, nell'ordine;
   3. che cosa succede al campo:

      | Il gruppo registrato | Nei gruppi nuovi | Il campo |
      |---|---|---|
      | dato, o omesso | c'è, con lo stesso valore | non si tocca: tiene i suoi bit |
      | dato, o omesso | c'è, con un valore diverso | si converte |
      | **dato** | **manca** | torna al valore predefinito del tipo (`T{}`) |
      | omesso | manca | non si tocca |
      | nessuno | — | è solo-DWG: non si tocca mai |

   Il terzo caso è una `LINE` con spessore 2 riportata a 0: il gruppo 39 sparisce, e il
   campo deve tornare 0. Un campo solo-DWG non ha un gruppo registrato, quindi non si
   confonde con questo caso. Dove il valore predefinito del DXF non è quello di `T{}`, lo
   mette `fromGroups`. La struttura interna la sceglie il pacchetto, se queste regole
   valgono.
3. **Che cosa arriva dal resto del disegno:**

   ```cpp
   /// What an object needs from the rest of the drawing to be filled.
   struct GroupsInContext {
       /// The handle of the record `name` of a table ("LAYER", "LTYPE", "STYLE",
       /// "DIMSTYLE", "BLOCK_RECORD", "APPID", "UCS", "VPORT"), or std::nullopt.
       std::function<std::optional<std::uint64_t>(std::string_view table, std::string_view name)>
           handleOf;
       /// The groups of another object, from its group 0 on, or nullptr: the
       /// POLYLINE of a VERTEX, the CELLSTYLEMAP of a TABLESTYLE, the MTEXT of a
       /// LEADER.
       std::function<const core::RawGroups*(std::uint64_t handle)> groupsOf;
   };
   ```

   La tabella viene dal codice (8 `LAYER`, 6 `LTYPE`, 1001 `APPID`); dove il codice dice
   cose diverse secondo il tipo la passa `fromGroups`. Un nome che non c'è è un errore, mai
   un handle 0.
4. **`fromGroups`.** Ciò che l'abbinamento non può sapere lo dice, accanto a
   `describe`, una funzione per tipo, chiamata **prima**:

   ```cpp
   /// The groups of the object being filled (after group 0).
   class GroupsReader {
   public:
       /// The version that will be written.
       [[nodiscard]] Version version() const;
       /// The groups with `code` inside `subclass` ("" for all), in order.
       [[nodiscard]] std::vector<const core::RawGroup*> all(Dxf code,
                                                            std::string_view subclass = {}) const;
       [[nodiscard]] const core::RawGroup* first(Dxf code, std::string_view subclass = {}) const;
       [[nodiscard]] const GroupsInContext& context() const;
       /// Keeps the first failure: the object is not written.
       void fail(std::string reason);
   };

   /// Sets what the match of GroupsIn cannot: the sizes of the lists, the flags
   /// and the fields whose DXF group is computed (dxfOnly).
   void fromGroups(LineEntity& object, GroupsReader& groups);
   ```

   Un tipo è **pronto** quando ha `fromGroups`, anche vuota: il registro la trova da solo
   (`requires`), quindi le famiglie non toccano `dwg_types.cpp`. Un tipo senza
   `fromGroups` va in `RebuildReport::missing`.
5. **Il registro sa scegliere e costruire.** `ObjectType` riceve `create` (un oggetto
   con i valori predefiniti, senza bit originali) e `ready`:

   ```cpp
   /// The row for an object to write, from its DXF name and its groups; nullptr if
   /// the type is unknown or not ready. More than one row can have the name: the 70
   /// of a POLYLINE, VERTEX or DIMENSION, and the 2 of a TABLE, choose.
   [[nodiscard]] const ObjectType* typeToWrite(std::span<const ObjectType> types,
                                               std::string_view dxfName,
                                               const core::RawGroups& groups);
   ```

   Dove il nome non basta, il tipo ha accanto a `describe` una funzione
   `bool isTypeOf(const T*, const core::RawGroups&)`, trovata anche lei con `requires`:
   la scrivono PT8 (`TABLE`), PT11 (`POLYLINE`, `VERTEX`) e PT13 (`DIMENSION`).
6. **L'oggetto si aggiorna e si codifica:**

   ```cpp
   /// Fills the object with `groups`, to be written in `target`. A decoded object
   /// keeps what has no group; one made by create() has the defaults. Returns the
   /// failure, or std::nullopt; after a failure the object must be thrown away.
   [[nodiscard]] virtual std::optional<Error> update(const core::RawGroups& groups,
                                                     Version target,
                                                     const GroupsInContext& context) = 0;

   struct EncodedObject {
       BitWriter data;
       BitWriter strings;
       BitWriter handles;
   };
   /// The three streams in `target`. Precondition: update() with the same target
   /// succeeded, or the object was read from a drawing of that version.
   [[nodiscard]] virtual EncodedObject encode(Version target, std::uint64_t handle) const = 0;
   ```

   - **La versione letta** è quella con cui l'oggetto è stato decodificato; `target` può
     essere un'altra (PT24): i campi che la versione letta non aveva hanno il valore
     predefinito di `T{}`.
   - **Il tipo effettivo** lo decide il chiamante con `typeToWrite`: se è un'altra riga
     rispetto a quella dei bit originali, crea l'oggetto nuovo con quella riga e gli copia
     i dati comuni; l'handle resta. Il numero di tipo da scrivere è `fixed`, o quello
     della classe, che il chiamante cerca.
   - **L'errore** è `Unsupported`, con il messaggio `<TIPO> <handle>: <motivo>`, per
     esempio `INSERT 2A4: there is no block named "X"`.
7. **I dati comuni** (`dwg_common.hpp`): handle, proprietario, reattori, dizionario
   d'estensione, dati estesi, layer, colore con indice, colore vero e nome,
   trasparenza, tipo e scala di linea, spessore, visibilità, materiale, stile di
   stampa. Sono di ogni tipo: qui si completano.
8. **`rebuildDwg`:** per ogni oggetto decodificato parte da una copia in cui ogni
   campo con un gruppo DXF, **anche omesso**, è riportato al valore predefinito e quelli
   solo-DWG restano; la riempie dai gruppi dell'originale e confronta i gruppi dei due.
   Poi ricodifica, rilegge i bit e confronta di nuovo. Il confronto:
   - stessi codici nello stesso ordine: un gruppo che manca o in più è una differenza;
   - interi, handle e testi uguali; un reale **copiato** è lo stesso `double`;
   - un reale **calcolato** (`dxfOnly`) entro 1e-9 assoluto, la tolleranza dei casi, anche
     vicino a zero; i gruppi calcolati di una `SPLINE` entro la fascia N1 e le date
     dell'intestazione entro la N2 ([REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md),
     sezione 5). Mai una fascia relativa.
   L'intestazione è il tipo `HEADER`, con `rebuildHeader` (PT16).
9. **I primi tipi:** `LINE`, `CIRCLE`, `ARC`.

## Regole della tappa che valgono qui

- `update`, `encode` e `typeToWrite` li useranno PT19, PT21 e PT24: le firme sono quelle
  dei punti 5 e 6, e se una non basta si dice nella issue prima di cambiarla.
- Nessuna tolleranza decide se un campo è cambiato: conta il valore `double`
  letto dal testo.

## Test richiesti

- L'abbinamento, con una descrizione finta: codici ripetuti, `rank`, `onlyIf` che
  toglie e rimette un gruppo, una lista che cresce e una che cala, due sottoclassi
  con lo stesso codice.
- Un valore uguale non cambia i bit; uno diverso cambia solo il suo campo.
- Lo spessore di una `LINE` da 2 a 0 (il 39 sparisce), da 0 a 2, e costruita da zero
  senza il 39; lo stesso con la normale. In tutti e tre un campo solo-DWG diverso dal suo
  valore predefinito resta com'era.
- **`rebuild` trova gli errori:** con tre inverse sbagliate apposta, in un tipo di prova,
  dà la differenza quando il valore cambia, quando il gruppo sparisce e quando il cambio
  si vede solo dopo la ricodifica. Una coordinata di 1 000 000 sbagliata di 0,0001 è una
  differenza.
- `typeToWrite` con due righe dello stesso nome; un tipo non pronto; un tipo sconosciuto.
- `update` che fallisce: il messaggio con tipo e handle.
- Un oggetto letto nel 2010 e codificato nel 2018, e al contrario.
- Un nome presente, uno assente, uno con maiuscole diverse.
- `LINE`, `CIRCLE` e `ARC` con ogni proprietà comune, nelle tre versioni.
- `rebuild` di un tipo non pronto: `missing <TIPO> <n>`; di un tipo che il file non ha:
  `none <TIPO>`.

## Fatto quando

- `rebuild` risponde `same` per `LINE`, `CIRCLE` e `ARC` in `dwg-entita-base` e
  `dwg-specchiati`, nelle tre versioni.
- `recode` e `twin` dei casi già uniti sono invariati.
- La scheda dice, in fondo, come una famiglia aggiunge un tipo, con un esempio:
  la leggono PT8–PT16.

## Come una famiglia aggiunge un tipo

Si scrive **una funzione**, `fromGroups`, accanto a `describe`, nello stesso file e nello
stesso namespace (`tg::io::dwg`), includendo `dwg_groups_in.hpp`. `describe` non cambia,
e non si toccano né `dwg_types.cpp` né `dwg_rebuild.cpp`: dal momento in cui la funzione
esiste il tipo è pronto, e `rebuild` lo confronta.

### L'esempio: `STYLE`

La descrizione (`dwg_tables.hpp`) ha due flag e un angolo **senza gruppo** (`kNoDxf`), e
dà al loro posto due gruppi **calcolati** (`dxfOnly`): il 70 e il 50 in gradi.

```cpp
template <class Io>
void describe(Io& io, StyleRecord& style) {
    describe(io, style.common, "AcDbTextStyleTableRecord");
    io.b(style.shapeFile, kNoDxf);
    io.b(style.vertical, kNoDxf);
    io.dxfOnly(70, style.flags70());
    io.bd(style.height, 40);
    io.bd(style.widthFactor, 41);
    io.bd(style.oblique, kNoDxf);
    io.dxfOnly(50, [&style] { return toDegrees(style.oblique); });
    // …: 71, 42, 3 and 4, copied
}
```

L'inversa dice solo ciò che viene dai gruppi calcolati. I gruppi 40, 41, 71, 42, 3 e 4 li
abbina `GroupsIn`, e così i dati comuni: la loro `fromGroups` è già chiamata prima.

```cpp
inline void fromGroups(StyleRecord& style, GroupsReader& groups) {
    const core::RawGroup* const group = groups.first(70, "AcDbTextStyleTableRecord");
    const auto flags =
        group == nullptr ? 0 : static_cast<int>(groups.integer(*group, 0, 255));
    style.common.setFlags70(flags);
    style.shapeFile = (flags & StyleRecord::kShapeFileFlag) != 0;
    style.vertical = (flags & StyleRecord::kVerticalFlag) != 0;
    groups.setAngle(style.oblique, groups.first(50, "AcDbTextStyleTableRecord"));
}
```

Un tipo che ha solo campi copiati ha la funzione vuota, che basta a dirlo pronto
(`CircleEntity`).

### Che cosa deve dire `fromGroups`

È chiamata **prima** dell'abbinamento, su un oggetto che ha ancora i valori vecchi (o
quelli di `T{}`). Deve lasciarlo in uno stato in cui `describe` visita i campi dei gruppi
**nuovi**:

- **Le liste e i conteggi.** `resize` di ogni lista secondo i gruppi
  (`groups.all(codice, sottoclasse).size()`), e il conteggio quando è `kNoDxf`. Un
  conteggio con un gruppo suo lo riempie l'abbinamento, e se non è quello della lista è un
  errore: `a list of 3 items has the count 4`.
- **Ciò che guida la descrizione.** Ogni flag o tipo da cui dipende un `if` di `describe`
  o un `io.onlyIf` e che non è, lui stesso, un campo con un gruppo prima di quel punto.
- **I campi dei gruppi calcolati** (`dxfOnly`, `kNoDxf` accanto). Un calcolato che
  `fromGroups` non ha letto deve essere uguale a quello che l'oggetto dà da sé (lo stesso
  testo, intero o handle, e per un reale lo stesso `double`: la tolleranza è solo di
  `rebuild`), altrimenti è un errore: `the value "3" of group 70 cannot be kept`. Leggerlo con `first`, `all` o
  `groups` vuol dire occuparsene.
- **I valori predefiniti del DXF diversi da quelli di `T{}`**, quando il gruppo manca:
  si mette il valore nel campo e si chiama `groups.keep(campo)`, che impedisce
  all'abbinamento di riportarlo a `T{}`. Il campo è dell'oggetto, o di una lista che poi
  non cambia più dimensione.

Gli strumenti di `GroupsReader`, oltre a quelli del punto 4:

| Funzione | Serve a |
|---|---|
| `real`, `integer(g, min, max)`, `handle`, `text` | il valore di un gruppo; se non è valido l'oggetto fallisce da solo |
| `setAngle(radianti, gruppo)` | un angolo scritto in gradi: se i gradi sono già quelli, i bit del campo non cambiano |
| `handleOf(tabella, nome)` | il record con quel nome; un nome che non c'è è un errore |
| `setTable(codice, tabella)` | la tabella dei nomi di quel codice, se non è la solita (8 `LAYER`, 6 `LTYPE`, 7 `STYLE`, 3 `DIMSTYLE`, 2 `BLOCK_RECORD`) |
| `groups()` | tutti i gruppi in ordine, per un tipo che li legge da solo |
| `firstBeforeSubclasses(codice)` | un gruppo prima del primo 100 |
| `fail(motivo)` | rinunciare: il messaggio diventa `<TIPO> <handle>: <motivo>` |

### Da sapere

- **Un valore che non cambia non si riscrive.** Un campo che si calcola da un gruppo si
  cambia solo se il gruppo dice un'altra cosa, come fa `setAngle`: altrimenti un giro di
  andata e ritorno perde l'ultimo bit.
- **Un gruppo senza posto è un errore**, `there is no place for group 91 "3"`: di solito
  vuol dire che `fromGroups` non ha dimensionato una lista o acceso un flag.
- **Il tipo è quello esatto.** `ArcEntity` deriva da `CircleEntity` ma non ne eredita la
  `fromGroups`: la scrive, e se serve chiama quella della base.
- **Un gruppo dentro una graffa 102** si trova solo col nome della graffa:
  `groups.all(330, "{ACAD_REACTORS")`.
- **I dati binari** (310) di un campo solo prendono tutti i gruppi di seguito con quel
  codice. Dove più campi binari hanno lo stesso codice uno dopo l'altro, come in `XRECORD`,
  `fromGroups` dà a ciascuno la sua dimensione, e ognuno prende i gruppi che gli servono
  (127 byte l'uno).
- **Più righe con lo stesso nome** (`POLYLINE`, `VERTEX`, `DIMENSION`, `TABLE`): accanto a
  `describe` anche `bool isTypeOf(const T*, const core::RawGroups&)`. Il puntatore serve
  solo a scegliere la funzione, e può essere nullo.
- **Gli altri oggetti** si leggono con `groups.context().groupsOf(handle)`, che può dare
  `nullptr`.

### Come si prova

`rebuild` con `types=<TIPO>` sui disegni di prova deve dare `same`. Non basta: riporta al
valore predefinito solo i campi **con** un gruppo, e quelli `kNoDxf` restano gli
originali. Se `fromGroups` dimentica un campo `kNoDxf` da cui nasce un gruppo calcolato,
`rebuild` non se ne accorge. Quindi ogni tipo ha anche, sul modello di
`tests/io/dwg_groups_in_test.cpp`:

- un oggetto costruito da zero (`T{}` riempito coi gruppi di un altro), che deve dare gli
  stessi gruppi: i reali calcolati entro 1e-9, perché un angolo che passa dai gradi ai
  radianti e torna indietro può perdere l'ultima cifra;
- un valore cambiato per ogni gruppo calcolato, e uno tolto per ogni gruppo che può
  mancare;
- una lista che cresce e una che cala.
