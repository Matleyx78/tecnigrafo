# [0.8.6-PT2] `cmd`: i file dei comandi nuovi e la loro registrazione, vuoti

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** facile
- **Agente:** codex
- **Modello e impegno:** leggero; impegno basso
- **Riferimenti:** non servono: nessun comportamento
- **Dipende da:** —
- **Modulo:** `cmd` (più le righe dei `CMakeLists.txt` di `core` e `tests`)
- **Da leggere:** `cmd/src/builtin_commands.cpp`; `cmd/include/tg/cmd/command_registry.hpp`;
  `cmd/src/commands/grid_commands.cpp` (una famiglia di comandi in un file)

## File

- `cmd/src/builtin_commands.cpp`, `cmd/CMakeLists.txt`, `core/CMakeLists.txt`,
  `tests/CMakeLists.txt`
- in `cmd/include/tg/cmd/commands/` e `cmd/src/commands/` (nuovi):
  `inquiry_commands`, `list_command`, `view_commands`, `stretch_command`,
  `array_command`, `matchprop_command`, `align_command`,
  `donut_revcloud_commands`, `point_commands`, `construction_line_commands`,
  `divide_measure_commands`
- in `core` (nuovi, solo l'intestazione con il commento e il file vuoto):
  `measure`, `stretch`, `stations`
- in `tests/cmd/` e `tests/core/` un file di test per ognuno, vuoto

## Cosa fare

I pacchetti delle onde 1 e 2 aggiungono comandi nello stesso momento. Questo
prepara i loro file, così nessuno tocca quelli degli altri.

1. Ogni famiglia ha una funzione, dichiarata nella sua intestazione:

   ```cpp
   /// Adds the commands of this family, each with its description
   /// (docs/adr/0026). Empty until its package is merged.
   void registerInquiryCommands(CommandRegistry& registry);
   ```

   Le altre: `registerListCommand`, `registerViewCommands`,
   `registerStretchCommand`, `registerArrayCommand`, `registerMatchpropCommand`,
   `registerAlignCommand`, `registerDonutRevcloudCommands`,
   `registerPointCommands`, `registerConstructionLineCommands`,
   `registerDivideMeasureCommands`.
2. `registerBuiltinCommands` le chiama tutte in fondo, in quest'ordine. Il
   commento sull'ordine alfabetico cambia: vale dentro ogni famiglia.
3. **Nessun comando nuovo si vede:** le funzioni sono vuote, e i nomi restano
   sconosciuti finché il loro pacchetto non li aggiunge.
4. Le righe dei `CMakeLists.txt` in ordine alfabetico.

## Regole della tappa che valgono qui

- Nessun comando esistente cambia nome, alias, descrizione o posto.

## Test richiesti

- L'elenco di `tecnigrafo-script describe` è identico a prima.
- La compilazione passa senza avvisi con i file vuoti su tutti i sistemi.

## Fatto quando

- La CI è verde e nessun caso di verifica cambia.
