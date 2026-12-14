# [0.8.3-PT10] `io`: `readDwg`, dai bit ai gruppi DXF nell'ordine di AutoCAD

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** impegnativa
- **Agente:** claude
- **Modello e impegno:** forte; impegno alto
- **Riferimenti:** issue `[0.8.3-RT10]` (#…), agente codex, fascia leggera
- **Dipende da:** PT1 (revisione delle interfacce), PT3 (`DwgSource`,
  `dwg.hpp`), PT8 (classi, handle, cornice), PT9 (descrizione unica), RT10
- **Modulo:** `io`
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md) per
  intero; [ADR 0018](../../adr/0018-conservazione-dati-non-gestiti.md), punti
  2 e 3; [ADR 0017](../../adr/0017-modulo-io-e-dxf.md), punti 5–7;
  `io/src/dxf_read.cpp` (`readDrawing`, `readDxf`),
  `io/include/tg/io/dxf_groups.hpp` (`GroupFile`); le schede
  [PT3](PT3-bit-nel-documento.md), [PT8](PT8-classi-e-handle.md) e
  [PT9](PT9-descrizione-unica.md); [dxf-di-prova.md](dxf-di-prova.md)

## File

- `io/src/dwg/dwg_read.cpp` (nuovo): `readDwg` e `recodeDwg`
- `io/src/dwg/dwg_types.hpp`, `io/src/dwg/dwg_types.cpp` (nuovi): il registro
  dei tipi decodificati (file comune dei pacchetti di tipi)
- `io/src/dwg/dwg_header.hpp`, `io/src/dwg/dwg_header.cpp` (nuovi):
  l'intestazione minima (catena: PT11 e PT12 la completano)
- `io/src/dwg/dwg_order_tables.cpp`, `dwg_order_blocks.cpp`,
  `dwg_order_objects.cpp`, con `dwg_order.hpp` (nuovi): l'ordine delle
  sezioni (catene: PT13, PT14 e PT20 li completano)
- `io/src/dwg/dwg_api.cpp` (il corpo vero di `readDwg` e `recodeDwg`)
- `io/src/dxf_read.hpp` (nuovo, interno) e `io/src/dxf_read.cpp`: si dichiara
  `readDrawing(const GroupFile&, std::string_view)` perché il DWG lo usi, senza
  cambiarlo
- `io/CMakeLists.txt` (file comune)
- `tests/fuzz/fuzz_dwg.cpp` (da `readContainer` a `readDwg`)
- `tests/io/dwg_read_test.cpp` (nuovo), `tests/CMakeLists.txt` (file comune)

## Cosa fare

1. **`readDwg`** (ADR 0062, punto 4):
   1. il contenitore (PT7), le classi e la mappa degli handle (PT8);
   2. ogni oggetto della mappa, con i suoi bit in `DwgSource::objects`; se il
      suo tipo è nel registro, lo si decodifica con la descrizione
      (`BitIn`); se la decodifica fallisce, l'oggetto resta grezzo e un
      avviso lo dice (`object <handle> (<TIPO>) kept as DWG data: <motivo>`),
      senza fermare la lettura;
   3. i gruppi del DXF di tutto il disegno, in un `GroupFile`, nell'ordine di
      AutoCAD: `HEADER` (`dwg_header.cpp`), `CLASSES` (PT8), `TABLES`,
      `BLOCKS`, `ENTITIES`, `OBJECTS` (gli ordini, punto 3), con `GroupsOut` e
      il risolutore dei nomi (PT9); gli oggetti grezzi non hanno gruppi;
   4. `readDrawing` su quel `GroupFile`: il disegno passa dallo stesso
      assemblatore di `readDxf`, con le stesse regole delle entità gestite e
      non gestite;
   5. le entità grezze dello spazio modello entrano nel documento come
      `RawEntity` senza gruppi (tipo DXF, handle, chiave d'ordine dopo
      l'ultima letta, PT3); quelle dei blocchi restano solo nei bit. Lo spazio
      di un'entità si sa dai suoi dati comuni (PT9: il modo dell'entità, 2 per
      lo spazio modello), che si leggono per ogni entità, anche di un tipo non
      decodificato: un'entità grezza i cui dati comuni non si leggono resta
      solo nei bit, con l'avviso del punto 1.2;
   6. `RawDrawing::dwg` con versione, versione di manutenzione, le sezioni
      `AcDb:Header` e `AcDb:Classes` e le sezioni non decodificate come byte;
      `report.raw` conta i grezzi per nome DXF.
2. **Registro** (`dwg_types.cpp`): una riga per tipo decodificato, con il nome
   DXF, il numero fisso o il nome della classe, la sezione del DXF in cui va,
   e le tre istanze della sua descrizione. Qui nasce **vuoto**: senza tipi
   ogni oggetto è grezzo. Ogni pacchetto di tipi aggiunge le sue righe, in
   ordine alfabetico del nome DXF.
