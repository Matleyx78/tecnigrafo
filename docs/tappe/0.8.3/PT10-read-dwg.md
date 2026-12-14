# [0.8.3-PT10] `io`: `readDwg`, dai bit ai gruppi DXF nell'ordine di AutoCAD

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** impegnativa
- **Agente:** claude
- **Modello e impegno:** forte; impegno alto
- **Riferimenti:** issue `[0.8.3-RT10]` (#…), agente codex, fascia leggera
- **Dipende da:** PT1 (revisione delle interfacce), PT3 (`DwgSource`,
  `dwg.hpp`), PT4 (le domande vere, e `dwg_questions_test.cpp`, che qui passa
  al lettore vero), PT8 (classi, handle, cornice), PT9 (descrizione unica),
  RT10
- **Modulo:** `io`
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md) per
  intero; [ADR 0018](../../adr/0018-conservazione-dati-non-gestiti.md), punti
  2 e 3; [ADR 0017](../../adr/0017-modulo-io-e-dxf.md), punti 5–7;
  `io/src/dxf_read.cpp` (`readDrawing`, `readDxf`),
  `io/include/tg/io/dxf_groups.hpp` (`GroupFile`); le schede
  [PT3](PT3-bit-nel-documento.md), [PT8](PT8-classi-e-handle.md) e
  [PT9](PT9-descrizione-unica.md); [dxf-di-prova.md](dxf-di-prova.md)

## File

- `io/src/dwg/dwg_read.hpp` (nuovo, interno), `io/src/dwg/dwg_read.cpp`
  (nuovo): `readDwgFull` (punto 8), `readDwg` e `recodeDwg`
- `io/src/dwg/dwg_types.hpp`, `io/src/dwg/dwg_types.cpp` (nuovi): il registro
  dei tipi decodificati (file comune dei pacchetti di tipi)
- `io/src/dwg/dwg_header.hpp`, `io/src/dwg/dwg_header.cpp` (nuovi):
  l'intestazione minima (catena: PT11 e PT12 la completano)
- `io/src/dwg/dwg_order_tables.cpp`, `dwg_order_blocks.cpp`,
  `dwg_order_objects.cpp`, con `dwg_order.hpp` (nuovi): l'ordine delle
  sezioni (catene: PT13, PT14 e PT20 li completano)
- `io/src/dwg/dwg_api.cpp` (il corpo vero di `readDwg` e `recodeDwg`)
- `io/src/dxf_read.hpp` (nuovo, interno) e `io/src/dxf_read.cpp`: si dichiara
  `readDrawing` perché il DWG lo usi, con un parametro interno facoltativo per
  il posto delle entità grezze (punto 1.5); per un DXF il parametro è vuoto e
  niente cambia
