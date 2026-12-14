# [0.8.3-PT4] `script`: i DWG nelle domande (`twin`, `versions`, `recode`, `raw`)

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** impegnativa
- **Agente:** claude
- **Modello e impegno:** forte; impegno alto
- **Riferimenti:** non servono: strumento di verifica, che nessun RT può
  provare prima di esistere; test di unità con DXF scritti a mano
- **Dipende da:** PT1 (revisione delle interfacce), PT3 (`readDwg`,
  `recodeDwg`, `DwgSource`)
- **Modulo:** `script` (più `docs/verifica/domande.md`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti
  4 e 16; [ADR 0018](../../adr/0018-conservazione-dati-non-gestiti.md), punto
  6; [docs/verifica/domande.md](../../verifica/domande.md), «File»;
  `script/src/file_questions.cpp` (`askAboutDrawing`, `FileDrawing`, la
  domanda `roundtrip`), `script/src/question_table.cpp`;
  `io/include/tg/io/dxf_groups.hpp`; [dxf-di-prova.md](dxf-di-prova.md), «Da
  sapere»; la scheda [PT3](PT3-bit-nel-documento.md)

## Perché

Ogni criterio di lettura della tappa si verifica qui: il nostro DWG → DXF
contro il gemello di AutoCAD, per handle, e lo stesso disegno nelle tre
versioni. I riferimenti dei pacchetti di tipi chiedono solo `same`, quindi il
peso sta tutto nelle regole del confronto, che sono scritte qui sotto.

## File

- `script/src/dwg_questions.cpp` e `script/src/dwg_questions.hpp` (nuovi): le
  domande; `script/src/dxf_compare.cpp` e `.hpp` (nuovi): il confronto per
  handle
- `script/src/file_questions.cpp` (le definizioni `DWG`, `open-error` sui DWG,
  `roundtrip` di un disegno DWG)
- `script/src/question_table.cpp`, `script/src/question_table.hpp` (file
  comune: una riga per domanda), `script/CMakeLists.txt` (file comune)
- `docs/verifica/domande.md` («File»: le definizioni e le domande nuove)
- `tests/script/dwg_questions_test.cpp`, `tests/script/dxf_compare_test.cpp`
  (nuovi), `tests/CMakeLists.txt` (file comune)

## Cosa fare

1. **Definizioni.** `D = DWG source=<nome>` e `D = DWG file=<nome>` leggono con
   `io::readDwg`, con le regole dei nomi di `DXF`. Un disegno `DWG` è un
   `FileDrawing` come gli altri: tutte le domande sui disegni (`version`,
   `units`, `count`, `unhandled`, `entity`, `generated`, `layers`…) valgono
   anche lì. Finché `readDwg` risponde `NotImplemented` la definizione ferma
   il file con "not implemented yet", come prima di P10 della 0.5.
2. **`open-error`** legge un `.dwg` con `io::readDwg`; un file di
   `sorgenti.json`, che non ha estensione, è un DWG se `io::looksLikeDwg` lo
   dice, altrimenti un DXF.
3. **`roundtrip D`** su un disegno `DWG`: `error: writing DWG files is not
   implemented yet` (arriva con la 0.8.4).
4. **`twin <D> <T> [types=<TIPO>,<TIPO>…]`**: `D` è un disegno `DWG`, `T` un
   `DXF` (il gemello). Si scrive `D` in DXF con `io::writeDxf` nella sua
   versione, si leggono i gruppi dei due file con `io::readGroups` e si
   confrontano **oggetto per oggetto, per handle**:
   - **Oggetti:** ogni oggetto con un handle (gruppo 5, o 105 per un
     `DIMSTYLE`) delle sezioni `TABLES`, `BLOCKS`, `ENTITIES` e `OBJECTS`, con
     il tipo del gruppo 0 (`TABLE` per gli oggetti di controllo delle
     tabelle). `HEADER` (per nome di variabile) e `CLASSES` (per nome DXF della
     classe, gruppo 1) sono due pseudo-tipi. Con `types=` si confrontano solo
     gli oggetti di quei tipi, nei due file.
   - **Gruppi:** in ordine, codice per codice, dopo il gruppo 0; le stringhe
     carattere per carattere; gli handle come numeri esadecimali; gli altri
     numeri, secondo il tipo del codice (i campi dei codici di
     [ADR 0017](../../adr/0017-modulo-io-e-dxf.md), punto 4), entro la
     tolleranza in vigore (`!tolerance absolute`, 1e-9 per difetto, ADR 0018,
     punto 6), salvo le regole N1 e N2 qui sotto. I gruppi 999 non contano.
   - **N1** (REGOLE-NUMERICHE.md): in una `SPLINE` i gruppi 10, 20, 30 e 40 si
     confrontano entro `kRelativeFitError` · M (10, 20, 30) e
     `kRelativeFitError` · |ultimo nodo| (40), con `kRelativeFitError` =
     2^-44 (`solid_space/geom2d/spline_fit.hpp`, `v0.4.0`) e M la più grande
     coordinata in valore assoluto dei punti di passaggio della spline nel
     documento di `D`, o dei suoi punti di controllo se non ne ha.
   - **N2:** le variabili `$TDCREATE`, `$TDUCREATE`, `$TDUPDATE`,
     `$TDUUPDATE`, `$TDINDWG`, `$TDUSRTIMER` entro 1e-8.
   - **Variabili che non si confrontano:** `$HANDSEED` (ADR 0018, punto 6);
     `$LASTSAVEDBY` quando nel gemello è vuoto (i DXF di prova sono ripuliti,
     i DWG fatti con AutoCAD 2021 no: [dxf-di-prova.md](dxf-di-prova.md)).
   - **Oggetti esclusi** (round-trip, ADR 0062, punto 4): un oggetto di `T` il
     cui handle non è nella mappa degli handle del DWG
     (`raw().dwg->find()` vuoto) è **non nel DWG**; un oggetto del nostro DXF
     il cui handle non c'è in `T` è **solo nel DWG**. Si contano e non si
     confrontano; nei gruppi degli altri oggetti un riferimento (330, 340,
     350, 360, e le coppie 3/350 e 3/360 di un `DICTIONARY`) a un oggetto
     escluso si toglie, nei due file, prima del confronto.
   - **Oggetti solo del DXF:** un `CELLSTYLEMAP` di `T` non nel DWG si
     abbina al nostro `CELLSTYLEMAP` con lo stesso proprietario (330) e lo
     stesso nome nel dizionario che lo contiene; il suo handle, e i
     riferimenti a lui, non si confrontano come valori.
   - **Grezzi:** un oggetto di `T` nella mappa degli handle ma che il nostro
     DXF non ha perché è solo bit (`DwgObject::decoded` falso) è **grezzo**.
   - **Ordine:** in ogni sezione, l'ordine degli oggetti confrontati dev'essere
     lo stesso (ADR 0062, punto 4).
   - **Risposta:** `same`, oppure un elenco separato da `; ` di:
     `different <handle> <TIPO> <codice>` (il primo gruppo diverso; per
     `HEADER` `different HEADER <$NOME>`, per `CLASSES` `different CLASSES
     <nome>`), `missing <handle> <TIPO>` (in `T`, nella mappa degli handle,
     né nel nostro DXF né grezzo), `extra <handle> <TIPO>` (nel nostro DXF e
     nella mappa degli handle, non in `T`), `order <SEZIONE> <handle>` (il
     primo fuori posto), e i conteggi `raw <TIPO> <n>`, `not-in-dwg <TIPO>
     <n>`, `dwg-only <TIPO> <n>`. L'elenco si confronta in qualunque ordine.
5. **`versions <A> <B>`**: due disegni `DWG` dello stesso disegno in due
   versioni. Si confrontano come in `twin` gli **oggetti del disegno**: le
   entità di `ENTITIES` e `BLOCKS`, `BLOCK` ed `ENDBLK`, i record delle
   tabelle; non `HEADER`, `CLASSES` e `OBJECTS`, e nei gruppi non si
   confrontano i riferimenti a oggetti di `OBJECTS` (gli handle dei dizionari
   d'estensione cambiano fra le versioni). Risposta: `same`, oppure
   `different <handle> <TIPO> <codice>`, `only-a <handle> <TIPO>`,
   `only-b <handle> <TIPO>`.
6. **`recode <D> [types=…]`**: `io::recodeDwg` sui byte del file di `D`.
   Risposta: `same`, o `different <handle> <TIPO> <flusso> <bit>` per ogni
   oggetto.
7. **`raw <D> [types=…]`**: `report.raw` di `readDwg`, `<TIPO> <n>` separati da
   `; `, o `none`.
8. Le righe nuove di [domande.md](../../verifica/domande.md), «File», con un
   esempio, e la tabella degli errori (un `twin` con `T` che non è un DXF, con
   `D` che non è un DWG: errore del file di domande).

## Regole della tappa che valgono qui

- Il confronto non legge mai LibreDWG e non usa Tecnigrafo come riferimento:
  il gemello è il riferimento (DECISIONI.md, 2026-12-02).
- File comuni: `script/src/question_table.cpp` e `.hpp`, `script/CMakeLists.txt`,
  `tests/CMakeLists.txt`.

## Test richiesti

- `dxf_compare_test.cpp`, con DXF scritti a mano: oggetti uguali (`same`); un
  numero fuori e dentro 1e-9; un handle `1A` e `1a`; un gruppo in più, in meno,
  in un altro ordine; N1 con una spline appena dentro e appena fuori la fascia,
  con e senza punti di passaggio; N2; `$HANDSEED` diverso; `$LASTSAVEDBY`
  vuoto e no; un oggetto non nel DWG, uno solo nel DWG, un dizionario con una
  voce verso ognuno dei due; un `CELLSTYLEMAP` con handle diversi; un grezzo;
  un oggetto fuori ordine; `types=` con un tipo e con `HEADER`.
- `dwg_questions_test.cpp`: le definizioni e `recode` con `readDwg` ancora
  `NotImplemented` (l'errore del file); `open-error` di una fonte senza
  estensione che comincia con `AC1032`; `versions` sui gruppi di due DXF a
  mano con un dizionario d'estensione dall'handle diverso.

## Fatto quando

- Le domande rispondono come sopra nei test; `domande.md` le descrive; la CI è
  verde.
