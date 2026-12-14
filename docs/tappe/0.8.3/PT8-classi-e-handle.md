# [0.8.3-PT8] `io`: classi, mappa degli handle, cornice e bit di ogni oggetto

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** non servono: lo verifica RT10 attraverso `readDwg`
  (`twin … types=CLASSES`, `raw`); test di unità
- **Dipende da:** PT6 (flusso di bit), PT7 (contenitore)
- **Modulo:** `io` (`io/src/dwg/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti
  4, 7, 10 e 15; le schede [PT6](PT6-flusso-di-bit.md) e
  [PT7](PT7-contenitore.md); in ACadSharp `4ef6c6a`:
  `IO/DWG/DwgStreamReaders/DwgClassesReader.cs`, `DwgHandleReader.cs`, la
  cornice di un oggetto in `DwgObjectReader.cs` (dimensione, `OT`, dimensione
  dei dati in bit dal 2010, flusso delle stringhe e degli handle, CRC); in
  LibreDWG 0.15, `src/decode.c` (`read_2004_section_classes`,
  `read_2004_section_handles`, `dwg_decode_add_object`) come seconda fonte

## File

- `io/src/dwg/dwg_classes.hpp`, `io/src/dwg/dwg_classes.cpp` (nuovi)
- `io/src/dwg/dwg_handles.hpp`, `io/src/dwg/dwg_handles.cpp` (nuovi): mappa
  degli handle e cornice degli oggetti
- `io/src/dwg/dwg_fixed_types.hpp`, `io/src/dwg/dwg_fixed_types.cpp` (nuovi):
  i numeri dei tipi fissi del DWG e il loro nome DXF
- `io/CMakeLists.txt` (file comune)
- `tests/io/dwg_handles_test.cpp` (nuovo), `tests/CMakeLists.txt` (file
  comune)

## Cosa fare

1. **Port da ACadSharp**, con intestazione, provenienza e avviso MIT come in
   PT6.
2. **Classi** (`AcDb:Classes`): l'elenco con numero, nome DXF, nome C++,
   applicazione, segnali del proxy, entità o no, numero di istanze, versioni
   del DWG e di manutenzione; `classGroups(classes) -> core::RawGroups` dà la
   sezione `CLASSES` del DXF come la scrive AutoCAD (`0 CLASS`, `1`, `2`, `3`,
   `90`, `91`, `280`, `281`), nell'ordine delle classi. La sezione si conserva
   anche come byte (`DwgSource::classes`).
3. **Mappa degli handle** (`AcDb:Handles`): handle e posizione di ogni oggetto
   nella sezione `AcDb:AcDbObjects`, con il controllo del CRC di ogni blocco;
   un handle ripetuto o una posizione fuori dalla sezione:
   `damaged DWG file: the handle map is damaged`.
4. **Cornice di ogni oggetto**: dimensione (`MS`), dimensione in bit della
   parte degli handle (`UMC`, dal 2010), tipo (`OT`), i tre flussi (dati,
   stringhe, handle) come `BitReader` separati, il CRC finale controllato. Un
   oggetto la cui cornice non torna: `damaged DWG file: object <handle> is
   damaged`. Per ogni oggetto si tengono i byte originali e i dati del
   `core::DwgObject` di [PT3](PT3-bit-nel-documento.md) (handle, tipo, nome
   DXF dal numero fisso o dalla classe, byte, bit dei dati). Un oggetto di
   tipo sconosciuto non è un errore: è un grezzo, con il nome della sua classe
   (o `UNKNOWN_<numero>` se non ha neanche quella).
5. **Tipi fissi**: la tabella dei numeri fissi del DWG (da 0 a 82 e oltre, con
   `DIMENSION_*`, `VERTEX_*`, `POLYLINE_*`, i controlli delle tabelle…) e il
   loro nome DXF (`DIMENSION`, `VERTEX`, `POLYLINE`, `TABLE`; il `MINSERT`
   del DWG è un `INSERT` del DXF, con righe e colonne); serve a `raw` e a
   `twin`.
6. **Limiti**: il numero di oggetti e di classi non riserva memoria oltre i
   byte della sezione; nessuna lettura fuori dalla sezione.

## Regole della tappa che valgono qui

- Ogni oggetto della mappa degli handle viene letto e conservato, anche quelli
  che ACadSharp scarta (`ACAD_EVALUATION_GRAPH`, `ACSH_*`: analisi, § 2.2).
- File comuni: `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- Classi e mappa degli handle costruite a mano con il `BitWriter` di PT6, con
  i loro CRC: lettura, gruppi della sezione `CLASSES`, errori (CRC sbagliato,
  handle ripetuto, posizione fuori).
- Cornice: un oggetto costruito a mano con i tre flussi, letto e riletto dai
  suoi byte; CRC sbagliato.
- La tabella dei tipi fissi: i nomi DXF dei tipi della D4.

## Fatto quando

- I test passano con i sanitizer; la CI è verde. La verifica sui DWG di
  AutoCAD la fa RT10, quando PT10 lega tutto.
