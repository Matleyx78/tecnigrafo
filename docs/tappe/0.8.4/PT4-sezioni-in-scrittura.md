# [0.8.4-PT4] `io`: scrivere classi, handle, oggetti, intestazione e firma

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** non servono: funzioni interne, con la proprietà `read(write(x)) == x` sui DWG di prova. Le vede la domanda `roundtrip` di PT17
- **Dipende da:** PT1
- **Modulo:** `io`
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 5, 7, 13 e 14; `io/src/dwg/dwg_handles.hpp`, `dwg_classes.hpp`, `dwg_header.hpp`, `dwg_bits.hpp`; in ACadSharp `4ef6c6a`: `DwgHandleWriter.cs`, `DwgClassesWriter.cs`, `DwgHeaderWriter.cs`, `DwgAuxHeaderWriter.cs`, `DwgAppInfodWriter.cs`, `DwgPreviewWriter.cs`, e `DwgWriter.cs` per le altre sezioni

## File

- `io/src/dwg/dwg_sections_write.hpp`, `io/src/dwg/dwg_sections_write.cpp`
- `io/src/dwg/dwg_objects_write.cpp`
- `tests/io/dwg_sections_write_test.cpp`

## Cosa fare

1. **Le funzioni**, una per sezione, ciascuna inversa del lettore che c'è:

   ```cpp
   /// The bytes of one object, from its size to its CRC (StoredObject::bytes).
   [[nodiscard]] std::vector<std::uint8_t> writeObjectFrame(std::uint16_t type,
                                                            const BitWriter& data,
                                                            const BitWriter& strings,
                                                            const BitWriter& handles);

   struct ObjectSections {
       std::vector<std::uint8_t> objects;  ///< AcDb:AcDbObjects
       std::vector<std::uint8_t> handles;  ///< AcDb:Handles
   };
   /// The two sections, with the objects in the order given.
   [[nodiscard]] ObjectSections writeObjects(std::span<const StoredObject> objects);

   [[nodiscard]] std::vector<std::uint8_t> writeClasses(std::span<const DwgClass> classes,
                                                        Version version,
                                                        std::uint8_t maintenanceVersion);
   [[nodiscard]] std::vector<std::uint8_t> writeHeaderVars(HeaderVars variables,
                                                           Version version,
                                                           std::uint8_t maintenanceVersion);
   /// The sections that do not depend on the objects: preview without images,
   /// summary, application, file dependencies, revision history, auxiliary
   /// header, free space, template, second header.
   [[nodiscard]] std::vector<Section> fixedSections(const FixedSectionData& data);
   ```

   `FixedSectionData` (versione, tabella codici, date, seme degli handle,
   `$MEASUREMENT`) lo definisce il pacchetto.
2. **La cornice dell'oggetto:** dimensione, bit del flusso degli handle, tipo, i
   tre flussi, i bit di riempimento a 1 come AutoCAD, il CRC.
3. **La firma.** `AcDb:AppInfo` dice `Tecnigrafo` e **niente altro che cambi da
   una versione all'altra del programma**: niente numero di versione, altrimenti
   ogni rilascio cambierebbe i byte e il sigillo. Mai il testo «TrustedDWG» né
   altri testi di Autodesk (ADR 0062, punto 14). `AcDb:SummaryInfo` di un disegno
   nuovo è vuota.
4. **L'anteprima** ha zero immagini: AutoCAD 2021 e LT 2026 la accettano (sonda
   del 2026-12-31).
5. **Date e identificativi** arrivano dal chiamante: qui non si legge l'orologio
   e non si genera niente di casuale.
6. **Provenienza** (ADR 0062, punto 17) in ogni file.

## Regole della tappa che valgono qui

- Il contenitore è di PT3, che lavora in parallelo: qui si consegnano byte di
  sezioni decompresse e non si chiama `writeContainer`.

## Test richiesti

- Per ogni DWG di prova: `readObjects` di `writeObjects` dà gli stessi oggetti e
  la stessa mappa; `readClasses(writeClasses)` e `readHeaderVars(writeHeaderVars)`
  ridanno i valori; `writeObjectFrame` con i tre flussi di un oggetto dà i suoi
  byte originali, CRC compreso.
- La mappa degli handle con salti grandi, con più blocchi di 2040 byte e vuota.
- `fixedSections` non contiene `Autodesk` né `TrustedDWG`, in nessuna codifica.

## Fatto quando

- I test passano su Linux e Windows, anche con i sanitizer.
