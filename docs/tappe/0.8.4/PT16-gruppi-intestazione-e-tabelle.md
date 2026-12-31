# [0.8.4-PT16] `io`: dai gruppi al DWG, intestazione e `TABLESTYLE`

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.4-RT8]` (#…), agente claude, fascia leggera: il blocco `RT8e`
- **Dipende da:** PT5, RT8
- **Modulo:** `io`
- **Da leggere:** [PT5](PT5-quarto-adattatore.md), punti 2–6 e l'esempio in fondo; [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 3, 8 e 9; analisi della #1082, §§ 8.4 e 9.3; `bench/holes/tablestyle.py` di dwg-analisi; [PT11](../0.8.3/PT11-intestazione-1.md) e [PT12](../0.8.3/PT12-intestazione-2.md) della 0.8.3

## File

- `io/src/dwg/dwg_table_style.hpp`, `dwg_table_style.cpp`, `dwg_header_vars.hpp`, `dwg_header_vars_a.cpp`, `dwg_header_vars_b.cpp`, `dwg_header.hpp`, `dwg_header.cpp`
- `io/src/dwg/dwg_header_in.hpp`, `io/src/dwg/dwg_header_in.cpp`
- `tests/io/dwg_rebuild_header_test.cpp` (toglie la prova della risposta provvisoria)

## Cosa fare

1. **`fromGroups`** per `TABLESTYLE` (con il suo `CELLSTYLEMAP`) e le variabili della sezione `HEADER`.
2. **I gruppi calcolati** (`dxfOnly`) hanno ciascuno la loro inversa, scritta accanto:
   - `TABLESTYLE`: gli stili di cella vengono dal `CELLSTYLEMAP` del DXF; lo stile `Table`
     dai codici 40, 41 e 70; i vecchi codici per riga non si usano se il `CELLSTYLEMAP`
     c'è. Il 280 e il 281 nel DWG non esistono;
   - senza `CELLSTYLEMAP` (un DXF di altri programmi) gli stili di cella si ricavano dai
     codici vecchi, che ne sono la forma ridotta;
   - un `CELLSTYLEMAP` **presente ma inutilizzabile** (un blocco che manca, per esempio un
     bordo senza il suo `GRIDFORMAT`, o un gruppo non valido) vale come assente: si usano i
     codici vecchi, mai metà dell'uno e metà dell'altro. È una perdita che l'utente deve
     accettare (decisione del 2026-12-31), quindi PT24 la deve sapere **prima** di
     scrivere:

     ```cpp
     /// Whether the cell styles of a TABLESTYLE can be read whole from its
     /// CELLSTYLEMAP, both as DXF groups.
     [[nodiscard]] bool readableCellStyles(const core::RawGroups& tableStyle,
                                           const core::RawGroups& cellStyleMap);
     ```

   - il `CELLSTYLEMAP` è un altro oggetto: arriva da `groupsOf` (PT5, punto 3), seguendo il
     dizionario d'estensione della `TABLESTYLE`.
3. **L'intestazione** ha due ingressi, in `dwg_header_in.hpp`:

   ```cpp
   /// The objects that the header names and the DXF does not: the control objects of
   /// the tables, the dictionaries of the root, the records ByBlock, ByLayer and
   /// Continuous, the block records of the two spaces, and the handle seed.
   struct HeaderHandles { /* one Handle for each, named as in HeaderVars */ };

   /// The header of a drawing read from a DWG: only what differs from `original`
   /// changes; a DWG-only variable keeps its value.
   [[nodiscard]] Result<HeaderVars> updateHeader(HeaderVars original,
                                                 const core::RawGroups& header, Version version,
                                                 const HeaderHandles& handles,
                                                 const GroupsInContext& context);

   /// The header of a drawing without one in `target`: the defaults are those of
   /// dwg-vuoto in that version, then the groups.
   [[nodiscard]] Result<HeaderVars> newHeader(const core::RawGroups& header, Version target,
                                              const HeaderHandles& handles,
                                              const GroupsInContext& context);

   /// The variables of `original` rebuilt from their groups, as rebuildDwg() does;
   /// "$DIMSCALE" for each that differs. Never std::nullopt from this package on.
   [[nodiscard]] std::optional<std::vector<std::string>> rebuildHeader(const DwgHeader& original,
                                                                       const GroupsContext& names);
   ```

   Il primo serve a PT19, il secondo a PT24. Nessuna variabile solo-DWG resta a 0 dove
   AutoCAD lo segnala (`UXAREA` e simili, ADR 0062, punto 9).
4. **Tre valori non stanno in `HeaderVars`** e li mette il chiamante: `$MEASUREMENT` in
   `AcDb:Template` (`FixedSectionData`, PT4), `$ACADMAINTVER` nei metadati del contenitore
   (PT3) e `$DWGCODEPAGE` in `Container::codePage`. Una copia li prende dall'originale; un
   disegno nuovo `$MEASUREMENT` dai gruppi, e gli altri due da `dwg-vuoto` nella versione
   di destinazione, mai dal DXF.
5. **Senza originale** (oggetto nuovo o venuto da un DXF): ogni campo solo-DWG ha un
   valore predefinito che AutoCAD scrive in un oggetto uguale. Si prende dai DWG di
   prova, e il commento dice da quale.

## Regole della tappa che valgono qui

- Tocca solo l'intestazione della famiglia: non `dwg_types.cpp`, non `dwg_common.hpp`,
  non i `CMakeLists.txt`. Se serve un cambiamento in `GroupsIn`, dirlo prima nella
  issue, con il motivo: le altre famiglie lavorano in parallelo.
- `describe` non cambia: `recode` e `twin` dei casi uniti restano uguali.

## Test richiesti

- Per ogni tipo, nelle tre versioni: un valore cambiato per ogni gruppo calcolato, e
  i gruppi riletti dai bit scritti.
- Le liste con un elemento in più, uno in meno e vuote.
- Un oggetto costruito dai soli gruppi, senza originale: i campi solo-DWG hanno
  valori validi, mai 0 dove AutoCAD lo rifiuta (ADR 0062, punto 9).
- Un `CELLSTYLEMAP` completo, assente, senza un `GRIDFORMAT`, con un gruppo non valido: i
  primi due come sopra, gli altri uguali al caso «assente».
- `updateHeader`: cambiata una sola variabile, i bit scritti differiscono solo lì, e una
  variabile solo-DWG con un valore non predefinito resta com'era.
- `newHeader`: dai gruppi di ogni DWG di prova ridà le variabili con un gruppo; da un DXF
  senza variabili un'intestazione uguale a quella di `dwg-vuoto` nelle tre versioni,
  tranne gli handle.
- `rebuildHeader` di ogni DWG di prova: nessuna differenza.
- Un nome che manca (`$CLAYER` di un layer che non c'è): l'errore.

## Fatto quando

- `rebuild` risponde `same` per i suoi tipi in tutti i DWG di prova che li contengono, nelle tre versioni (blocco `RT8e`).
- `recode` e `twin` invariati; CI verde.

## Prova a secco dei riferimenti

```text
# domande.tgq
A = DWG source=dwg-stile-tabella-base-2010
B = DWG source=dwg-stile-tabella-base-2013
C = DWG source=dwg-stile-tabella-bordi-esterni-2018
; cambia con #<PT16>
? rebuild A types=TABLESTYLE,HEADER -> …
? rebuild B types=TABLESTYLE,HEADER -> …
? rebuild C types=TABLESTYLE -> …
```

- **Strumenti:** `rebuild`, annunciata da PT2 e realizzata da PT5.
- **Confine:** il commento `; cambia con #<PT16>` (ADR 0037, punto 5) sta prima del primo `rebuild`: da PT5 in poi la
  risposta non è più «non ancora» ma `missing <TIPO> <n>`.
- **Copertura:** un caso scrive sempre `types=`, solo con tipi di questa famiglia. `same`
  vuol dire che ogni tipo chiesto ha almeno un oggetto (altrimenti è `none <TIPO>`), e chi
  scrive il caso lo controlla nel DXF gemello, contando i gruppi 0. Ogni tipo della
  famiglia sta in almeno un caso, nelle tre versioni se il file di prova c'è; un tipo che
  nessun file di prova contiene si elenca nella pull request.
- **Dipendenze:** nessun comando.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** la definizione di `rebuild` in `domande.md`.
