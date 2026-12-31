# [0.8.4-PT1] `io`: file nuovi della scrittura e firme pubbliche

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** facile
- **Agente:** codex
- **Modello e impegno:** leggero; impegno basso
- **Riferimenti:** non servono: nessun comportamento
- **Dipende da:** le issue della 0.8.6 che toccano `io/CMakeLists.txt` o `tests/CMakeLists.txt` e che all'apertura della 0.8.4 sono in lavoro (#1374, #1382, #1384, #1385, #1387; piano, sezione 6, "File comuni")
- **Modulo:** `io` (più i suoi test vuoti)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 1 e 8–10; `io/include/tg/io/dwg.hpp`; `io/src/dwg/dwg_api.cpp`

## File

- `io/include/tg/io/dwg.hpp`, `io/src/dwg/dwg_api.cpp`
- nuovi, in `io/src/dwg/`: `dwg_container_write.hpp/.cpp`, `dwg_lz77_write.cpp`,
  `dwg_header_in.hpp/.cpp`,
  `dwg_sections_write.hpp/.cpp`, `dwg_objects_write.cpp`, `dwg_groups_in.hpp/.cpp`,
  `dwg_rebuild.cpp`, `dwg_new_objects.hpp/.cpp`, `dwg_new_objects_data.cpp`,
  `dwg_losses.cpp`, `dwg_write.hpp/.cpp`, `dwg_write_modified.cpp`,
  `dwg_write_lists.cpp`, `dwg_write_convert.cpp`
- nuovi, in `tests/io/`: `dwg_container_write_test.cpp`, `dwg_sections_write_test.cpp`,
  `dwg_groups_in_test.cpp`, `dwg_new_objects_test.cpp`, `dwg_losses_test.cpp`,
  `dwg_write_test.cpp`, `dwg_write_modified_test.cpp`, `dwg_write_lists_test.cpp`,
  `dwg_write_convert_test.cpp`, e uno per famiglia di tipi:
  `dwg_rebuild_{tables,blocks,texts,polylines,simple,dimensions,objects,spline,header}_test.cpp`
- `io/CMakeLists.txt`, `tests/CMakeLists.txt`

## Cosa fare

1. **I file**, con l'intestazione GPL, il commento di una riga che dice che cosa
   conterranno e il nome del pacchetto (PT3–PT24), e il namespace vuoto. Le righe
   nei due `CMakeLists.txt` si aggiungono **solo qui**: nessun altro pacchetto
   della tappa li tocca.
2. **Le firme pubbliche** in `dwg.hpp`. In `dwg_api.cpp` hanno **subito il corpo
   definitivo**: il riparo `withinMemory`, come `readDwg`, e la chiamata alla funzione
   interna con lo stesso nome in `tg::io::dwg`. Le funzioni interne provvisorie stanno nel
   file di chi le realizza, e nessun altro pacchetto tocca più `dwg_api.cpp`:

   | Funzione interna | File | Risposta provvisoria | La sostituisce |
   |---|---|---|---|
   | `writeDwg` | `dwg_write.cpp` | `Unsupported`, `writing DWG files is not available yet` | PT17 |
   | `saveLosses` | `dwg_losses.cpp` | nessuna perdita | PT7 |
   | `rebuildDwg` | `dwg_rebuild.cpp` | `Unsupported`, `rebuilding DWG objects is not available yet` | PT5 |
   | `rebuildHeader` (firma in [PT16](PT16-gruppi-intestazione-e-tabelle.md), punto 3) | `dwg_header_in.cpp` | `std::nullopt`: non ancora | PT16 |


   ```cpp
   /// The DWG versions that are written (docs/adr/0062, point 12).
   enum class DwgVersion : std::uint8_t { R2010, R2013, R2018 };

   /// The drawing as a DWG file. The same document gives the same bytes: dates
   /// come from the document, identifiers from the bytes written
   /// (docs/adr/0062, point 13). Losses are not refused here: ask saveLosses().
   [[nodiscard]] Result<std::string> writeDwg(const core::Document& document,
                                              DwgVersion version);

   /// The formats a drawing is saved in.
   enum class SaveFormat : std::uint8_t { Cadx, Dxf, Dwg2010, Dwg2013, Dwg2018 };

   /// What saving in a format changes (docs/adr/0062, point 10).
   struct SaveLosses {
       std::map<std::string, int> omitted;  ///< objects left out, by DXF name
       /// The table styles written in their basic form, because their cell
       /// styles cannot be read; sorted.
       std::vector<std::string> basicTableStyles;

       [[nodiscard]] bool empty() const { return omitted.empty() && basicTableStyles.empty(); }

       friend bool operator==(const SaveLosses&, const SaveLosses&) = default;
   };

   [[nodiscard]] SaveLosses saveLosses(const core::Document& document, SaveFormat format);

   /// One object that its own DXF groups do not give back.
   struct RebuildDifference {
       std::uint64_t handle{0};
       std::string dxfName;
       int code{0};  ///< the first group that differs, or 0 if one is missing
   };

      struct RebuildReport {
       std::vector<RebuildDifference> differences;  ///< in handle order
       /// How many objects were rebuilt and compared, by DXF name.
       std::map<std::string, int> compared;
       /// The decoded types that cannot be filled from groups yet.
       std::map<std::string, int> missing;
   };

   /// Decodes every object whose DXF name is in `types` (all if empty), and the
   /// header variables as "HEADER", fills
   /// a new one from its DXF groups alone and compares the groups
   /// (docs/adr/0062, point 16). Errors as readDwg().
   [[nodiscard]] Result<RebuildReport> rebuildDwg(std::string_view bytes,
                                                  std::span<const std::string> types);
   ```

   3. **Le fonti dei test.** I test nuovi leggono i DWG di prova: qui, in
   `tests/CMakeLists.txt`, ogni file nuovo di `tests/io/` riceve la definizione
   `TG_DWG_WRITE_TEST_SOURCES` con `TG_VERIFICA_SOURCES_DIR`, in un solo
   `set_source_files_properties`. Se la cartella non c'è il test si salta, come gli altri.
4. Nessun altro comportamento cambia.

## Regole della tappa che valgono qui

- File comuni: i due `CMakeLists.txt`, righe in ordine alfabetico.
- Se un avviso segnala un file senza simboli, si aggiunge il solo namespace, mai
  un'eccezione agli avvisi.

## Test richiesti

- Le risposte provvisorie si provano **nel file del pacchetto che le sostituisce**, che
  le toglie: `writeDwg` in `dwg_write_test.cpp` (PT17), `saveLosses` in
  `dwg_losses_test.cpp` (PT7), `rebuildDwg` in `dwg_groups_in_test.cpp` (PT5),
  `rebuildHeader` in `dwg_rebuild_header_test.cpp` (PT16). `dwg_api_test.cpp` non cambia.
- Un test legge un DWG di prova con `TG_DWG_WRITE_TEST_SOURCES`.

## Fatto quando

- La CI è verde e tutti i casi già uniti sono invariati.