3. **Ordini** (`dwg_order_*.cpp`): qui solo la forma e un ordine per handle;
   le regole di AutoCAD le scrivono i pacchetti che decodificano i
   contenitori: PT13 le tabelle (l'ordine fisso `VPORT`, `LTYPE`, `LAYER`,
   `STYLE`, `VIEW`, `UCS`, `APPID`, `DIMSTYLE`, `BLOCK_RECORD`, e i record
   nell'ordine del loro oggetto di controllo), PT14 i blocchi e le entità
   (l'ordine dei record dei blocchi e delle loro entità), PT20 gli oggetti (la
   visita dei dizionari dal dizionario radice). Il `GroupFile` ha le righe del
   file (`lines`) a 0.
4. **Intestazione minima** (`dwg_header.cpp`): `$ACADVER` (dalla versione),
   `$DWGCODEPAGE` (dalla tabella codici del file) e `$HANDSEED` (l'handle più
   alto della mappa più uno); PT11 e PT12 la sostituiscono con le variabili
   lette.
5. **Oggetti solo del DXF** (ADR 0062, punto 4): il registro permette a un
   tipo di dichiarare oggetti che si creano solo nel DXF; prendono handle
   nuovi dal seme del documento, nell'ordine in cui si creano. Il primo che lo
   usa è `TABLESTYLE` ([PT23](PT23-tablestyle.md)).
6. **`recodeDwg`**: come `readDwg` fino al punto 1.2, poi `recodeObject` (PT9)
   su ogni oggetto decodificato dei tipi chiesti.
7. **Errori e limiti** (ADR 0062, punto 15): quelli di PT7 e PT8; nessuna
   eccezione esce; la mancanza di memoria è `TooLarge` come in `readDxf`. Il
   bersaglio `fuzz_dwg` chiama `readDwg`.

## Regole della tappa che valgono qui

- Nessun oggetto si perde: ognuno è nei gruppi o grezzo, con i suoi bit
  (criterio di chiusura).
- File comuni: `io/CMakeLists.txt`, `tests/CMakeLists.txt`,
  `io/src/dwg/dwg_types.cpp` e `.hpp` (da qui in poi una riga per tipo).

## Test richiesti

- Un DWG costruito con il `BitWriter` (intestazione, classi, una mappa con tre
  oggetti: uno di un tipo di prova registrato nel test, uno sconosciuto, uno
  rotto): il documento, i gruppi, `report.raw`, l'avviso dell'oggetto rotto,
  `DwgSource` con i bit uguali.
- `recodeDwg` sullo stesso file: nessuna differenza; con un bit cambiato nei
  dati dell'oggetto registrato, la differenza giusta.

## Fatto quando

- I casi di RT10 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/dwg/lettura/domande.tgq
; oracle: ezdxf
D = DWG source=dwg-vuoto-2018
T = DXF source=dwg-vuoto-2018-dxf
? version D
? twin D T types=CLASSES
? open-error source=dwg-versioni-rifiutate-2000
? open-error source=dwg-versioni-rifiutate-2007
? open-error source=dwg-grande-2018
? open-error file=intestazione-incompleta.dwg
? open-error file=intestazione-rovinata.dwg
A = DWG source=dwg-acis-2018
? raw A types=ACAD_EVALUATION_GRAPH,ACDBASSOCPERSSUBENTMANAGER,ACDBPERSSUBENTMANAGER,ACSH_BOX_CLASS,ACSH_HISTORY_CLASS
? unhandled A
N = DWG source=dwg-non-gestiti-2010
? raw N types=ACAD_TABLE
```

Righe da controllare: `version` dall'oracolo (il gemello); le classi uguali al
gemello in 2010, 2013 e 2018; i messaggi delle versioni rifiutate (2000, 2004 e
2007, ADR 0062, punto 12) e dei file danneggiati (PT7, punto 3), su due file
del caso fatti dal RT da `dwg-vuoto-2018.dwg` (i primi 6 byte; un byte
cambiato nell'intestazione cifrata, a 0x80); `dwg-grande` che si legge
(`none`); i grezzi della D4 in `dwg-acis` e `dwg-non-gestiti` in tutte e tre le
versioni, con i conteggi dei risultati di dwg-analisi (sotto); `unhandled`
dall'oracolo (`3DSOLID` e `REGION` restano entità non gestite, PT3).

- **Strumenti:** `twin`, `raw`, `open-error` sui DWG e le definizioni `DWG`
  da PT4; la lettura del gemello dall'oracolo da PT5 (strada **A**). Tutto in
  «Dipende da» di RT10.
- **Dipendenze:** nessun comando; i file del caso li fa il RT.
- **Fonte:** i gemelli di AutoCAD; i grezzi per tipo dai risultati di
  `Matleyx78/dwg-analisi` a `e8a419e` (`risultati/lettura/dettagli/*/dwg-acis-*.json`
  e `dwg-non-gestiti-*.json`, oggetti persi o sconosciuti per i due lettori)
  e dagli «Objects in DXF» dei `.txt`, mai da Tecnigrafo.
- **Fonti dei riferimenti:** RT10 aggiunge **tutte** le fonti DWG della tappa
  in `tests/verifica/sorgenti/0.8.3-RT10.json`, con `format` e `twin`
  ([dxf-di-prova.md](dxf-di-prova.md), «Come si usano»): ogni DWG e ogni
  gemello di `dwg/` a `7cd064d`, salvo `dwg-grande` 2010 e 2013 (DWG e DXF:
  i DXF pesano 15 MB l'uno, e il 2018 basta per i limiti e per il tempo).
- **Risposte condivise:** nessuna: i disegni DXF non cambiano, e `raw` si
  chiede solo sui tipi che restano grezzi per tutta la tappa.
- **Regole già scritte:** ADR 0062, punti 10, 12 e 15; PT7, punto 3 (i
  messaggi); PT3 (le entità grezze senza gruppi contano in `unhandled`).