- `io/CMakeLists.txt` (file comune)
- `tests/fuzz/fuzz_dwg.cpp` (da `readContainer` a `readDwg`)
- `tests/io/dwg_read_test.cpp` (nuovo), `tests/CMakeLists.txt` (file comune)
- `tests/io/dwg_api_test.cpp` (di PT3) e `tests/script/dwg_questions_test.cpp`
  (di PT4): i casi che si aspettano `NotImplemented` passano al lettore vero
  (punto 9)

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
   5. le entità grezze della sezione `ENTITIES` del DXF, cioè dello spazio
      modello e dello spazio carta attivo (`*Paper_Space`, con il 67 a 1),
      entrano nel documento come `RawEntity` senza gruppi (tipo DXF, handle,
      PT3) **al loro posto**: la loro chiave d'ordine è quella della loro
      posizione in `ENTITIES`, fra le entità lette che le precedono e quelle
      che le seguono, come se fossero lette con loro (ADR 0018, punto 2; mai
      in fondo). Il posto lo dice l'ordine di `ENTITIES` (punto 3), e
      `readDrawing` lo riceve dal parametro interno (per esempio, per ogni
      grezza, l'indice della prima entità letta che la segue); la scelta del
      mezzo è del pacchetto, dentro `io`. Le entità grezze dei blocchi e degli
      altri layout (`*Paper_Space0`…) restano solo nei bit. A chi appartiene
      un'entità lo dicono i suoi dati comuni (PT9: il modo dell'entità, 2 per
      lo spazio modello, 1 per lo spazio carta attivo, 0 con il record del
      blocco fra gli handle), che si leggono per ogni entità, anche di un tipo
      non decodificato; se non si leggono, lo dice la lista delle entità di un
      record di blocco che la nomina (dopo PT14). Un'entità grezza che nessuna
      delle due cose attribuisce resta solo nei bit, con l'avviso del punto
      1.2, ed è **di appartenenza sconosciuta** (punto 8; la decisione D2b la
      usa per `-INSERT`, PT28);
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
8. **`readDwgFull`**, interno a `io` (`io/src/dwg/dwg_read.hpp`), per
   l'importazione come blocco (PT28) e per il banco del tempo (PT30);
   `readDwg` lo chiama e ne dà solo `result`:

   ```cpp
   /// A raw DWG entity, kept only as bits or without groups.
   struct RawDwgEntity {
       std::uint64_t handle{0};
       std::string dxfName;
   };

   /// The time of each step of readDwg, for the bench (PT30).
   struct DwgTimes {
       std::chrono::nanoseconds container{0}, decoding{0}, groups{0}, assembly{0};
   };

   /// What readDwg reads, with what io needs beyond the document.
   struct DwgRead {
       ReadResult result;  ///< what readDwg() returns
       GroupFile groups;   ///< the DXF groups of point 1.3, in AutoCAD's order
       /// The raw entities by the handle of the block record that owns them
       /// (*Model_Space, *Paper_Space, a layout or a block), in their order;
       /// key 0 for those whose owner is unknown (point 1.5).
       std::map<std::uint64_t, std::vector<RawDwgEntity>> rawByOwner;
       DwgTimes times;
   };

   [[nodiscard]] Result<DwgRead> readDwgFull(std::string_view bytes);
   ```
9. **Dal segnaposto al lettore** (i test di PT3 e PT4): i casi di
   `dwg_api_test.cpp` e `dwg_questions_test.cpp` che si aspettano
   `NotImplemented` diventano casi del lettore vero, senza perdere copertura:
   `readDwg` e `recodeDwg` sui byte di un DWG troncato danno l'errore del
   contenitore (PT7) e su un DWG costruito danno il documento; le definizioni
   `DWG` e `recode` di `dwg_questions_test.cpp` leggono il DWG costruito, e la
   definizione su un file troncato ferma il file con l'errore di lettura.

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
- Il posto delle entità grezze: nello spazio modello una gestita, una grezza
  e un'altra gestita, nell'ordine della lista; la grezza resta in mezzo nel
  documento. Una grezza dello spazio carta attivo entra anche lei; una di un
  altro layout e una di un blocco no, e stanno in `rawByOwner` sotto il loro
  record; una con i dati comuni rotti, che nessuna lista nomina, sta sotto 0.
- `readDwgFull`: `result` uguale a quello di `readDwg`, i quattro tempi
  presenti.
- `recodeDwg` sullo stesso file: nessuna differenza; con un bit cambiato nei
  dati dell'oggetto registrato, la differenza giusta.

## Fatto quando

- I casi di RT10 passano; i test di PT3 e PT4 sono passati al lettore vero
  (punto 9); la CI è verde.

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
  annunciate da PT33 (vere con PT4, che PT10 aspetta); la lettura del gemello
  dall'oracolo da PT5 (strada **A**); il passo di LibreDWG da PT2. Tutto in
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
- **LibreDWG sui file veri:** con queste fonti il passo di LibreDWG di PT2 legge
  per la prima volta i DWG di AutoCAD. La pull request di RT10 controlla nel
  log del passo un esito per ogni DWG delle fonti, tutti `ok`: è la verifica
  di PT2 sui file veri, e la pull request la riporta. Un file che LibreDWG non legge è un motivo
  estraneo al lavoro: RT10 lo scrive nella pull request e si ferma.
- **Risposte condivise:** nessuna: i disegni DXF non cambiano, e `raw` si
  chiede solo sui tipi che restano grezzi per tutta la tappa.
- **Regole già scritte:** ADR 0062, punti 10, 12 e 15; PT7, punto 3 (i
  messaggi); PT3 (le entità grezze senza gruppi contano in `unhandled`).
