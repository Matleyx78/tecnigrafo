# [0.8.3-PT6] `io`: flusso di bit nei due versi e CRC degli oggetti

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** non servono: nessun comportamento visibile; test di unità
  `read(write(x)) == x` per ogni codifica
- **Dipende da:** —
- **Modulo:** `io` (cartella nuova `io/src/dwg/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti
  2, 5, 15 e 17; [ADR 0017](../../adr/0017-modulo-io-e-dxf.md), punti 6 e 7;
  in ACadSharp al commit `4ef6c6a` (MIT): `src/ACadSharp/IO/DWG/DwgStreamReaders/DwgStreamReaderBase.cs`,
  `DwgStreamReaderAC12.cs`, `AC15`, `AC18`, `AC21`, `AC24`, e
  `DwgStreamWriters/DwgStreamWriterBase.cs` e successori, `CRC8StreamHandler.cs`;
  in LibreDWG 0.15: `src/bits.c` e `src/bits.h` (come fonte dei casi, non da
  tradurre); [CODING_STYLE.md](../../CODING_STYLE.md)

## File

- `io/src/dwg/dwg_bits.hpp`, `io/src/dwg/dwg_bits.cpp` (nuovi): lettore e
  scrittore del flusso di bit
- `io/src/dwg/dwg_crc.hpp`, `io/src/dwg/dwg_crc.cpp` (nuovi): il CRC a 16 bit
  degli oggetti e delle sezioni (quello che ACadSharp chiama CRC8)
- `io/src/dwg/LICENSE.ACadSharp` (nuovo): il testo MIT di ACadSharp
- `io/CMakeLists.txt` (file comune)
- `tests/io/dwg_bits_test.cpp` (nuovo), `tests/CMakeLists.txt` (file comune)

## Cosa fare

1. **Port da ACadSharp** (ADR 0062, punto 17): ogni file comincia con
   l'intestazione SPDX di Tecnigrafo, poi la riga di provenienza
   (`Ported from ACadSharp 4ef6c6a: src/ACadSharp/IO/DWG/…`) e l'avviso MIT di
   ACadSharp (Copyright (c) 2021 Albert Domenech) con il rimando al testo
   della licenza, in `io/src/dwg/LICENSE.ACadSharp`, che il pacchetto aggiunge
   accanto al codice come le licenze di `third_party/` (la 0.9 lo porta negli
   avvisi di terzi). È
   l'eccezione alla regola «non copiare codice» di AGENTS.md, decisa dal
   responsabile (2026-12-02).
2. **`BitReader`** su uno `std::span<const std::uint8_t>` con una posizione
   in bit, e **`BitWriter`** su un buffer che cresce, con le stesse codifiche
   nei due versi, solo per AC1024 e successivi: `B`, `BB`, `3B`, `BS`, `BL`,
   `BLL`, `BD`, `RC`, `RS`, `RL`, `RD`, `2RD`, `3RD`, `2BD`, `3BD`, `MC`, `MS`,
   `UMC`, `DD` (con il valore predefinito), `BT` (spessore), `BE`
   (estrusione), `OT` (tipo d'oggetto del 2010), `H` (riferimento a handle,
   con il codice e i valori relativi all'handle dell'oggetto), `TV` e `TU`
   (testi, `TU` in UTF-16LE dal 2007), `CMC` ed `ENC` (colori, con nome,
   album e trasparenza), `SN` (8 byte di GUID e simili). Il lettore non legge
   mai oltre la fine: ogni lettura fuori dai dati dà un errore
   (`damaged DWG file: …`, ADR 0062, punto 15) senza eccezioni né letture
   oltre il buffer, e un `BL` o un `MC` usato come numero di elementi non
   riserva memoria (lo controlla chi lo usa, PT8 e PT9). Lo scrittore non
   fallisce.
3. **CRC a 16 bit** con il seme dato, sui byte, nei due versi (calcolo e
   controllo).
4. Nessuna funzione pubblica: tutto in `tg::io::dwg`, dentro `io/src/dwg/`.

## Regole della tappa che valgono qui

- File comuni: `io/CMakeLists.txt`, `tests/CMakeLists.txt` (solo le righe dei
  file nuovi). Le intestazioni di `io/src/dwg/` le includono i test con
  `target_include_directories`, come per `zip.hpp`.

## Test richiesti

- Per ogni codifica, `read(write(x)) == x` sui valori ai bordi (0, −1, i
  massimi, i valori che cambiano la forma di `BS`, `BL`, `BD`, `DD`, `MC`,
  `MS`, `UMC`), sui testi vuoti e con caratteri fuori dal BMP, sui colori con e
  senza nome.
- Per ogni codifica, i bit esatti di almeno un valore presi da un esempio di
  ACadSharp o LibreDWG (citato nel test).
- Letture oltre la fine per ogni codifica: errore, nessun arresto.
- CRC: valori noti, CRC di un buffer vuoto.

## Fatto quando

- I test passano con i sanitizer; la CI è verde.
