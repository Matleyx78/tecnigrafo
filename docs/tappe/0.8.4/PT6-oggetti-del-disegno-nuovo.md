# [0.8.4-PT6] `io`: ciò che AutoCAD mette in ogni disegno

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** non servono: funzione interna, che si vede solo con PT24 (RT24 la verifica); i valori vengono da `dwg-vuoto`, scritto da AutoCAD
- **Dipende da:** PT1
- **Modulo:** `io`
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 9 e 14; `io/src/dxf_skeleton.cpp`; `io/include/tg/io/dxf_groups.hpp` (`GroupFile`); in dxf-test-file `dwg/dwg-vuoto-2018.dxf`; in dwg-analisi `risultati/autocad-sonde-0.8.4-2/dxf/parte-b/s4-nuovo-vuoto-minimo-2018.dxf` (un DXF di Tecnigrafo completato da AutoCAD)

## File

- `io/src/dwg/dwg_new_objects.hpp`, `io/src/dwg/dwg_new_objects.cpp`
- `io/src/dwg/dwg_new_objects_data.cpp`
- `tests/io/dwg_new_objects_test.cpp`

## Cosa fare

1. **La funzione**, che lavora sui gruppi DXF e non sui bit, così si prova senza
   scrittore:

   ```cpp
   /// Adds to a drawing what AutoCAD puts in every one and `drawing` lacks:
   /// header variables, classes, dictionaries and objects. What is there
   /// already is not touched. New handles come from `handles`. Added groups have
   /// line 0 in drawing.lines, as those of readDwg(), so that groups and lines keep
   /// the same size.
   ///
   /// Precondition: handles.next() is above every handle of `drawing`, and every
   /// object that needs a handle has its own, unique (PT24 gives the missing ones
   /// first, from the same NewHandles).
   void completeDrawing(GroupFile& drawing, NewHandles& handles);
   ```

2. **I dati** sono i gruppi di `dwg-vuoto-2018.dxf`, pubblicato con licenza CC0:
   variabili d'intestazione, classi, dizionari, 24 `VISUALSTYLE`, 17 `SCALE`, 3
   `MATERIAL`, `MLINESTYLE`, `MLEADERSTYLE`, `TABLESTYLE` con il suo
   `CELLSTYLEMAP`, gli stili delle viste di dettaglio e di sezione, il segnaposto
   dello stile di stampa, le `DICTIONARYVAR` e i `LAYOUT`. Stanno in
   `dwg_new_objects_data.cpp` come testo DXF, in stringhe di meno di 16 kB l'una
   (il limite di MSVC). In testa il file dice da dove vengono e come si rifanno.
3. **Che cosa non si copia:** `ACAD_CIP_PREVIOUS_PRODUCT_INFO`, ogni voce che nomina
   un prodotto di Autodesk, `$LASTSAVEDBY`, `$FINGERPRINTGUID` e `$VERSIONGUID` (li
   calcola PT24), le date `$TD…` e `$TDU…` (una data fissa dichiarata nel file).
4. **Che cosa manca, e come si decide:**
   - una **variabile** d'intestazione si aggiunge se non c'è; `$HANDSEED` segue gli
     handle presi;
   - un **dizionario** della radice che non c'è si aggiunge intero, con i suoi
     oggetti; uno che c'è resta com'è, salvo le voci che AutoCAD non lascia
     cancellare: `ByBlock`, `ByLayer` e `Global` in `ACAD_MATERIAL`, `Normal` in
     `ACAD_PLOTSTYLENAME`;
   - una **classe** si aggiunge in coda se non c'è e un oggetto del disegno la usa;
   - `390` = `0` di un `LAYER` (F14, #1401) diventa l'handle del segnaposto
     `Normal`; il 347 che manca, quello del materiale `Global`.
5. **Gli handle.** Ogni oggetto aggiunto ne prende uno nuovo, e i suoi riferimenti si
   riscrivono: verso un altro oggetto aggiunto, con il suo handle nuovo; verso un oggetto
   che **il disegno ha già** (il layer `0`, lo stile `Standard`, la radice, un dizionario,
   il `Normal` di `ACAD_PLOTSTYLENAME`), con l'handle che ha lì. La corrispondenza è per
   ruolo, cioè tabella e nome del record o percorso nei dizionari, mai per numero: lo
   stesso oggetto in `dwg-vuoto` ha un altro handle.
6. **Nessun handle si prende due volte:** `NewHandles` non conosce quelli occupati,
   quindi la precondizione si controlla con un `assert`, e `$HANDSEED` in uscita è
   `handles.next()`.

## Regole della tappa che valgono qui

- Il DXF dei disegni nuovi **non** passa da qui e resta piccolo: decisione 5 del
  2026-12-31.

## Test richiesti

- Un disegno vuoto di Tecnigrafo completato ha gli stessi oggetti per tipo e per
  nome di `dwg-vuoto-2018`, tolti quelli del punto 3.
- Ogni riferimento del risultato punta a un oggetto che c'è, e nessun handle è
  doppio.
- Applicata due volte, la seconda non cambia niente: né gruppi, né handle, né il seme.
- Un disegno con `$HANDSEED` più basso del suo handle più alto, preparato come fa PT24:
  nessun handle doppio.
- Un disegno con `ACAD_PLOTSTYLENAME` e un `Normal` con un handle suo: il 390 = 0 di un
  layer punta a quello.
- `groups` e `lines` hanno la stessa lunghezza.
- `dwg-vuoto-2018.dxf` e `autocad-quote.dxf` non cambiano, tranne ciò che il punto
  4 dice.
- Un DXF con un `ACAD_SCALELIST` di una sola voce la conserva così.
- Nei dati non compare `Autodesk`, `AutoCAD` né `ACAD_CIP`.

## Fatto quando

- I test passano su Linux e Windows.
- `readDxf` del risultato non dà avvisi.
