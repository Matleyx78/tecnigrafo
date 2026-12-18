# [0.8.3-PT4] `script`: i DWG nelle domande (`twin`, `versions`, `recode`, `raw`)

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** impegnativa
- **Agente:** claude
- **Modello e impegno:** forte; impegno alto
- **Riferimenti:** non servono: strumento di verifica, che nessun RT può
  provare prima di esistere; test di unità con DXF scritti a mano
- **Dipende da:** PT1 (revisione delle interfacce), PT3 (`readDwg`,
  `recodeDwg`, `DwgSource`), PT33 (l'annuncio delle domande e della
  definizione, che qui diventano vere)
- **Modulo:** `script` (più `docs/verifica/domande.md`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti
  4 e 16; [ADR 0018](../../adr/0018-conservazione-dati-non-gestiti.md), punto
  6; [docs/verifica/domande.md](../../verifica/domande.md), «File»;
  `script/src/file_questions.cpp` (`askAboutDrawing`, `FileDrawing`, la
  domanda `roundtrip`), `script/src/question_table.cpp`,
  `script/src/report.cpp` (le righe del rapporto, per `versions`);
  `io/include/tg/io/dxf_groups.hpp`; [dxf-di-prova.md](dxf-di-prova.md), «Da
  sapere»; la scheda [PT3](PT3-bit-nel-documento.md)

## Perché

Ogni criterio di lettura della tappa si verifica qui: il nostro DWG → DXF
contro il gemello di AutoCAD, per handle, e lo stesso disegno nelle tre
versioni. I riferimenti dei pacchetti di tipi chiedono `same` o i soli
conteggi degli oggetti esclusi, quindi il peso sta tutto nelle regole del
confronto, che sono scritte qui sotto.

## File

- `script/src/dwg_questions.cpp` e `script/src/dwg_questions.hpp` (nuovi): le
  domande; `script/src/dxf_compare.cpp` e `.hpp` (nuovi): il confronto per
  handle
- `script/src/file_questions.cpp` (le definizioni `DWG`, `open-error` sui DWG,
  `roundtrip` di un disegno DWG)
- `script/src/report.cpp` (solo per dare a `versions` le righe delle sezioni
  del disegno di un documento qualunque, senza cambiare il rapporto)
- `script/src/question_table.cpp`, `script/src/question_table.hpp` (file
  comune: le righe annunciate da PT33 ricevono la funzione),
  `script/CMakeLists.txt` (file comune)
- `docs/verifica/domande.md` («File»: le regole del confronto, sotto il testo
  di PT33; la riga degli annunci dice che restano annunciate solo `twin` e
  `raw` senza `types=`, fino a PT30)
- `tests/script/dwg_questions_test.cpp`, `tests/script/dxf_compare_test.cpp`
  (nuovi), `tests/CMakeLists.txt` (file comune)
- `tests/script/file_test.cpp` (`FileQuestions.OpenError`: un `.dwg` non è più
  un'estensione rifiutata, punto 2)

## Cosa fare

1. **Definizioni.** `D = DWG source=<nome>` e `D = DWG file=<nome>` leggono con
   `io::readDwg`, con le regole dei nomi di `DXF`. Un disegno `DWG` è un
   `FileDrawing` come gli altri: tutte le domande sui disegni (`version`,
   `units`, `count`, `unhandled`, `entity`, `generated`, `layers`…) valgono
   anche lì. Finché `readDwg` risponde `NotImplemented` (PT3) la definizione
   ferma il file con "not implemented yet" (`ParseError` con `notImplemented`
   vero, quindi la frontiera del controllo anticipato), come prima di P10
   della 0.5. Le definizioni e le domande le ha già **annunciate** PT33, e i
   casi dei RT che le usano sono già scritti e in attesa; qui diventano vere,
   e le risposte sui DWG veri arrivano con il lettore completo di PT10. Le domande dell'oracolo su un disegno `DWG`
   (`count`, `unhandled`, `entity`, `layers`…) si rispondono dal documento,
   come per un DXF: nessuna domanda nuova serve per loro.
2. **`open-error`** legge un `.dwg` con `io::readDwg`; un file di
   `sorgenti.json`, che non ha estensione, è un DWG se `io::looksLikeDwg` lo
   dice, altrimenti un DXF. Un `.dwg` non è più un'estensione rifiutata: un
   file che non c'è risponde come per un DXF (`does not exist`), uno che c'è
   con l'errore di `readDwg` (fino a PT10 quello di `NotImplemented`).
   `FileQuestions.OpenError` in `tests/script/file_test.cpp` si aggiorna così.
3. **`roundtrip D`** su un disegno `DWG`: `error: writing DWG files is not
   implemented yet` (arriva con la 0.8.4).
4. **`twin <D> <T> [types=<TIPO>,<TIPO>…]`**: `D` è un disegno `DWG`, `T` un
   `DXF` (il gemello). Si scrive `D` in DXF con `io::writeDxf` nella sua
   versione, si leggono i gruppi dei due file con `io::readGroups` e si
   confrontano **oggetto per oggetto**, per handle salvo le mappe solo DXF:
   - **Oggetti:** ogni oggetto con un handle (gruppo 5, o 105 per un
     `DIMSTYLE`) delle sezioni `TABLES`, `BLOCKS`, `ENTITIES` e `OBJECTS`, con
     il tipo del gruppo 0 (`TABLE` per gli oggetti di controllo delle
     tabelle). `HEADER` (per nome di variabile) e `CLASSES` (per nome DXF della
     classe, gruppo 1) sono due pseudo-tipi. Abbinare e classificare su
     entrambi i file interi, incluse le destinazioni dei riferimenti.
     `types=` limita solo confronti, ordine ed esiti riportati (per una
     coppia basta uno dei due tipi selezionato). **Senza `types=`** (tutti gli
     oggetti) la domanda resta annunciata: risponde "not implemented yet"
     (`ArgumentError` con il segno del non realizzato), e la realizza PT30,
     a tipi finiti: è la prova d'insieme dei casi finali (RT30), che così
     restano in attesa fino al loro lavoro.
   - **Identità prima degli handle.** Riservare su ciascun lato i
     `CELLSTYLEMAP` fuori dalla mappa DWG. Abbinarli uno a uno per
     proprietario (330) e nome della voce che li indica nel suo dizionario
     (3 seguito da 350 o 360). Verificare che la voce punti proprio alla
     mappa di quel proprietario. Usare la corrispondenza anche per il 5,
     per ogni riferimento e per l'ordine: si confronta l'identità della
     destinazione anche quando i numeri coincidono. Una mappa senza coppia
     resta al caso 4 o 6, mai al caso 1 per coincidenza numerica. Abbinare
     gli altri oggetti per handle.
   - **Gruppi:** prima verificare il tipo del gruppo 0 e la sezione, poi
     i gruppi in ordine, codice per codice, dopo lo 0; le stringhe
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
   - **Esiti di un oggetto, uno solo per oggetto.** Ogni oggetto dei due file
     cade in **uno** di questi casi, nell'ordine in cui sono scritti, e
     nessuno in due:
     1. abbinato nei due file: si **confronta** (`different` se tipo,
        sezione o gruppi non tornano);
     2. solo in `T`, con l'handle nella mappa degli handle del DWG
        (`raw().dwg->find()` non vuoto) e `DwgObject::decoded` falso:
        **grezzo** (`raw`, contato);
     3. solo in `T`, con l'handle nella mappa e decodificato: **mancante**
        (`missing`, un difetto);
     4. solo in `T`, con l'handle fuori dalla mappa: **non nel DWG**
        (`not-in-dwg`, contato: un oggetto di round-trip, ADR 0062, punto 4);
     5. solo nel nostro DXF, con l'handle nella mappa: **solo nel DWG**
        (`dwg-only`, contato: un oggetto che il DXF di AutoCAD rinumera o non
        scrive);
     6. solo nel nostro DXF, con l'handle fuori dalla mappa: un oggetto creato
        nel DXF (dal seme, PT10, punto 5) **in più** (`extra`, un difetto).

     **Riferimenti esclusi.** Prima del confronto togliere da ciascun lato
     solo i 330, 340, 350 e 360 diretti a oggetti dei casi 4 e 5, anche
     fuori da `types=`. In un `DICTIONARY` togliere la coppia 3/350 o 3/360
     per intero. Se così si svuota un involucro 102 (`{ACAD_XDICTIONARY`
     o `{ACAD_REACTORS`), togliere anche apertura e chiusura. Conservare
     ogni altro gruppo nell'ordine, inclusi gli altri reattori e gli
     involucri già vuoti. Una destinazione abbinata fuori filtro resta
     confrontabile. Non escludere un riferimento solo perché non risolto.
   - **Ordine:** in ogni sezione, l'ordine degli oggetti confrontati dev'essere
     lo stesso (ADR 0062, punto 4). Confrontare le coppie nella stessa
     sezione, senza ripetere una differenza di sezione come errore d'ordine.
   - **Risposta:** un elenco separato da `; ` di:
     `different <handle> <TIPO> <codice>` (il primo scarto della coppia,
     con handle e tipo di `T`: `0` per il tipo, `section` per la sezione,
     altrimenti il primo gruppo diverso; per
     `HEADER` `different HEADER <$NOME>`, per `CLASSES` `different CLASSES
     <nome>`), `missing <handle> <TIPO>` (caso 3), `extra <handle> <TIPO>`
     (caso 6), `order <SEZIONE> <handle>` (il primo fuori posto), e i
     conteggi `raw <TIPO> <n>` (caso 2), `not-in-dwg <TIPO> <n>` (caso 4),
     `dwg-only <TIPO> <n>` (caso 5), per i tipi che ne hanno. I conteggi
     **non** accompagnano `same`: `same` è la risposta solo quando l'elenco è
     vuoto, e un confronto senza differenze con oggetti esclusi risponde
     con i soli conteggi (`not-in-dwg XRECORD 1`). L'elenco si confronta in
     qualunque ordine.
5. **`versions <A> <B>`**: due disegni `DWG` dello stesso disegno in due
   versioni danno **lo stesso documento** (criterio di chiusura; ADR 0062,
   punto 16: «sugli oggetti del disegno, non su tutti gli handle»). Non si
   confrontano i gruppi DXF, che cambiano con la versione anche quando il
   disegno è lo stesso (nei gemelli il `348 0` dei `LAYER` del 2018 che il
   2010 non ha, gli XDATA, il 70 dei dati ACIS, i dati binari 310 delle
   tabelle e delle quote), ma ciò che Tecnigrafo ha letto, nella forma del
   [rapporto](../../verifica/rapporto.md): le righe di `layers:`,
   `linetypes:`, `text styles:`, `dimension styles:`, `blocks:` e le entità
   (gestite nel formato del rapporto, non gestite e grezze come `unhandled
   <TIPO>`), scritte per i due documenti con le funzioni di `report.cpp`
   (anche quando sono uguali a una sessione nuova). Le righe dei record e dei
   blocchi si abbinano per nome, le entità per handle; i numeri con le
   tolleranze in vigore. Risposta: `same`, oppure un elenco separato da `; `
   di `different <SEZIONE> <chiave>`, `only-a <SEZIONE> <chiave>`, `only-b
   <SEZIONE> <chiave>`, con `<SEZIONE>` il titolo della riga del rapporto
   senza i due punti (`layers`, `blocks`, `entities`…) e `<chiave>` il nome
   tra virgolette o l'handle. Il valore atteso è `same`; una differenza si
   dichiara solo se i dati dei due DWG la portano davvero, e si controlla sui
   gemelli senza Tecnigrafo (l'oracolo risponde diversamente a `entity`,
   `layers` o `linetypes` sui due gemelli; per stili e blocchi le righe dei due
   gemelli, `rapporto.md`), salvo i gruppi che il documento non prende dal
   DXF di AutoCAD: i punti di controllo e i nodi delle spline per punti di
   passaggio, che Tecnigrafo calcola dagli stessi dati nelle due versioni
   (la `A7` di `dwg-spline`, eccezione dichiarata, PT24) anche dove i gemelli
   delle due versioni sono diversi. I punti di controllo e i nodi calcolati si
   confrontano entro la fascia di N1. **Differenze dichiarate:** dove i due
   DWG tengono dati diversi, i documenti sono diversi e la risposta lo dice;
   la scheda del tipo lo scrive con la fonte. Il caso noto è `dwg-spline` fra
   2018 e 2010 (PT24): `8C`, `8D` e `91` nel DWG 2010 hanno i punti di
   controllo e l'XDATA, non i punti di passaggio, che il documento del 2018
   tiene (e il rapporto scrive come `fit`).
6. **`recode <D> [types=…]`**: `io::recodeDwg` sui byte del file di `D`.
   Risposta: `same`, o `different <handle> <TIPO> <flusso> <bit>` per ogni
   oggetto.
7. **`raw <D> [types=…]`**: `report.raw` di `readDwg`, `<TIPO> <n>` separati da
   `; `, o `none`. Senza `types=`, come `twin`: annunciata fino a PT30.
8. Le righe nuove di [domande.md](../../verifica/domande.md), «File», con un
   esempio, e la tabella degli errori (un `twin` con `T` che non è un DXF, con
   `D` che non è un DWG: errore del file di domande).

## Regole della tappa che valgono qui

- Il confronto non legge mai LibreDWG e non usa Tecnigrafo come riferimento:
  il gemello è il riferimento (DECISIONI.md, 2026-12-02).
- File comuni: `script/src/question_table.cpp` e `.hpp`, `script/CMakeLists.txt`,
  `tests/CMakeLists.txt`.

## Test richiesti

- Due `CELLSTYLEMAP` come in `dwg-stile-tabella-base-2018`: in `T` la
  `161` del dizionario `99` e la `160` del `97`. Scambiare i due numeri
  nel nostro DXF, riferimenti inclusi, a parità di voci, contenuto e ordine:
  `same`. Invertire invece l'ordine delle mappe dà `order OBJECTS` con
  l'handle atteso in `T`. Una voce che indica la mappa dell'altro proprietario
  fallisce anche con `types=DICTIONARY`. A parità di gruppi dopo lo 0, per
  una `LINE 20` di `T` cambiata in `ARC` vale `different 20 LINE 0`, spostata
  da `ENTITIES` a `BLOCKS` vale `different 20 LINE section`.
- `dwg-vuoto-2010` ridotto al caso di PT22: 360 di `6B` verso dizionari
  esclusi fuori filtro e, per `LAYOUT 73`, solo da un lato
  `102 {ACAD_XDICTIONARY / 360 / 102 }`: `same` sui tipi dei due oggetti.
  Ripetere dai due lati e per entrambe le coppie di dizionario. Con un
  reattore escluso e uno valido, cambiare il secondo dà una differenza
  sul 330. Nel caso senza differenze, includendo i tipi delle destinazioni
  escluse nel filtro, solo i conteggi, una volta.
- `dwg-vuoto-2018`, `types=DICTIONARY`: voce 3/360 di `95` verso
  `CELLSTYLEMAP 159` nel gemello. `same` sia prima di PT23 (mappa del
  caso 4, voce esclusa), sia dopo (mappa abbinata, voce confrontata).
  Dopo PT23 cambiare il riferimento deve far fallire il confronto.
- `dxf_compare_test.cpp`, con DXF scritti a mano: oggetti uguali (`same`); un
  numero fuori e dentro 1e-9; un handle `1A` e `1a`; un gruppo in più, in meno,
  in un altro ordine; N1 con una spline appena dentro e appena fuori la fascia,
  con e senza punti di passaggio; N2; `$HANDSEED` diverso; `$LASTSAVEDBY`
  vuoto e no; un oggetto non nel DWG, uno solo nel DWG, un dizionario con una
  voce verso ognuno dei due; un `CELLSTYLEMAP` con handle diversi; un grezzo;
  un oggetto fuori ordine; `types=` con un tipo e con `HEADER`.
- Gli esiti disgiunti: un oggetto per ognuno dei sei casi del punto 4, e la
  risposta che ne nomina ognuno una volta sola (un oggetto scritto, nella
  mappa e assente da `T` è `dwg-only` e **non** `extra`; un oggetto creato dal
  seme senza abbinamento è `extra`); un confronto senza differenze con un
  oggetto non nel DWG risponde `not-in-dwg <TIPO> 1`, senza `same`.
- `dwg_questions_test.cpp`: le definizioni e `recode` con `readDwg` ancora
  `NotImplemented` (l'errore del file; PT10 li porta al lettore vero);
  `open-error` di una fonte senza estensione che comincia con `AC1032`, e di
  un `.dwg` che non c'è.
- `versions` su due documenti costruiti nel test: uguali con gruppi grezzi
  diversi (un `LAYER` con `348 0` nei gruppi conservati e uno senza; XDATA
  diversi): `same`; un'entità con un punto diverso: `different entities
  <handle>`; un layer di colore diverso: `different layers "<nome>"`; un
  blocco solo in uno: `only-a blocks "<nome>"`; un'entità grezza solo in uno:
  `only-b entities <handle>`.
- `FileQuestions.OpenError` aggiornato (punto 2).
- `twin` e `raw` senza `types=`: "not implemented yet", frontiera del
  controllo anticipato; con `types=` rispondono.

## Fatto quando

- Le domande rispondono come sopra nei test; `domande.md` le descrive; la CI è
  verde.
