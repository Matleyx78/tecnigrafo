# [0.8.3-PT7] `io`: contenitore R2004 in lettura, limiti e fuzzing

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** non servono: nessun comportamento visibile fino a
  [PT10](PT10-read-dwg.md), che lo verifica con RT10 (versioni rifiutate, file
  danneggiati, `dwg-grande`); test di unità e fuzzing
- **Dipende da:** —
- **Modulo:** `io` (`io/src/dwg/`), più il bersaglio di fuzzing
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti
  2, 6, 12, 15 e 17; [ADR 0017](../../adr/0017-modulo-io-e-dxf.md), punti 6
  e 7; [ADR 0020](../../adr/0020-fuzzing-e-oracolo-ezdxf.md), punto 1; in
  ACadSharp `4ef6c6a`: `IO/DWG/DwgReader.cs` (le parti AC18:
  `readFileHeaderAC18`, `getSectionBuffer18`, la mappa delle pagine e delle
  sezioni), `IO/DWG/FileHeaders/DwgFileHeaderAC18.cs`,
  `DwgLZ77AC18Decompressor.cs`, `IO/DWG/DwgCheckSumCalculator.cs`,
  `CRC32StreamHandler.cs`; `tests/fuzz/fuzz_zip.cpp` e
  `tests/fuzz/CMakeLists.txt` (come si fa un bersaglio su una parte interna)

## File

- `io/src/dwg/dwg_container.hpp`, `io/src/dwg/dwg_container.cpp` (nuovi)
- `io/src/dwg/dwg_lz77.hpp`, `io/src/dwg/dwg_lz77.cpp` (nuovi):
  decompressione dell'LZ77 del 2004
- `io/src/dwg/dwg_checksum.hpp`, `io/src/dwg/dwg_checksum.cpp` (nuovi): CRC32
  e checksum delle pagine
- `io/CMakeLists.txt` (file comune)
- `tests/fuzz/fuzz_dwg.cpp` (nuovo), `tests/fuzz/CMakeLists.txt` (file comune)
- `tests/io/dwg_container_test.cpp` (nuovo), `tests/CMakeLists.txt` (file
  comune)

## Cosa fare

1. **Port da ACadSharp**, con intestazione, riga di provenienza e avviso MIT
   come in [PT6](PT6-flusso-di-bit.md) (ADR 0062, punto 17; il testo della
   licenza lo aggiunge PT6, `io/src/dwg/LICENSE.ACadSharp`: se PT6 non è
   ancora unito, aggiungilo tu con lo stesso nome, e chi arriva dopo si
   aggiorna).
2. **`readContainer(std::span<const std::uint8_t>) -> Result<Container>`** in
   `tg::io::dwg`: i primi 6 byte danno la versione; si accettano `AC1024`,
   `AC1027`, `AC1032`; per ogni altro `AC10xx`
   `Error{Unsupported, 0, "DWG version AC1021 is not supported: save the drawing as DWG 2010 or later, or as DXF"}`
   (con la versione letta; ADR 0062, punto 12); per byte che non cominciano con
   `AC10` e due cifre `Error{Malformed, 0, "not a DWG file"}`. Poi
   l'intestazione del 2004 (la parte cifrata a 0x80, con il controllo del suo
   CRC32), la mappa delle pagine, la mappa delle sezioni, e le pagine di ogni
   sezione, decompresse con l'LZ77 del 2004 e controllate con il loro
   checksum. `Container` dà la versione, il byte della versione di
   manutenzione, la tabella codici dell'intestazione del file e le sezioni
   per nome, ognuna come byte decompressi, nell'ordine del file.
3. **Messaggi di un file danneggiato** (ADR 0062, punto 15), tutti
   `Error{Malformed, 0, …}`; questi sono fissati, perché li verifica RT10:
   - file più corto dell'intestazione:
     `damaged DWG file: the file header is incomplete`;
   - CRC32 dell'intestazione cifrata sbagliato:
     `damaged DWG file: the file header checksum is wrong`;
   - una pagina che esce dal file o il cui checksum non torna:
     `damaged DWG file: page <n> is damaged` (n come nella mappa delle pagine).
   Gli altri cominciano con `damaged DWG file: ` e dicono che cosa (sezione,
   mappa, LZ77).
4. **Limiti** (ADR 0017, punto 7): nessuna ricorsione sui dati; nessuna
   riserva di memoria da un numero letto dal file oltre i byte che il file ha
   davvero (una sezione non può decomprimere più di 256 MiB, e non più di 64
   volte il file: oltre, `TooLarge`, `the DWG file is too large`); nessuna
   lettura fuori dai buffer; nessuna eccezione esce (la mancanza di memoria
   diventa `TooLarge` come in `readDxf`).
5. **Fuzzing** (ADR 0020, punto 1): `tests/fuzz/fuzz_dwg.cpp` chiama
   `readContainer` su un input qualunque (le intestazioni interne, come
   `fuzz_zip`); il corpus di partenza sono le fonti di `sorgenti.json`, che
   con RT10 contengono i DWG di prova. PT10 lo porterà su `readDwg`.

## Regole della tappa che valgono qui

- Si leggono solo AC1024, AC1027 e AC1032, con il contenitore del 2004; il
  2007 e i precedenti si rifiutano (ADR 0062, punto 12).
- File comuni: `io/CMakeLists.txt`, `tests/CMakeLists.txt`,
  `tests/fuzz/CMakeLists.txt`.

## Test richiesti

- LZ77: blocchi costruiti a mano con letterali, copie corte e lunghe, copie
  che si sovrappongono; dati che puntano prima dell'inizio o oltre la fine
  (errore).
- CRC32 e checksum: valori noti.
- `readContainer`: un file vuoto, `AC1015` (il messaggio), `AC1032` di 6 byte
  (intestazione incompleta), un'intestazione costruita con il CRC sbagliato,
  una mappa che punta fuori dal file.
- Il fuzzing gira nella CI (job `Fuzzing (io)`) senza arresti.

## Fatto quando

- I test passano con i sanitizer; il bersaglio di fuzzing gira tre minuti
  senza arresti; la CI è verde.
