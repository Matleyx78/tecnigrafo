# [3.0-PT2] Il modulo `schematic`, la sua opzione e la CI senza

- **Tappa:** 3.0 — [piano](../3.0-modello-degli-schemi.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: nessun comportamento
- **Dipende da:** —
- **Modulo:** `schematic` (nuovo), più la configurazione della build
- **Da leggere:** [ADR 0066](../../adr/0066-modello-degli-schemi.md), punto 1; `core/CMakeLists.txt` e
  `render/CMakeLists.txt` come modello; `tests/CMakeLists.txt`, righe 1–20;
  `.github/workflows/ci.yml`, job `linux-release`

## File

- `CMakeLists.txt`, `CMakePresets.json`
- `.github/workflows/ci.yml` (autorizzato da questa scheda)
- `schematic/CMakeLists.txt`, `schematic/include/tg/schematic/version.hpp`,
  `schematic/src/version.cpp`
- `tests/schematic/CMakeLists.txt`, `tests/schematic/module_test.cpp`

## Cosa fare

1. **L'opzione** `TG_BUILD_SCHEMATIC`, *Build the schematics module*, `OFF` per difetto,
   accanto alle altre in `CMakeLists.txt`. Accesa, aggiunge `schematic` dopo `mcp` e, con
   `TG_BUILD_TESTS`, `tests/schematic` dopo `tests`. Il commento sugli strati riceve
   `core <- schematic`.
2. **Il target** `tg_schematic`, alias `Tecnigrafo::schematic`: collega solo
   `Tecnigrafo::core`, con `tg_configure_target` come gli altri moduli.
3. **I test** in un eseguibile proprio, `tg_schematic_tests`, dalla cartella
   `tests/schematic`, che cerca GTest da sé. Così `tests/CMakeLists.txt`, che le altre
   linee cambiano di continuo, **non si tocca**.
4. **I preset** `ci` e `ci-release` mettono `TG_BUILD_SCHEMATIC` a `ON`; `tidy`, `asan` e
   `fuzz` lo ereditano. `debug` e `release` restano senza.
5. **La CI senza il modulo:** un passo nuovo nel job `linux-release`, dopo la
   compilazione, configura `ci-release` in una cartella sua con
   `-DTG_BUILD_SCHEMATIC=OFF -DTG_BUILD_TESTS=OFF` e compila il target `tecnigrafo`, con
   la cache del compilatore già pronta. Il suo nome dice che cosa prova: *Program without
   the optional modules*. Il 3D aggiungerà lì la sua opzione.
6. **Il controllo delle dipendenze:** la configurazione si ferma se `tg_schematic` collega
   un target del progetto diverso da `tg_core`, o se un target del CAD 2D (`tg_core`,
   `tg_render`, `tg_edit`, `tg_io`, `tg_cmd`, `tg_script`, `tg_mcp`, `tecnigrafo`) collega
   `tg_schematic`. Si legge `LINK_LIBRARIES` alla fine della configurazione, in
   `schematic/CMakeLists.txt`.
7. `version.hpp` ha solo `kSpecVersion`, la versione del contratto fra simboli e modello
   (`TG_SPEC`, oggi `1`), perché la libreria non sia vuota.

## Regole della tappa che valgono qui

- Il passo nuovo della CI non deve allungare il job di più di cinque minuti con la cache
  piena: la durata va scritta nella pull request. Se la supera, scrivilo e fermati: decide
  il responsabile.
- Una pull request che cambia `ci.yml` e i preset fa girare clang-tidy su tutto il
  progetto: è normale che duri di più.

## Test richiesti

- Il modulo si compila e il suo eseguibile di test gira su Linux e Windows.
- `ctest --preset ci` elenca i test di `tg_schematic_tests`.

## Fatto quando

- La CI è verde, con il passo *Program without the optional modules*.
- Con i preset `debug` e `release` nessun target nuovo compare.
