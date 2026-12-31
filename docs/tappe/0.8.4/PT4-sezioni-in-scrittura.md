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
   /// The two sections. The frames follow one another in the order given, without
   /// gaps, and the map, sorted by handle, has their new positions. Precondition:
   /// the handles are unique.
   [[nodiscard]] ObjectSections writeObjects(std::span<const StoredObject> objects);

   [[nodiscard]] std::vector<std::uint8_t> writeClasses(std::span<const DwgClass> classes,
                                                        Version version,
                                                        std::uint8_t maintenanceVersion);
   [[nodiscard]] std::vector<std::uint8_t> writeHeaderVars(HeaderVars variables,
                                                           Version version,
                                                           std::uint8_t maintenanceVersion);
   /// The sections of the table below, for a drawing that has none.
   [[nodiscard]] std::vector<Section> fixedSections(const FixedSectionData& data);

   /// AcDb:AppInfo: the signature of Tecnigrafo.
   [[nodiscard]] Section applicationSection(Version version);
   /// AcDb:ObjFreeSpace, which has the number of objects and their position.
   [[nodiscard]] Section freeSpaceSection(Version version, std::size_t objects);
   ```

   `FixedSectionData` (versione, tabella codici, date, seme degli handle,
   `$MEASUREMENT`) lo definisce il pacchetto.
   **Chi scrive che cosa.** `fixedSections` serve a un disegno nato senza un DWG nella
   stessa versione (PT24). Una copia (PT17) tiene invece i byte originali:

   | Sezione | Disegno nuovo | DWG nella sua versione |
   |---|---|---|
   | `AcDb:Handles`, `AcDb:AcDbObjects` | `writeObjects` | `writeObjects` |
   | `AcDb:Header` | `writeHeaderVars` | i byte originali; `writeHeaderVars` se una variabile o il seme cambia |
   | `AcDb:Classes` | `writeClasses` | i byte originali; `writeClasses` se cambia una classe o un conteggio |
   | `AcDb:AppInfo` | `applicationSection` | `applicationSection` |
   | `AcDb:ObjFreeSpace` | `freeSpaceSection` | `freeSpaceSection` |
   | `AcDb:Preview` | senza immagini | i byte originali, immagini comprese |
   | `AcDb:SummaryInfo`, `AcDb:FileDepList`, `AcDb:RevHistory`, `AcDb:AuxHeader`, `AcDb:Template` | vuote o predefinite, da `fixedSections` | i byte originali |
   | ogni altra | non c'è | i byte originali |

2. **La cornice dell'oggetto:** dimensione, bit del flusso degli handle, tipo, i
   tre flussi, i bit di riempimento a 1 come AutoCAD, il CRC.
3. **La firma.** `AcDb:AppInfo` dice `Tecnigrafo` e **niente altro che cambi da
   una versione all'altra del programma**: niente numero di versione, altrimenti
   ogni rilascio cambierebbe i byte e il sigillo. Mai il testo «TrustedDWG» né
   altri testi di Autodesk (ADR 0062, punto 14). `AcDb:SummaryInfo` di un disegno
   nuovo è vuota.
4. **L'anteprima** di `fixedSections` ha zero immagini: AutoCAD 2021 e LT 2026 la accettano (sonda
   del 2026-12-31).
5. **Date e identificativi** arrivano dal chiamante: qui non si legge l'orologio
   e non si genera niente di casuale.
6. **Provenienza** (ADR 0062, punto 17) in ogni file.

## Regole della tappa che valgono qui

- Il contenitore è di PT3, che lavora in parallelo: qui si consegnano byte di
  sezioni decompresse e non si chiama `writeContainer`.

## Test richiesti

- Per ogni DWG di prova: `readObjects` di `writeObjects` dà gli stessi oggetti, e ogni
  handle punta alla sua cornice nella posizione **nuova**. Le posizioni originali non si
  confrontano: AutoCAD lascia spazi, e l'ordine nel file non è quello degli handle.
  Anche con gli oggetti dati in un ordine diverso da quello degli handle; `readClasses(writeClasses)` e `readHeaderVars(writeHeaderVars)`
  ridanno i valori; `writeObjectFrame` con i tre flussi di un oggetto dà i suoi
  byte originali, CRC compreso.
- La mappa degli handle con salti grandi, con più blocchi di 2040 byte e vuota.
- `fixedSections` non contiene `Autodesk` né `TrustedDWG`, in nessuna codifica.

## Fatto quando

- I test passano su Linux e Windows, anche con i sanitizer.
