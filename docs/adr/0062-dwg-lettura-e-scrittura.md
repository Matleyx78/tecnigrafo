# ADR 0062: DWG: lettura e scrittura

- **Stato:** Accettato (2026-12-31)
- **Data:** 2026-12-14
- **Corretto:** 2026-12-16 — punto 4, nomi illeggibili ed entità solo nei bit
  ([DECISIONI.md](../DECISIONI.md), #1211)
- **Corretto:** 2026-12-31 — con il codice della 0.8.3 e le sonde in AutoCAD della
  0.8.4: contesto, punto 5; punti 3, 4, 8, 9, 10, 14, 16 e 17; rischi
  ([DECISIONI.md](../DECISIONI.md), 2026-12-31)
- **Corretto:** 2027-01-01 — punto 10, forma semplice dei testi in DWG 2010
  e 2013 ([DECISIONI.md](../DECISIONI.md), #1411)
- **Corretto:** 2027-01-02 — punto 10, entità cancellate nel DXF e nel `.cadx` di un
  disegno letto da un DWG ([DECISIONI.md](../DECISIONI.md), #1415)
- **Completa:** [ADR 0006](0006-modello-dati-dwg-e-formato-cadx.md), punto 4
  (il DWG), e [ADR 0017](0017-modulo-io-e-dxf.md) (il modulo `io`)

## Contesto

Tecnigrafo deve aprire e salvare i DWG 2010, 2013 e 2018 (AC1024, AC1027,
AC1032) per sostituire AutoCAD: lettura nella [0.8.3](../tappe/0.8.3-dwg-lettura.md),
scrittura nella [0.8.4](../tappe/0.8.4-dwg-scrittura.md)
([#1075](https://github.com/Matleyx78/tecnigrafo/issues/1075);
[DECISIONI.md](../DECISIONI.md), 2026-11-29, «DWG nelle 0.8.x»). Il DWG non
ha una specifica di Autodesk. Ci sono due librerie libere: ACadSharp (C#,
MIT), di cui la [#634](https://github.com/Matleyx78/tecnigrafo/issues/634)
aveva deciso il port, e LibreDWG (C, GPL-3.0-or-later).

L'analisi in `Matleyx78/dwg-analisi`
([#1082](https://github.com/Matleyx78/tecnigrafo/issues/1082); documento
[`docs/analisi.md`](https://github.com/Matleyx78/dwg-analisi/blob/e8a419e/docs/analisi.md)
al commit `e8a419e`) le ha provate sui DWG di prova di
`Matleyx78/dxf-test-file` (cartella `dwg/`, commit `7cd064d`;
[guida](../tappe/0.8.3/dxf-di-prova.md)), in lettura, in scrittura e con
AutoCAD LT 2026. Questo ADR nasce dalla sua bozza
([`docs/bozza-adr-dwg.md`](https://github.com/Matleyx78/dwg-analisi/blob/e8a419e/docs/bozza-adr-dwg.md))
e dalle decisioni del responsabile nella #1075 ([DECISIONI.md](../DECISIONI.md),
2026-11-29, 2026-12-02 e 2026-12-14). I fatti che lo decidono:

1. **Lettura.** ACadSharp, dove decodifica, è preciso (20 dei 22 tipi gestiti
   da Tecnigrafo nel 2018), ma non conosce 6 tipi e ne scarta 8 già in
   lettura. LibreDWG decodifica quasi tutto, ma sbaglia 9 dei 22 tipi gestiti
   (colore vero dei `LAYER`, `MTEXT`, `DIMSTYLE`, `VPORT`…). Il riferimento è
   il DXF gemello di AutoCAD (analisi, § 2).
2. **Scrittura da DWG.** AutoCAD accetta 48 DWG su 52 riscritti da LibreDWG,
   quasi alla lettera, e 46 su 52 di ACadSharp, che però perde ciò che non
   conosce e cambia campi che legge bene: lettore e scrittore sono due
   descrizioni dello stesso tipo, e divergono. LibreDWG, che ne ha una sola,
   riscrive ciò che legge. Il contenitore di ACadSharp regge il file da
   100.000 linee; LibreDWG lo rompe (§§ 3–5).
3. **Scrittura da DXF**, il caso di Tecnigrafo: all'inizio nessuno dei 104
   file passa. Con il segnaposto dello stile di stampa, la `TABLESTYLE` e i
   `VISUALSTYLE` scritti dai dati veri, i grezzi omessi con i loro riferimenti
   e il `LEADER` corretto, i 48 disegni provati passano tutti (§ 8).
4. **AutoCAD** rifiuta un file per un solo oggetto codificato male o per un
   riferimento a un handle che manca; tollera le versioni delle classi a 0 e
   i reattori verso oggetti scartati; accetta un valore sbagliato se è
   codificato bene. Il recupero ripara e dice quale oggetto era rotto (§§ 4,
   8, 9.4).
5. **Il DXF non è il DWG.** `CELLSTYLEMAP` esiste solo nel DXF: AutoCAD lo ricava
   dai dati del DWG. `TABLECONTENT` e `TABLEGEOMETRY` ci sono in tutti e due, ma
   con handle diversi. Nei DXF 2010 e
   2013 ci sono oggetti di round-trip che il DWG non ha con quegli handle. Il
   DWG ha campi e variabili d'intestazione che il DXF non porta. E il DXF
   porta valori che AutoCAD calcola: dal 2013 il DWG di una spline per punti
   di passaggio ha solo i dati di adattamento e il DXF i punti di controllo;
   la spline chiusa per vertici il DWG la tiene compatta e il DXF in un'altra
   forma; i codici vecchi di `TABLESTYLE` vengono dai suoi stili di cella
   (§ 9).

## Decisione

### 1. Dove

Il codec sta in `io`, nella cartella `io/src/dwg/`, con `readDwg` (0.8.3) e
`writeDwg` (0.8.4) accanto a `readDxf` e `writeDxf`; l'interfaccia pubblica è
`tg/io/dwg.hpp`. Nessun modulo nuovo e nessuna dipendenza del programma:
LibreDWG resta un programma separato, solo nella CI Linux (punto 16). Il
calcolo dei punti di controllo delle spline passa da `core`
(`fittedSpline`, che usa `spline_fit` di solid-space): `io` dipende già da
`core` ([ADR 0041](0041-documenti-e-ambienti.md), punto 10).

### 2. Codec ibrido

- **Portati da ACadSharp** (MIT): flusso di bit, contenitore R2004
  (intestazione cifrata, mappe di pagine e sezioni, LZ77 nei due versi, CRC e
  checksum), classi, mappa degli handle e cornice degli oggetti. Sono la parte
  che AutoCAD ha accettato in tutte e tre le versioni, file grande compreso.
- **Scritti da noi, con una descrizione unica per tipo** (punto 3): i tipi e le
  variabili d'intestazione. I campi vengono dal lettore di ACadSharp e da
  `dwg.spec`, `dwg2.spec` e `header_variables.spec` di LibreDWG, incrociati e
  verificati sui gemelli di AutoCAD. Dove nessuna delle due è giusta si usa il
  metodo dei buchi della #1075 (coppie DWG/DXF da ricetta, un parametro alla
  volta, confronto dei bit), come per `TABLESTYLE` (analisi, § 9.3). Lo
  scrittore di ACadSharp non si porta (2026-12-02).
- **LibreDWG è una fonte di campi, non di codice da tradurre** (D5, A): le sue
  letture sbagliate (`LAYER`, `MTEXT`, `VPORT`, `DIMSTYLE`, il calcolo dei
  punti di controllo delle spline, la sottoclasse dei vertici delle
  `3DMESH`, la direzione di `TABLESTYLE`) non si copiano.

### 3. Descrizione unica

Ogni tipo si descrive una volta sola, in C++ senza macro: un modello di
funzione sui campi del tipo, istanziato con quattro adattatori: uno che legge i
bit, uno che li scrive, uno che elenca i gruppi DXF e, dalla 0.8.4, uno che dai
gruppi DXF riempie i campi. Ogni campo dice la sua
codifica nel DWG, le versioni in cui c'è, il flusso (dati, stringhe, handle) e
il codice di gruppo DXF, se ne ha uno. Lettore e scrittore non possono
divergere, perché sono la stessa funzione. Dove AutoCAD scrive il DXF in un
ordine diverso da quello dei bit, la descrizione dichiara l'ordine dei gruppi;
dove il DXF porta valori che il DWG non ha, la descrizione dichiara il calcolo
(punto 4). L'interfaccia la progetta la scheda
[PT9](../tappe/0.8.3/PT9-descrizione-unica.md) della 0.8.3.

**Dai gruppi ai campi** (0.8.4). Un gruppo copiato torna da solo nel suo campo; un
gruppo calcolato ha la sua inversa, scritta accanto alla descrizione del tipo. Un
gruppo che dice lo stesso valore non tocca il campo, che tiene i suoi bit. La prova
è in CI, senza AutoCAD: un oggetto ricostruito dai soli gruppi dà gli stessi gruppi
(domanda `rebuild`). La progetta la scheda
[PT5](../tappe/0.8.4/PT5-quarto-adattatore.md) della 0.8.4.

### 4. Rappresentazione intermedia: gruppi DXF e bit originali

- Un DWG letto diventa la sequenza di gruppi del suo DXF, **nell'ordine di
  AutoCAD** (sezioni, tabelle, record, blocchi, entità, oggetti e gruppi di
  ogni oggetto), e passa dallo stesso assemblatore di `readDxf` (D6, A). I
  confronti si fanno in DXF, per handle.
- Accanto ai gruppi il lettore conserva i **bit originali di ogni oggetto**
  della mappa degli handle, decodificato o no, e i byte delle sezioni che non
  decodifica, legati alla versione letta: stanno nel documento, in
  `core::DwgSource` (scheda [PT3](../tappe/0.8.3/PT3-bit-nel-documento.md)),
  che `core` conserva senza interpretarli, come i gruppi grezzi
  ([ADR 0018](0018-conservazione-dati-non-gestiti.md), punto 1).
- **Valori che AutoCAD calcola per il DXF.** La descrizione li ricava come
  AutoCAD: i punti di controllo e i nodi di una spline per punti di passaggio
  con `fittedSpline` (che usa `spline_fit` di solid-space, ADR 0023 di
  solid-space), la forma del DXF della spline chiusa per vertici, i bit del
  codice 70 (dai campi del 2013, dall'XDATA `ACAD_SPLINE_DATA` del 2010) e la
  normale delle spline piane; i codici vecchi di `TABLESTYLE` e l'oggetto
  `CELLSTYLEMAP` dagli stili di cella (regole di `bench/holes/tablestyle.py`
  di dwg-analisi). Una spline per punti di passaggio porta nel documento anche
  i punti di passaggio (2026-12-14). I valori calcolati si confrontano con il
  gemello entro la fascia delle spline (punto 16), non entro 1e-9; la spline
  con una tolleranza diversa da 0 resta un'eccezione dichiarata (D3 della
  0.8.2).
- **Oggetti che esistono solo nel DXF.** In lettura il lettore li crea come
  li scrive AutoCAD, con un handle nuovo preso dal seme del documento.
  `TABLECONTENT` e `TABLEGEOMETRY`, che il DWG ha, restano grezzi come la loro
  `ACAD_TABLE`. Gli oggetti di round-trip dei DXF 2010 e 2013 non si
  creano. In scrittura (0.8.4) gli oggetti solo del DXF non diventano oggetti
  del DWG: si traducono nella forma del DWG (`CELLSTYLEMAP` negli stili di
  cella di `TABLESTYLE`) o si tolgono, se AutoCAD li ricava da sé.
- **Nomi illeggibili.** Se i gruppi DXF di un oggetto richiedono il nome
  di un record di tabella rimasto grezzo, anche quell'oggetto resta grezzo,
  senza gruppi, con l'avviso di [PT10](../tappe/0.8.3/PT10-read-dwg.md),
  punto 1.3. Per un inserimento basta che resti solo nei bit un attributo
  o il termine perché resti grezza l'intera sequenza. Conta come una sola
  entità anche nell'importazione (punto 10).
- **Entità grezze di `ENTITIES`.** Un'entità grezza dello spazio modello o
  dello spazio carta attivo sta nel documento come entità non
  gestita senza gruppi (tipo, handle, chiave d'ordine), **al suo posto**
  nell'ordine delle entità ([ADR 0018](0018-conservazione-dati-non-gestiti.md),
  punto 2), così la contano `unhandled` e il rapporto di `OPEN`; i suoi dati
  sono solo nei bit. `writeDxf` non la scrive (punto 10). Le entità grezze
  dentro un blocco o un altro layout stanno solo nei bit, e così quelle di cui
  non si sa a chi appartengono. Il documento conserva il legame col layer
  quando leggibile e indica quali definizioni e grafiche di quota contengono
  direttamente entità solo nei bit, per rifiutarne l'esplosione (PT3).

### 5. Flusso di bit nei due versi

Dalla 0.8.3, con i tre flussi di un oggetto (dati, stringhe, handle) e i CRC:
ogni lettura ha la sua scrittura, provata con `read(write(x)) == x` per ogni
codifica.

### 6. Contenitore

Il contenitore del 2004, comune a 2010, 2013 e 2018: intestazione cifrata,
mappa delle pagine e delle sezioni, pagine compresse con l'LZ77 del 2004,
CRC32 e checksum delle pagine. Le sezioni che il lettore non usa (anteprima,
`AcDb:AcDsPrototype_1b` con i dati ACIS dal 2013, le altre) si conservano come
byte.

### 7. Classi e handle

- **Classi solo in coda** (D2): le classi del file restano con il loro numero,
  così i tipi a classe dei grezzi restano validi; una classe nuova va in fondo.
- **Handle stabili** (`EntityId` = handle,
  [ADR 0017](0017-modulo-io-e-dxf.md), punto 5): i bit copiati non si
  correggono, perché i riferimenti relativi dipendono dall'handle dell'oggetto
  stesso.

### 8. Salvataggio nella versione letta (0.8.4)

- Un oggetto **non modificato** si riscrive con i suoi bit originali, che sia
  decodificato o grezzo (D2). Un oggetto decodificato è non modificato quando
  i gruppi che il documento ne dà sono quelli che la descrizione ricava dai
  suoi bit: il confronto si fa al salvataggio, e `edit` non tiene segni di
  modifica.
- Un oggetto **modificato** si ricodifica: i campi che hanno un gruppo DXF
  vengono dal documento, quelli solo-DWG dai suoi bit originali, salvo quelli
  che dipendono dalla geometria. Una spline per punti di passaggio si scrive
  nella forma del DWG 2013 e 2018 con i punti di passaggio che il documento
  tiene, finché tornano con la curva; altrimenti si scrive per vertici di
  controllo, come fa AutoCAD con ogni spline modificata (sonda del 2026-12-31).
- Un oggetto **nuovo** si codifica con i valori predefiniti della descrizione
  per i campi solo-DWG.

### 9. Salvataggio da DXF, da `.cadx` o in un'altra versione (0.8.4)

Tutto si codifica con la descrizione. In più:

- le variabili d'intestazione e i campi solo-DWG hanno valori validi, mai 0 per
  difetto (AutoCAD segnala `UXAREA` e le altre a 0);
- gli oggetti solo del DXF si traducono o si tolgono (punto 4), con lo stile di
  cella `Table` di `TABLESTYLE` ricostruito dai codici 40, 41 e 70; i codici
  280 e 281 (titolo e intestazione soppressi) nel DWG non esistono;
- gli oggetti di round-trip dei DXF 2010 e 2013 non si scrivono;
- le classi hanno le versioni di AutoCAD per la versione scritta;
- un disegno riceve **tutto ciò che AutoCAD mette in ogni disegno** e che gli manca:
  variabili, classi, dizionari e oggetti, con i valori di `dwg-vuoto`, un file di
  prova CC0 fatto con AutoCAD. Ciò che c'è già non si tocca, e niente di ciò che
  nomina un prodotto di Autodesk si copia. L'anteprima è vuota: AutoCAD la accetta.

### 10. Riferimenti e grezzi

- **Riferimenti.** Negli oggetti decodificati il file scritto non ha mai un
  riferimento a un handle che non c'è, salvo i reattori: un oggetto omesso o
  cancellato si toglie anche dal suo proprietario (dizionario, lista delle
  entità, gruppo). È un'eccezione all'[ADR 0018](0018-conservazione-dati-non-gestiti.md),
  punto 4, che nel DXF lascia questi riferimenti: nel DWG AutoCAD rifiuta il
  file (2026-12-02). I bit grezzi non si correggono (D2). Le sonde del
  2026-12-31 distinguono due casi:
  - un grezzo che **punta** a un oggetto cancellato resta com'è: AutoCAD apre il file.
    Per i vincoli (`ACDBASSOC*`) `AUDIT` trova un errore, che ripara, e azzerare il
    riferimento non lo evita;
  - un grezzo che **possiede** un oggetto che manca rende il file illeggibile: lo
    scrittore non lo produce mai, e il salvataggio si ferma con il nome
    dell'oggetto.
- **Grezzi** (D2): gli oggetti non decodificati si conservano come bit e le
  sezioni non decodificate come byte, e si riscrivono solo nella versione
  letta. La cattura è della 0.8.3, l'emissione della 0.8.4.
- **Verso un'altra versione, il DXF o `.cadx`** (D3): prima di salvare
  compare l'avviso dell'[ADR 0006](0006-modello-dati-dwg-e-formato-cadx.md),
  punto 2, con l'elenco per tipo; se l'utente accetta, i grezzi si omettono,
  con la regola dei riferimenti; altrimenti il salvataggio si annulla. Niente
  oggetti proxy. Lo stesso per un tipo senza codificatore da DXF a DWG, e per una
  `TABLESTYLE` il cui `CELLSTYLEMAP` c'è ma non si legge per intero: si scrive dai
  codici vecchi, che ne sono la forma ridotta, se l'utente accetta.
  Finché l'avviso non c'è, un disegno letto da un DWG non si salva
  ([DECISIONI.md](../DECISIONI.md), 2026-12-14, D1).
- **Entità cancellate, verso il DXF o `.cadx`** (#1415). Se il disegno viene da un
  DWG, un'entità decodificata e poi cancellata segue la regola dei riferimenti degli
  oggetti omessi: si toglie dai dizionari e dai gruppi, e con lei spariscono il suo
  dizionario d'estensione, ciò che questo possiede e un gruppo rimasto vuoto. È
  un'altra eccezione all'[ADR 0018](0018-conservazione-dati-non-gestiti.md), punto 4,
  che vale ancora per i disegni letti da un DXF o da un `.cadx`. Ciò che sparisce così
  non compare nell'avviso. Esempio: in `dwg-non-gestiti-2010`, cancellato l'`MTEXT`
  `A2`, sparisce il dizionario `A3` con i due campi che contiene; cancellati anche la
  linea e il cerchio di `NG-GRUPPO`, sparisce il gruppo. Limite: gli altri oggetti non
  si correggono, e `FIELDLIST` può nominare i campi tolti
  ([PT7](../tappe/0.8.4/PT7-avviso-di-perdita.md), punto 7).
- **Testi verso DWG 2010 o 2013** (#1411). Partendo da DXF, `.cadx` o DWG
  2018, l'avviso dell'ADR 0006, punto 2, elenca per tipo anche i testi che
  saranno scritti in forma semplice. Se l'utente accetta, ogni `MTEXT` a
  colonne diventa un solo `MTEXT` senza colonne, con tutto il testo, lo stesso
  punto d'inserimento, la stessa altezza e la larghezza totale delle colonne
  e dei relativi spazi. Ogni `ATTRIB` o `ATTDEF` su più righe diventa un
  attributo su una riga, con lo stesso nome, posizione, altezza e allineamento.
  Il valore è il testo semplice, con i paragrafi uniti da uno spazio. Vale
  anche per gli attributi nelle definizioni dei blocchi. I tipi sono contati
  separatamente dalle omissioni nel campo `basicTexts` di `SaveLosses`.
  [ADR 0046, punto 2](0046-stili-di-testo-e-testo-multiriga.md#2-testo-multiriga).
- **Un DWG importato come blocco** (`-INSERT`): le entità grezze del
  contenuto (lo spazio modello e i blocchi annidati che entrano nel disegno)
  e quelle di cui non si sa a chi appartengono non si possono portare: prima
  di cambiare il disegno una domanda le elenca per tipo, le seconde a parte;
  con *Yes* il blocco entra senza di loro, altrimenti niente cambia
  ([DECISIONI.md](../DECISIONI.md), 2026-12-14, D2 e D2b del piano della
  0.8.3).

### 11. Tipi decodificati

D4, B rivista (2026-12-02), con l'aggiunta A del 2026-12-13:

- gestiti e struttura: i 22 tipi gestiti prima della 0.8.2, la `SPLINE`,
  `DICTIONARY`, `LAYOUT`, gli oggetti di controllo delle tabelle e `UCS`;
- oggetti di ogni disegno fatto dal modello: `XRECORD`, `DICTIONARYVAR`,
  `ACDBDICTIONARYWDFLT`, `ACDBPLACEHOLDER`, `MATERIAL`, `SCALE`,
  `VISUALSTYLE`, `MLEADERSTYLE`, `MLINESTYLE`, `TABLESTYLE`,
  `ACDBDETAILVIEWSTYLE`, `ACDBSECTIONVIEWSTYLE`;
- comuni: `POINT`, `MINSERT`, `POLYLINE` e `VERTEX`, `3DFACE`, `XLINE`,
  `RAY`, `LEADER`, `MULTILEADER`, `MLINE`, `VIEWPORT`, `ARC_DIMENSION`,
  `LARGE_RADIAL_DIMENSION`, `WIPEOUT` e `WIPEOUTVARIABLES`, `DIMASSOC`,
  `GROUP`, `SORTENTSTABLE`, `FIELD` e `FIELDLIST`, testo annotativo.

Gli altri restano grezzi: dati ACIS di `3DSOLID` e `REGION`, cronologia dei
solidi (`ACSH_*`), `ACAD_EVALUATION_GRAPH`, `ACDBASSOCPERSSUBENTMANAGER`,
`ACDBPERSSUBENTMANAGER`, `ACAD_TABLE`, `VIEW`, oggetti delle applicazioni
verticali, proxy e ogni tipo sconosciuto. Il loro elenco, con la fonte di
ciascuno, è la lista di lavoro dei completamenti (`docs/formati/dwg.md`).

### 12. Versioni

Si leggono AC1024, AC1027 e AC1032. Le altre si rifiutano con il messaggio
della #634, in inglese come tutti i messaggi: `DWG version AC1021 is not
supported: save the drawing as DWG 2010 or later, or as DXF` (errore
`Unsupported`). `SAVE` e `QSAVE` di un DWG scrivono nella versione letta,
`SAVEAS` propone il 2018 e lascia scegliere il 2013 o il 2010; il formato dei
disegni nuovi è un'impostazione, con valore iniziale `.cadx` (D9, 0.8.4).

### 13. Determinismo

Stessi dati, stessi byte. Date, GUID e semi sono fissati nei test. Il calcolo
dei valori del DXF (punto 4) usa solo funzioni deterministiche (solid-space,
[ADR 0038](0038-ci-dei-due-progetti.md), punto 4).

### 14. Firma del file

I DWG di Tecnigrafo dicono di essere scritti da Tecnigrafo (AppInfo e simili)
e non imitano mai la firma o l'avviso «TrustedDWG» di Autodesk. La firma non ha il
numero di versione del programma: cambierebbe i byte, e quindi il sigillo, a ogni
rilascio.

### 15. Errori e limiti

Come l'[ADR 0017](0017-modulo-io-e-dxf.md), punti 6 e 7: nessuna eccezione
esce dal modulo, ogni lettura del file è controllata contro la fine dei dati e
contro limiti di dimensione, e la memoria si riserva solo per i dati che
arrivano davvero, mai per un numero letto dal file. I messaggi di un file
danneggiato cominciano con `damaged DWG file: `. Ogni lettore ha il suo
bersaglio di fuzzing in CI dal primo pacchetto
([ADR 0020](0020-fuzzing-e-oracolo-ezdxf.md), punto 1).

### 16. Verifica

- **Lettura, in CI** (0.8.3): il nostro DWG → DXF contro il gemello di
  AutoCAD, per handle, con la tolleranza dell'ADR 0018, punto 6 (domanda
  `twin`, [domande.md](../verifica/domande.md)). Il 2018 fa testo; il 2010 e il
  2013 si confrontano senza gli oggetti di round-trip. I gruppi calcolati di
  una `SPLINE` (punti di controllo e nodi) si confrontano entro la fascia delle
  spline di solid-space: `kRelativeFitError` (2^-44) di `spline_fit.hpp` per
  la grandezza dei dati; le date dell'intestazione entro 1e-8 giorni
  ([REGOLE-NUMERICHE.md](../REGOLE-NUMERICHE.md), sezione 5, N1 e N2). La
  coerenza fra le tre versioni si misura sugli oggetti del disegno, non su
  tutti gli handle: i documenti letti, nella forma del rapporto, non i gruppi
  DXF, che cambiano con la versione anche a disegno uguale (domanda
  `versions`). Niente uguaglianza con LibreDWG
  (2026-12-02).
- **Ricodifica, in CI** (0.8.3): ogni oggetto di un tipo decodificato, nei DWG
  di AutoCAD dei casi, ricodificato dalla descrizione dà gli stessi bit
  dell'originale (domanda `recode`); le eccezioni le dichiara la scheda del
  tipo, con il motivo.
- **LibreDWG** (`dwgread`, `dwg2dxf`) gira nella CI Linux come programma
  separato, a una release fissata; nella 0.8.4 legge senza errori nuovi i nostri DWG:
  gli errori che dà già sull'originale di AutoCAD sono dichiarati nel controllo.
  Non si confronta per uguaglianza.
- **Scrittura, con AutoCAD** (0.8.4, D7): lo script gemello di
  `New-TestFile.ps1` sul PC del responsabile, alla fine di ogni onda e prima
  della chiusura: la console, di AutoCAD 2021 o LT 2026, apre il file, `AUDIT` trova
  zero errori e il DXF che salva, nella versione del DWG, è uguale al nostro. L'unica
  eccezione è l'errore di un
  grezzo che punta a un oggetto cancellato (punto 10), dichiarato nel sigillo.
  Il confronto dei DXF serve, perché AutoCAD
  accetta un valore sbagliato se è codificato bene. I file accettati entrano
  nel sigillo.
- **ODA File Converter:** no (D8, A).

### 17. Licenza e provenienza

Eccezione esplicita alla regola «non copiare codice» di AGENTS.md, prevista
dall'[ADR 0003](0003-licenza.md) e decisa dal responsabile (D5, 2026-12-02):

- un file portato da ACadSharp porta l'intestazione GPL di Tecnigrafo, la riga
  di provenienza (file di ACadSharp e commit) e l'avviso MIT di ACadSharp
  (Copyright (c) 2021 Albert Domenech); il testo MIT va negli avvisi di terzi,
  anche negli installatori della [0.9](../tappe/0.9-stampa-e-distribuzione.md);
- una descrizione che prende campi da LibreDWG porta la riga di provenienza
  (file e release di LibreDWG) e l'avviso di copyright di LibreDWG, che è
  GPL-3.0-or-later come Tecnigrafo.

I riferimenti fissati sono ACadSharp `4ef6c6a` (v3.8.59, il commit studiato
dall'analisi) e LibreDWG 0.15 (`a8f182c`). Lo scrittore del contenitore viene invece
dalla v3.8.67 (`53abe12`), che ha corretto numeri e ordine delle sezioni; il suo
compressore LZ77, uguale nelle due versioni, resta a `4ef6c6a`.

### 18. Come si seguono le fonti

A ogni pausa fra tappe (GUIDA-RESPONSABILE.md, B13) chi prepara la pausa
guarda le release di ACadSharp e di LibreDWG uscite dopo quelle fissate al
punto 17: l'esito è una riga nella issue delle proposte di metodo della tappa
chiusa («nessuna novità che ci riguarda», oppure che cosa cambia), e una issue
si apre solo se c'è qualcosa da riprendere (una correzione di un campo che
usiamo, un tipo nuovo). La riga di provenienza dei file dice da quale release
si confronta, e cambia solo con un pacchetto che riprende la novità.

## Alternative considerate

- **Port intero di ACadSharp**, lettore e scrittore (#634). Scartato: due
  descrizioni per tipo, e i dati mostrano dove divergono (`LAYOUT`,
  `DIMSTYLE`, `MTEXT`, `DIMENSION`, `VISUALSTYLE`, `MINSERT`, la Z dei vertici,
  il colore delle facce). In più scarta gli oggetti che non conosce, contro la
  D2, e ogni tipo va portato due volte.
- **Port di LibreDWG.** Scartato: il contenitore e le liste delle entità si
  rompono sui file grandi, la lettura sbaglia 9 tipi gestiti, e il codice è C
  con molte macro, che non si porta così com'è. Le sue descrizioni restano una
  fonte (punto 2).
- **LibreDWG come libreria collegata.** Scartato: dipendenza C nuova, beta,
  con falle di memoria corrette a ogni release, e lo stesso problema dei file
  grandi.
- **Ricodificare sempre tutto, senza copiare i bit originali.** Scartato: ogni
  campo solo-DWG andrebbe tenuto nel documento, e ogni salvataggio
  rischierebbe il recupero anche sugli oggetti che l'utente non ha toccato.
- **Un segno di modifica in `edit` per ogni oggetto.** Scartato: ogni comando
  dovrebbe tenerlo giusto; il confronto dei gruppi al salvataggio (punto 8)
  dice lo stesso senza toccare `edit`.
- **Modello tipizzato con JSON e due traduttori** (D6, B). Scartato: il DXF ha
  funzionato come formato neutro dei confronti nell'analisi, e Tecnigrafo
  tiene già il disegno come gruppi DXF.
- **ODA File Converter in CI** (D8, B). Scartato: licenza chiusa e revocabile,
  e non dà il verdetto di AutoCAD, che è quello che conta.

## Conseguenze

- **Più facile:** lettore e scrittore non divergono; la scrittura dei **bit** di un
  tipo è pronta quando è pronta la lettura (dai gruppi ai campi serve invece il quarto
  adattatore, che è il grosso della 0.8.4), e la ricodifica bit per bit si prova in CI
  già nella 0.8.3. Un DWG aperto e salvato senza modifiche torna com'era,
  oggetto per oggetto.
- **Più difficile:** la descrizione unica è un'interfaccia nuova, da
  progettare bene una volta. Ogni tipo prende i campi da due fonti, da
  incrociare. La memoria del documento cresce dei bit originali, all'incirca la
  dimensione del DWG decompresso.
- **La 0.8.3 cresce e la 0.8.4 cala:** i codificatori dei tipi escono dalla
  0.8.4, che resta con il contenitore in scrittura, gli oggetti modificati e
  nuovi, il DXF verso DWG, gli avvisi e i comandi.
- **Richiami** negli ADR [0003](0003-licenza.md), [0006](0006-modello-dati-dwg-e-formato-cadx.md)
  (punto 4), [0017](0017-modulo-io-e-dxf.md), [0018](0018-conservazione-dati-non-gestiti.md)
  (punto 4, per il punto 10), [0020](0020-fuzzing-e-oracolo-ezdxf.md),
  [0021](0021-comandi-dei-file.md), [0041](0041-documenti-e-ambienti.md)
  (punto 10) e [0045](0045-blocchi-e-attributi.md) (punto 7, `-INSERT` di un
  DWG); gli avvisi di terzi della 0.9; la lista di lavoro dei grezzi.
- **Rischi che restano:** il DXF verso DWG, che nessuna delle due librerie ha
  saputo scrivere (con le condizioni del § 8.6 dell'analisi ACadSharp li
  scrive tutti, ma va provato il nostro scrittore); il disegno nato da zero;
  l'ordine dei gruppi DXF per tipo; il tempo del passaggio attraverso i gruppi,
  da misurare contro l'obiettivo della 1.0, anche al salvataggio, dove il confronto
  dei gruppi costa circa un secondo ogni 100.000 linee; le spline per punti di passaggio
  con una tolleranza, i cui punti di controllo calcolati da noi non tornano con
  quelli di AutoCAD; le spline scritte da DXF, che AutoCAD ricostruisce e
  scarta se i dati non tornano.
