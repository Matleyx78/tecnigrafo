# [0.8.3-PT3] `core` e `io`: i bit del DWG nel documento e l'interfaccia di `readDwg`

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** non servono: sola interfaccia, `readDwg` e `recodeDwg`
  rispondono `NotImplemented` fino a PT10; test di unità
- **Dipende da:** PT1 (revisione delle interfacce)
- **Modulo:** `core` (un'intestazione nuova e `raw_drawing.hpp`) e `io`
  (l'intestazione pubblica, `io.hpp` e una riga di `dxf_write.cpp`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti
  4, 10, 12 e 15; [ADR 0018](../../adr/0018-conservazione-dati-non-gestiti.md),
  punti 1–3; `core/include/tg/core/raw_drawing.hpp`,
  `core/include/tg/core/document.hpp` (`insertRaw`, `rawEntities`, `raw`),
  `io/include/tg/io/io.hpp`, `io/src/dxf_write.cpp` (`appendEntities`); le
  schede [PT4](PT4-domande-dwg.md) e [PT10](PT10-read-dwg.md), che usano
  quello che si scrive qui

## File

- `core/include/tg/core/dwg_source.hpp` (nuovo), `core/src/dwg_source.cpp`
  (nuovo), `core/CMakeLists.txt` (file comune)
- `core/include/tg/core/raw_drawing.hpp`
- `io/include/tg/io/dwg.hpp` (nuovo), `io/src/dwg/dwg_api.cpp` (nuovo),
  `io/CMakeLists.txt` (file comune)
- `io/include/tg/io/io.hpp` (`ReadReport::raw`)
- `io/src/dxf_write.cpp` (le entità grezze senza gruppi non si scrivono)
- `tests/core/dwg_source_test.cpp`, `tests/io/dwg_api_test.cpp` (nuovi),
  `tests/CMakeLists.txt` (file comune)

## Cosa fare

1. **`core::DwgSource`** in `tg/core/dwg_source.hpp`: ciò che un DWG ha
   portato e il modello non rappresenta, conservato senza interpretarlo
   (ADR 0062, punto 4), come i gruppi grezzi:

   ```cpp
   /// One object of the handle map of a DWG, as read (docs/adr/0062, point 4).
   struct DwgObject {
       EntityId handle;                 ///< from the handle map
       std::uint16_t type{0};           ///< the object type of the DWG: fixed, or 500 + class index
       std::string dxfName;             ///< "LINE", "ACSH_BOX_CLASS"; the class name for a class type
       std::vector<std::uint8_t> bytes; ///< the object as stored: from its size to its CRC, whole bytes
       std::uint64_t dataBits{0};       ///< the size in bits of its data and strings (R2010+: from the object)
       bool decoded{false};             ///< true when readDwg turned it into DXF groups
       friend bool operator==(const DwgObject&, const DwgObject&) = default;
   };

   /// A section of the file kept as bytes, decompressed, in file order.
   struct DwgSection {
       std::string name;                ///< "AcDb:Preview", "AcDb:AcDsPrototype_1b", …
       std::vector<std::uint8_t> bytes;
       friend bool operator==(const DwgSection&, const DwgSection&) = default;
   };

   /// What a DWG brought, tied to the version read (docs/adr/0062, points 4 and 10).
   struct DwgSource {
       std::string version;              ///< "AC1024", "AC1027" or "AC1032"
       std::uint8_t maintenanceVersion{0};
       std::vector<std::uint8_t> header; ///< the AcDb:Header section, decompressed
       std::vector<std::uint8_t> classes;///< the AcDb:Classes section, decompressed
       std::vector<DwgObject> objects;   ///< every object of the handle map, in handle order
       std::vector<DwgSection> sections; ///< the sections not decoded, in file order
       /// The object with this handle, or nullptr; binary search on objects.
       [[nodiscard]] const DwgObject* find(EntityId handle) const;
       friend bool operator==(const DwgSource&, const DwgSource&) = default;
   };
   ```

   `RawDrawing` riceve `std::optional<DwgSource> dwg;` (vuoto per un disegno
   letto da un DXF o nuovo). `core` non legge i bit: li conserva e li dà
   indietro uguali. Non entrano nell'annullamento: nessun comando li cambia.
2. **Le entità grezze del DWG** (ADR 0062, punto 4): un'entità dello spazio
   modello che non si decodifica sta nel documento come `RawEntity` con tipo,
   handle e chiave d'ordine e **senza gruppi**. Il commento di `RawEntity` lo
   dice. In `appendEntities` di `dxf_write.cpp` un'entità grezza senza gruppi
   **non si scrive** (nel DXF non c'è niente da scrivere; l'avviso della D3
   arriva con la 0.8.4, e prima di allora il salvataggio di un disegno letto
   da un DWG è rifiutato da PT27, D1). Nessun altro codice cambia: un'entità
   grezza non si disegna e non si sceglie già oggi.
3. **`tg/io/dwg.hpp`**, l'interfaccia pubblica del DWG (ADR 0062, punto 1):

   ```cpp
   /// True when `bytes` begin with a DWG version string, "AC10" and two
   /// digits; a DXF never does (docs/adr/0062, point 12).
   [[nodiscard]] bool looksLikeDwg(std::string_view bytes);

   /// A drawing from the bytes of a DWG 2010, 2013 or 2018 (docs/adr/0062).
   /// The document has raw().dwg; report.raw counts the objects kept only
   /// as bits, by DXF name.
   [[nodiscard]] Result<ReadResult> readDwg(std::string_view bytes);

   /// One object whose bits, encoded again from what was decoded, differ
   /// from the original (docs/adr/0062, point 16).
   struct RecodeDifference {
       std::uint64_t handle{0};
       std::string dxfName;
       std::string stream;      ///< "data", "strings" or "handles"
       std::uint64_t bit{0};    ///< the first bit that differs, from the stream start
       friend bool operator==(const RecodeDifference&, const RecodeDifference&) = default;
   };

   /// Decodes the DWG and encodes again every decoded object whose DXF name is
   /// in `types` (every decoded object if `types` is empty); the differences,
   /// in handle order. Errors as readDwg().
   [[nodiscard]] Result<std::vector<RecodeDifference>> recodeDwg(
       std::string_view bytes, std::span<const std::string> types);
   ```

   Qui `looksLikeDwg` è vero; `readDwg` e `recodeDwg` rispondono
   `Error{Error::Kind::NotImplemented, 0, "reading DWG files is not implemented yet"}`
   fino a PT10, così PT4 e i riferimenti partono prima.
4. **`ReadReport::raw`**: `std::map<std::string, int> raw; ///< DWG objects
   kept only as bits, by DXF name (docs/adr/0062, point 10)`, vuoto per un
   DXF.

## Regole della tappa che valgono qui

- `core` non interpreta i bit (ADR 0062, punto 4) e non include niente di
  `io`.
- File comuni: `core/CMakeLists.txt`, `io/CMakeLists.txt`,
  `tests/CMakeLists.txt` (solo le righe dei file nuovi). `dwg.hpp` lo completa
  PT10.

## Test richiesti

- `dwg_source_test.cpp`: `find` su handle presenti, assenti, primo e ultimo;
  uguaglianza; un `Document` con `RawDrawing::dwg` si copia e si confronta.
- `dwg_api_test.cpp`: `looksLikeDwg` su `AC1032…`, `AC1015`, `AC10` corto,
  un DXF (`  0\r\nSECTION`), una stringa vuota; `readDwg` e `recodeDwg`
  `NotImplemented`.
- In un test di `dxf_write`: un documento con una `RawEntity` senza gruppi fra
  due entità gestite si scrive senza di lei, e le altre restano nel loro
  ordine.

## Fatto quando

- Le interfacce sono quelle sopra, i test passano e la CI è verde.
