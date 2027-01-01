# ADR 0017: Modulo `io` e lettura e scrittura del DXF

- **Stato:** Accettato (2026-10-22)
- **Data:** 2026-10-22
- **Richiamo:** 2026-12-14 — il DWG sta in `io` (`io/src/dwg/`,
  `readDwg` e `writeDwg`), con gli stessi errori e limiti dei punti 6 e 7:
  [ADR 0062](0062-dwg-lettura-e-scrittura.md), punti 1 e 15
- **Precisazione:** 2027-01-01 — punti 2 e 3, alternative e conseguenze: ogni salvataggio in
  DXF e in `.cadx` resta nella versione letta, niente più conversione a 2018; un disegno con
  una code page non gestita si salva solo sul suo file; `ANSI_1251` è gestita (decisioni del
  responsabile, #1443; [F15](../tappe/fuori-tappa/F15-salvare-nella-versione-letta.md))

## Contesto

La tappa 0.5 apre e salva i disegni: formato nativo `.cadx` e DXF ASCII
(scheda della [tappa 0.5](../tappe/0.5-file-e-dxf.md)). L'ADR 0006 ha fissato
il modello dati (quello del DXF) e la struttura di `.cadx`; restano da decidere
dove sta il codice, quali versioni del DXF si leggono e si scrivono, come si
tratta la codifica dei caratteri, come si segnalano gli errori e come ci si
difende dai file costruiti apposta per far cadere il programma.

Vincoli:

- `core`, `render`, `edit` e `cmd` restano senza Qt e senza librerie esterne
  (ADR 0001); la modalità di controllo deve poter aprire e salvare file al
  livello 1, senza Qt (ADR 0011).
- Le eccezioni non attraversano i confini tra moduli (CODING_STYLE.md).
- Il DXF arriva da chiunque: è il primo punto in cui Tecnigrafo legge dati che
  non ha scritto (ADR 0016).
- Il lettore e lo scrittore si scrivono nel progetto, dalla specifica pubblica
  di Autodesk (scheda della tappa 0.5).

## Decisione

### 1. Il modulo

- Nuovo modulo **`io`** (`tg::io`), che dipende solo da `core`. Gli strati
  diventano:

  ```
  core <- render <- app
  core <- edit <- cmd <- app
  core <- io   <- cmd
                  cmd <- script
  ```

- `io` legge e scrive DXF e `.cadx` da e verso un `core::Document`; non sa
  niente di finestre, comandi o annullamento. Le finestre di dialogo stanno in
  `app`, i comandi in `cmd` (ADR 0021).
- `io` non usa Qt. L'unica libreria esterna ammessa è quella dell'ADR 0019, per
  i soli archivi ZIP.
- Interfaccia pubblica (i nomi esatti li fissa la scheda del pacchetto):

  ```cpp
  struct ReadResult  { core::Document document; ReadReport report; };
  Result<ReadResult> readDxf(std::string_view bytes);
  Result<std::string> writeDxf(const core::Document&, DxfVersion);
  ```

  dove `Result<T>` contiene il valore oppure un `io::Error`, e `ReadReport`
  dice cosa non è gestito (numero di entità non gestite per tipo, conversioni
  fatte). I byte si leggono e si scrivono attraverso `io::FileAccess` (ADR
  0021), non con percorsi aperti da `io`.

### 2. Versioni

- **Si leggono** i DXF ASCII da AutoCAD 2000 (`AC1015`) ad AutoCAD 2018
  (`AC1032`). Un DXF binario, una versione precedente (R12, `AC1009`, e prima)
  o sconosciuta dà un errore che nomina la versione trovata.
- **Si scrive**:
  - con `SAVE`, `QSAVE` e `SAVEAS`, anche con un altro nome, e dentro un `.cadx`
    (ADR 0006, punto 3), nella **versione letta**, da un DXF, da un `.cadx` o da un
    DWG: è il modo sicuro perché ciò che Tecnigrafo non capisce resti valido per chi
    lo ha scritto;
  - un disegno prima di `AC1021` con una code page non gestita (punto 3) **solo sul
    file da cui viene**, con `QSAVE` o con `SAVE` sullo stesso nome: `SAVEAS`, `SAVE`
    in un altro file e il `.cadx` danno un errore e non scrivono niente, perché il suo
    testo è letto con la code page sbagliata;
  - per i disegni nuovi, in **R2018** (`AC1032`);
  - `writeDxf` sa ancora scrivere in una versione più nuova di quella letta, ma
    nessun comando lo usa: cambia solo l'intestazione, la codifica e i gruppi che
    scrive il modello, e AutoCAD scarta il file per i dati non gestiti che restano
    nella forma vecchia.
- Le cinque entità della tappa (`LINE`, `CIRCLE`, `ARC`, `LWPOLYLINE`, `TEXT`)
  hanno gli stessi gruppi in tutte queste versioni: lo scrittore cambia solo
  intestazione e codifica.
- Un disegno nuovo nasce da uno **scheletro R2018** minimo e valido (tabelle,
  blocchi `*Model_Space` e `*Paper_Space`, dizionari e layout obbligatori),
  scritto da noi e incluso in `io`. La sua validità si controlla con `ezdxf
  audit` in CI (ADR 0020) e a mano in due CAD alla chiusura della tappa.

### 3. Codifica dei caratteri

- Da `AC1021` (AutoCAD 2007) il file è in UTF-8.
- Prima di `AC1021` il testo è nella code page di `$DWGCODEPAGE`, scritta in
  maiuscolo o in minuscolo. Si leggono `ANSI_1252`, `ANSI_1250` e `ANSI_1251`, e le
  sequenze `\U+XXXX` (un carattere Unicode qualunque). Una code page non gestita dà
  un avviso nel rapporto di lettura e si legge come `ANSI_1252`, mai in silenzio.
- In memoria il testo è sempre UTF-8. Si scrive in UTF-8 da `AC1021`; nelle
  versioni precedenti nella code page del file, con `\U+XXXX` per i caratteri
  che non ci stanno.

### 4. Numeri

- Si leggono con il punto come separatore decimale, indipendentemente dalla
  lingua del sistema. Un numero non valido, infinito o `NaN` è un errore del
  file.
- Si scrivono con la **rappresentazione più breve che, riletta, dà lo stesso
  valore** (come il rapporto della modalità di controllo, ADR 0011, punto 5).
- Gli angoli sono in gradi nel DXF e in radianti nel modello (ADR 0012): un
  angolo letto e riscritto può differire nell'ultima cifra. Per questo le
  entità gestite si confrontano entro una tolleranza (ADR 0018, punto 6); i
  dati non gestiti si riscrivono invece carattere per carattere.

### 5. Handle e identificativi

- L'handle DXF (gruppo 5, esadecimale) diventa l'`EntityId` (ADR 0006,
  punto 1). Il documento continua la numerazione da `$HANDSEED`, o
  dall'handle più alto più uno se è maggiore, e lo scrittore aggiorna
  `$HANDSEED`.
- Un'entità senza handle ne riceve uno nuovo; un handle doppio dà un errore
  del file. Entrambi i casi si contano nel rapporto di lettura.
- Gli handle delle tabelle, dei blocchi e degli oggetti stanno nello stesso
  spazio: il documento li registra perché un'entità nuova non ne riusi uno.

### 6. Errori

- Gli errori sono **valori** (`io::Error`: tipo, numero di riga del file,
  messaggio in inglese che dice cosa si aspettava e cosa ha trovato); dentro
  `io` le eccezioni non si usano per i dati del file e nessuna esce dal modulo.
- Un file danneggiato produce sempre un errore, mai un crash né un documento a
  metà: o si apre tutto, o non si apre niente.

### 7. Limiti di sicurezza

- Una riga più lunga di 64 KiB, un codice di gruppo fuori dall'intervallo del
  DXF o una sezione non chiusa sono errori del file.
- Il lettore non fa ricorsione sui dati del file e non riserva memoria in base
  a un numero letto dal file (per esempio il numero di vertici, gruppo 90),
  ma solo in base ai dati che arrivano davvero.
- Il lettore ha un bersaglio di fuzzing in CI (ADR 0020).

## Alternative considerate

- **Libreria esterna per il DXF** (libdxfrw, dxflib): esclusa dalla scheda;
  sono pensate per il loro modello, non conservano ciò che non capiscono e ci
  legherebbero alla loro licenza e ai loro errori.
- **Lettura e scrittura in `core`:** `core` diventerebbe enorme e ogni modifica
  al formato toccherebbe il modello.
- **Sempre R2018 anche con `SAVE`:** un file R2000 aggiornato d'ufficio può non
  aprirsi più nel programma che lo ha prodotto, e i dati non gestiti di una
  versione precedente potrebbero non essere validi in R2018. Fino alla 0.8.3 era
  scelto per `SAVEAS` e per `.cadx`, e AutoCAD 2021 scartava quei file (#1443).
- **Conversione completa a R2018** (2027-01-01): scartata, perché ha molti punti da
  sistemare per ogni versione di partenza (variabili dell'intestazione, classi,
  stili di visualizzazione).
- **Scrivere tutte le versioni da R2000 in poi a scelta (`SAVEAS` con
  formato):** più lavoro e più casi da verificare; si potrà aggiungere dopo.
- **Errori con eccezioni:** il lettore è il codice più esposto ai file
  malevoli; un percorso di errore esplicito si prova meglio e non salta i
  limiti.

## Conseguenze

- Nasce il modulo `io`, da aggiungere in `docs/ARCHITETTURA.md` e al
  `CMakeLists.txt` principale; `cmd` dipende da `io`.
- Lo scheletro R2018 dei disegni nuovi è un file nostro da mantenere: va
  controllato con ezdxf e con altri CAD.
- Un `.cadx` può contenere un DXF dalla 2000 alla 2018, quindi anche un
  `drawing.dxf` che non è in UTF-8 (punto 3).
- I `.cadx` e i DXF già convertiti male a R2018 non si riparano: si riparte dal
  file originale.
- Le code page oltre `ANSI_1252`, `ANSI_1250` e `ANSI_1251` si aggiungono quando
  servono, con lo stesso schema.
