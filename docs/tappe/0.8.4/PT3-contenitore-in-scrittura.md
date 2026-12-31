# [0.8.4-PT3] `io`: scrivere il contenitore R2004

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** non servono: funzione interna, senza risposte visibili; `readContainer(writeContainer(x)) == x` sui DWG di prova. La vede la domanda `roundtrip` di PT17
- **Dipende da:** PT1
- **Modulo:** `io`
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 2, 6, 13 e 17; `io/src/dwg/dwg_container.cpp`, `dwg_lz77.cpp`, `dwg_checksum.cpp`; in ACadSharp **v3.8.67** (`53abe12`), cartella `src/ACadSharp/IO/DWG/`: `DwgStreamWriters/DwgFileHeaderWriterAC18.cs`, `DwgFileHeaderWriterBase.cs`, `DwgLZ77AC18Compressor.cs`, `DwgWriter.cs`

## File

- `io/src/dwg/dwg_container_write.hpp`, `io/src/dwg/dwg_container_write.cpp`
- `io/src/dwg/dwg_container.hpp`, `io/src/dwg/dwg_container.cpp` (solo le costanti dei
  limiti, da condividere)
- `io/src/dwg/dwg_lz77_write.cpp`, `io/src/dwg/dwg_lz77.hpp`
- `tests/io/dwg_container_write_test.cpp`

## Cosa fare

1. **Il compressore** LZ77 del 2004, accanto a `decompressLz77`:

   ```cpp
   /// The bytes that decompressLz77() turns back into `input`. Deterministic.
   [[nodiscard]] std::vector<std::uint8_t> compressLz77(std::span<const std::uint8_t> input);
   ```

   La ricerca delle corrispondenze ha un limite di passi: il tempo cresce in modo
   lineare con i dati, anche su un ingresso di soli zeri o ripetuto.
2. **Il file:**

   ```cpp
   /// The DWG file with the sections of `container`, in their order.
   ///
   /// Precondition: the version is AC1024, AC1027 or AC1032, the names are
   /// unique, and AcDb:Preview, AcDb:SummaryInfo and AcDb:AppInfo are present
   /// (the file header has their addresses).
   ///
   /// Errors: TooLarge, "the drawing is too large for a DWG file", for a file
   /// that readContainer() would refuse as too large: a section, with the
   /// padding of its pages, beyond 256 MiB, or sections, padding and maps
   /// beyond 64 times the file.
   [[nodiscard]] Result<std::string> writeContainer(const Container& container);
   ```

   Pagine dei dati con la loro intestazione mascherata, mappa delle pagine, mappa
   delle sezioni, intestazione cifrata, CRC32 e checksum, seconda copia
   dell'intestazione. I limiti si calcolano con le stesse costanti del lettore, che si
   spostano in `dwg_container.hpp`. L'errore arriva fino a `writeDwg` (PT17) e al
   messaggio del comando.

   **I metadati** tornano tutti: `version`, `maintenanceVersion`,
   `acadMaintenanceVersion` e `codePage`, ciascuno nel byte da cui `readContainer` lo
   legge. In AC1032 i primi due numeri sono diversi (0 e 378 in un file di prova): non si
   ricava mai l'uno dall'altro.
3. **Gli attributi delle sezioni.** `Section` ha solo nome e byte: dimensione di
   pagina, compressione, cifratura e numero vengono da una tabella per nome in
   `dwg_container_write.cpp`. I valori si prendono da ACadSharp e si controllano
   sulle sezioni dei DWG di AutoCAD nella cartella `dwg/` di dxf-test-file: dove
   le due fonti non concordano fa testo AutoCAD. Un nome sconosciuto usa pagine da
   0x7400, compresse e non cifrate.
4. **L'ordine e i numeri** sono quelli di AutoCAD, che ACadSharp scrive giusti
   dalla v3.8.67: numeri decrescenti fino a 0.
5. **Provenienza** (ADR 0062, punto 17), file per file, sempre con l'avviso MIT:
   `dwg_container_write.*` da `DwgFileHeaderWriterAC18.cs` e
   `DwgFileHeaderWriterBase.cs` a `53abe12`; `dwg_lz77_write.cpp` da
   `DwgLZ77AC18Compressor.cs` a `4ef6c6a`, che le due versioni hanno uguale.

## Regole della tappa che valgono qui

- Un file danneggiato non deve mai uscire: ogni pagina ha i suoi checksum, e i
  byte di riempimento sono quelli di ACadSharp, non zeri. Con gli zeri AutoCAD non
  apre il file (sonda del 2026-12-31).

## Test richiesti

- `compressLz77`: vuoto, un byte, meno di 4 byte, soli zeri, casuale, ripetizioni
  lunghe oltre ogni soglia del formato, 1 MB ripetitivo entro un tempo dichiarato.
- `writeContainer` poi `readContainer`: stessi quattro metadati, sezioni, nomi, ordine e
  byte (`dwg-*-2018` con 0 e un numero di manutenzione diverso da 0), per i DWG di prova delle tre versioni (con `TG_VERIFICA_SOURCES`, come i
  test di lettura) e per un contenitore fatto a mano con una sezione sconosciuta,
  una vuota e una più lunga di una pagina.
- Una sezione oltre 256 MiB e una di soli zeri oltre 64 volte il file: `TooLarge`, senza
  consegnare byte (con i limiti passati dal test, senza riservare quella memoria).
- Due scritture danno gli stessi byte.

## Fatto quando

- I test passano su Linux e Windows, anche con i sanitizer.
- Il tempo di scrittura delle sezioni di `dwg-grande-2018` è nel riepilogo.
