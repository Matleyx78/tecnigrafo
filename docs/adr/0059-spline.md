# ADR 0059: La spline

- **Stato:** Accettato
- **Data:** 2026-11-29
- **Corretto:** 2026-12-02 — punti 1, 2, 3, 5 e 6: i pesi valgono anche
  senza il bit 4 e il disegno separa i rami a un nodo discontinuo (revisione
  PT1); le spline che solid-space rifiuta (D12), le chiuse periodiche (D14) e
  quelle con tolleranza interpolate da Tecnigrafo (D11) scritte senza punti
  di passaggio, *Fit data* di `SPLINEDIT` più semplice di AutoCAD (D18), con
  le schede dopo il contratto; il resto non cambia

## Contesto

La `SPLINE` è l'ultima curva del piano di AutoCAD che Tecnigrafo non gestisce:
oggi resta un dato non gestito, che si conserva ma non si vede (ADR 0044, punto
4). Serve anche alle altre curve: l'`OFFSET` di un'ellisse in AutoCAD è una
spline, e un `JOIN` misto con ellissi o spline dà una spline. Il responsabile
l'ha messa nella tappa [0.8.2](../tappe/0.8.2-curve.md), completa come in
AutoCAD, una volta sola ([#888](https://github.com/Matleyx78/tecnigrafo/issues/888);
[DECISIONI.md](../DECISIONI.md), 2026-11-21, «Curve della 0.8.2»). I file di
prova e la seduta in AutoCAD 2021 della
[#921](https://github.com/Matleyx78/tecnigrafo/issues/921) dicono come AutoCAD
la scrive e la modifica ([0.8.2/dxf-di-prova.md](../tappe/0.8.2/dxf-di-prova.md)).

Valutare una NURBS, interpolare dei punti di passaggio, intersecarla con
un'altra curva, misurarne la lunghezza o farne la parallela sono decisioni e
costruzioni geometriche con un errore garantito: spettano a solid-space, in
`geom2d`, che non usa OCCT ([ADR 0030](0030-solid-space-kernel-di-tecnigrafo.md),
punto 2; [ADR 0008 di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/adr/0008-componente-geom2d.md)).
Restano a Tecnigrafo i dati, i comandi, le trasformazioni esatte sui punti di
controllo e le tolleranze in pixel, come per l'ellisse
([ADR 0052](0052-ellisse.md)).

## Decisione

### 1. L'entità

`core::Spline` è la `SPLINE` del DXF nel piano: grado (71), segnali (70),
nodi (72 e 40), pesi (41, anche senza il segnale razionale), punti di controllo
(73 e 10/20), punti di passaggio (74 e 11/21), tangenti iniziale e finale
(12/22 e 13/23, versori, ciascuna facoltativa), tolleranze dei nodi, dei punti
di controllo e del passaggio (42, 43, 44). Le Z (30, 31, 32, 33) e la normale
(210) stanno nel modello solo per dire che la spline è nel piano; gli altri
gruppi in `extras` (ADR 0018).

- **Nel piano:** normale assente o `(0,0,1)` esatta, la stessa Z in ogni punto
  di controllo e di passaggio, Z nulla nelle tangenti. Altrimenti la spline
  resta non gestita, come le altre entità fuori dal piano (ADR 0044).
- **Valida** (`supported`): grado da 1 a 10; almeno grado + 1 punti di
  controllo; tanti nodi quanti punti di controllo più grado più 1, finiti e non
  decrescenti, con l'intervallo utile `[u_g, u_n]` non vuoto; pesi finiti e
  maggiori di 0; tutti i valori finiti. Una spline non valida resta non
  gestita.
- **Il significato della curva** sono nodi, punti di controllo e pesi: la
  NURBS di quel grado sull'intervallo utile, come la definisce il DXF. I
  segnali 1 (chiusa), 2 (periodica), 4 (razionale), 8 (piana), 16 (lineare),
  32, 64 e 128 (parametrizzazione dei nodi *Chord*, *Square root*, *Uniform*)
  e 1024 (nata dai punti di passaggio) dicono come la spline è nata e come la
  modificano i comandi, non cambiano la curva; si leggono, si scrivono e si
  conservano. Se sono presenti pesi validi, la valutazione li usa e il giro
  DXF li conserva anche col bit 4 spento. Una spline chiusa e periodica di AutoCAD ha i nodi agganciati e
  il primo punto di controllo uguale all'ultimo (VC, R2, S6 dei file di
  prova).
- **Punti di passaggio e curva.** Quando ci sono, i punti di passaggio, le
  tangenti e la tolleranza descrivono come la spline è nata; la curva resta
  quella dei punti di controllo. Si conservano finché un comando non li toglie
  come AutoCAD (punto 4).

### 2. Disegno e tipi di linea

Come l'ellisse (ADR 0052, punto 3): la spline si disegna come spezzata
calcolata da Tecnigrafo sullo schermo, valutando la NURBS con l'algoritmo di de
Boor nella sua forma razionale, entro la tolleranza in pixel del disegno (ADR
0036, punto 3). Un nodo interno con molteplicità maggiore del grado è
discontinuo e produce spezzate distinte, con entrambi i limiti, e nessuna
corda fra i rami. I tipi di linea corrono separatamente lungo
ciascuna spezzata, come oggi per l'ellisse, quindi lungo la lunghezza d'arco a
meno della tolleranza in pixel.
È una scelta di disegno, non una decisione geometrica: nessuna selezione, snap
o comando usa la spezzata.

### 3. Ingombro, selezione e snap

- **Ingombro:** fino al contratto della richiesta «la spline in `geom2d`»,
  l'inviluppo dei punti di controllo, che contiene la curva perché i pesi sono
  positivi; poi quello di solid-space. Fino ad allora la spline si sceglie solo
  con la finestra che contiene tutti i suoi punti di controllo, come l'ellisse
  prima del suo contratto (ADR 0052, punto 4).
- **Dopo il contratto:** distanza dal puntatore e punto più vicino (clic e
  snap *Vicino*), attraversamento e finestra esatti, snap *Fine* (estremi di
  una spline aperta), *Medio* (a metà della lunghezza), *Intersezione* con ogni
  curva, *Tangente* e *Perpendicolare* dal punto base, tutti da solid-space.
  Niente *Centro* né *Quadrante*.
- **Spline che solid-space rifiuta** (D12, [DECISIONI.md](../DECISIONI.md),
  2026-12-02): una spline valida per il punto 1 che `geom2d` non accetta (una
  curva che un nodo interno spezza in due, coordinate o nodi oltre 2^50, pesi
  con un rapporto oltre 2^20, una curva ridotta a un punto) si legge, si
  disegna, si riscrive, si trasforma e si sceglie con la finestra, con
  l'inviluppo dei punti di controllo; non si sceglie con un clic né con
  l'attraversamento, non dà snap né grip, e i comandi di modifica la
  rifiutano con il messaggio dell'operazione non riuscita.

### 4. Trasformazioni e `EXPLODE`

- `MOVE`, `COPY`, `ROTATE`, `SCALE`, `MIRROR` trasformano esattamente i punti
  di controllo e di passaggio e ruotano o riflettono le tangenti; i pesi non
  cambiano, perché la curva trasformata è la NURBS dei punti trasformati.
  Una similitudine conserva i punti di passaggio (l'interpolazione con nodi
  *Chord*, *Square root* o *Uniform* commuta con le similitudini).
- **I nodi** non cambiano, tranne quelli di una spline per passaggi con nodi
  *Chord* (bit 32, con i punti di passaggio), che una similitudine di scala
  `s` moltiplica per `s`: la curva è la stessa, e i numeri sono quelli che
  AutoCAD scrive, perché rileggendo il DXF ricalcola i nodi *Chord* dalle
  distanze fra i punti di passaggio (`autocad-break-lengthen`, SF dopo
  `SCALE` 1,37; [DECISIONI.md](../DECISIONI.md), 2026-12-01, D4).
- Una trasformazione affine che non è una similitudine (un inserimento con
  scala diversa in X e in Y, nella geometria generata e in `EXPLODE`) trasforma
  i punti di controllo, che danno esattamente la curva trasformata, e toglie i
  punti di passaggio, come AutoCAD (`autocad-spline-blocco`, I2 e I3).
- **Togliere i punti di passaggio** vuol dire, come nei file di AutoCAD:
  niente punti di passaggio, tangenti e tolleranza del passaggio (74, 11/21,
  12/22, 13/23, 44), e niente bit 1024, 32, 64 e 128 nel gruppo 70; nodi,
  punti di controllo e pesi restano (in `autocad-spline-blocco` le spline
  esplose hanno `70` 8 e gli stessi nodi *Chord* della definizione).
- `EXPLODE` di una spline non fa niente e lo dice, come AutoCAD («Cannot
  explode SPLINE», seduta della #921): la spline resta.
- Tolgono i punti di passaggio, come AutoCAD: un peso cambiato, *Kink*,
  *Purge*, ogni operazione di *Refine*, `TRIM`, `BREAK` (sul
  secondo pezzo), `EXTEND`, `LENGTHEN` *Total* ed `EXPLODE` di un inserimento
  con scala non uniforme. Le regole di ciascuno stanno nelle schede.

### 5. `SPLINE`

- Opzioni della `SPLINE` di AutoCAD 2021 con l'interfaccia: *Method* (*Fit*,
  *CV*), *Knots* (*Chord*, *Square root*, *Uniform*), *Degree* (da 1 a 10, solo
  per *CV*), *toLerance*, *start Tangency*, *end Tangency*, *Close*, *Undo*.
  *Object* resta fuori (polilinee pesanti, non gestite).
- I valori correnti di *Method*, *Knots* e *Degree* restano per la `SPLINE`
  successiva nella sessione (`SPLMETHOD`, `SPLKNOTS`, `SPLDEGREE` di AutoCAD).
- **Testi:** la `SPLINE` nuova non si può usare da script, né in AutoCAD 2021
  né in AutoCAD LT 2026; le sue richieste in inglese vengono dalla seduta a
  mano in LT 2026 con l'interfaccia in inglese (`autocad-spline-cv-a-mano`),
  che sostituisce la traduzione dall'italiano decisa con D8
  ([DECISIONI.md](../DECISIONI.md), 2026-12-01). Un grado uguale a quello
  corrente, che LT rifiuta ripetendo la domanda, in Tecnigrafo si accetta;
  0 e 11 ripetono la domanda senza messaggio, come LT.
- **Per vertici di controllo** (*CV*): i punti dati sono i punti di controllo,
  con nodi uniformi agganciati agli estremi (G1: 0, 0, 1, 2, 3, 4, 4); un grado
  più alto dei punti meno uno scende senza messaggio (C6). *Close* dà la
  B-spline periodica uniforme dei punti in anello, scritta agganciata agli
  estremi come AutoCAD (G2, C4, C5): sono medie pesate dei punti dati, senza
  richieste a solid-space.
- **Per punti di passaggio** (*Fit*): i punti di controllo e i nodi li calcola
  solid-space, con le tre parametrizzazioni, le tangenti, la chiusura e la
  tolleranza, e danno la curva di AutoCAD entro l'errore del contratto. La
  spline si scrive con punti di passaggio e punti di controllo insieme, come
  AutoCAD. Con nodi *Square root* o *Uniform* si scrive invece **senza** punti
  di passaggio (niente 74, 11/21, 12/22, 13/23, 44; i bit 1024 e 64 o 128
  restano), come AutoCAD le riscrive (K2 e K3 di `autocad-spline-a-mano`):
  rileggendo un DXF AutoCAD rifà con *Chord* ogni spline che ha i punti di
  passaggio, e la curva cambierebbe (`autocad-spline-sqrt`;
  [DECISIONI.md](../DECISIONI.md), 2026-12-01, D7). Lo stesso per una spline
  chiusa senza tangente, periodica, con *Close* della `SPLINE` o di
  `SPLINEDIT` (`70` 3115: F2 di `autocad-spline-cv-a-mano`, F1 di
  `autocad-splinedit`); la chiusa con tangente della `SPLINE` della console
  (`70` 1067) li tiene ([DECISIONI.md](../DECISIONI.md), 2026-12-02, D14). Nella sessione i punti
  restano, per `SPLINEDIT`. Con tolleranza diversa da 0 AutoCAD approssima con un metodo che non
  pubblica: la spline di Tecnigrafo passa entro la tolleranza dai punti dati,
  con punti di controllo che possono essere diversi da quelli di AutoCAD, e i
  riferimenti controllano la distanza dai punti di passaggio
  ([DECISIONI.md](../DECISIONI.md), 2026-11-30, D3). Una spline così si
  scrive senza punti di passaggio, perché AutoCAD, rileggendo il DXF, ne
  rifarebbe i punti di controllo con il suo metodo (`autocad-spline-tolleranza`);
  un campo del modello, che non va nel file, lo ricorda
  ([DECISIONI.md](../DECISIONI.md), 2026-12-02, D11).

### 6. `SPLINEDIT`

- Tutte le opzioni della scheda: *Close*/*Open*, *Join*, *Polyline* (in una
  `LWPOLYLINE`, con la precisione), *Reverse*, *Undo*, *eXit*; *Fit data* (*Add*,
  *Delete*, *Kink*, *Move*, *Purge*, *Tangents*, *toLerance*, *eXit*); i
  vertici in *Refine* (*Add*, *Delete*, *Elevate order*, *Move*, *Weight*, *eXit*). Su una
  spline chiusa *Close* diventa *Open*; una spline per vertici non ha *Fit
  data* (seduta della #921, punto 3).
- **Testi:** quelli della `SPLINEDIT` da riga di comando di AutoCAD 2021, che
  la cronologia di `autocad-splinedit` dà già in inglese: i vertici stanno in
  *Refine* e *Move vertex* nel primo menu ([DECISIONI.md](../DECISIONI.md),
  2026-11-30, D5).
- Le costruzioni (chiusura, inserimento di un nodo, elevazione del grado,
  interpolazione dopo una modifica dei punti di passaggio, conversione in
  polilinea con la precisione, unione) sono di solid-space; i passi semplici
  sui dati (togliere i punti di passaggio, cambiare un peso, spostare un punto
  di controllo, invertire l'ordine) sono di Tecnigrafo.
- ***Fit data*, le differenze da AutoCAD** (D18, [DECISIONI.md](../DECISIONI.md),
  2026-12-02; `autocad-splinedit-3`): il sottomenu c'è solo per una spline che
  ha i punti di passaggio (AutoCAD lo dà anche dopo *Kink* e su una spline
  `70` 1288 letta da un file, ricostruendo i punti dalla curva); *Kink* fa uno
  spigolo per volta e chiude il sottomenu (AutoCAD ne prende più di uno);
  dopo *Add* i nodi sono quelli del metodo della spline (AutoCAD mette il nodo
  nuovo a metà fra i vicini). Il contratto di solid-space (`spline_fit.hpp`)
  non ha l'interpolazione con nodi dati né più spigoli insieme.

### 7. Grip e pannello Proprietà

- **Grip** sui punti di passaggio di una spline che li ha, altrimenti sui punti
  di controllo, con lo stiramento: un grip di passaggio fa ciò che fa *Fit
  data* *Move*, uno di controllo ciò che fa *Move vertex* (`autocad-splinedit`,
  F10, V4, V6). Niente menu dei grip: le stesse cose si fanno con
  `SPLINEDIT`.
- **Pannello Proprietà:** grado, metodo, chiusa, punti con *Current Vertex*,
  pesi, tangenti, parametrizzazione dei nodi, tolleranza; lunghezza e, per una
  chiusa, area in lettura, da solid-space. Con la lunghezza arriva anche
  quella dell'ellisse.

### 8. Che cosa chiede a solid-space

Sei richieste, aperte con il piano della tappa: la spline del DXF come curva
di `geom2d` (con ingombro, punto più vicino e finestra); la spline per punti di
passaggio come AutoCAD; intersezioni e tagli con ellissi e spline; lunghezza
d'arco e punto a una distanza di ellissi e spline, con il prolungamento;
tangenti, perpendicolari, curve parallele e raccordi con ellissi e spline;
regioni e contorni dei retini con ellissi e spline. Le schede che le usano si
scrivono dopo la revisione del contratto (ADR 0030, punto 13).

### 9. Fuori

Le spline 3D (restano non gestite); l'opzione *Object* di `SPLINE` e *Fit*,
*Spline*, *Decurve* di `PEDIT` (polilinee pesanti); il menu dei grip;
`BLEND`; `CHAMFER` su spline (come AutoCAD, solo oggetti lineari).

## Alternative considerate

- **Valutare la spline per lo schermo in solid-space:** il disegno aspetterebbe
  il contratto più pesante della tappa, e la tolleranza in pixel non è una
  decisione geometrica (ADR 0030, punto 2); l'ellisse fa già così.
- **Tenere solo i punti di passaggio e ricalcolare la curva a ogni lettura:**
  la curva di un file deve restare quella di AutoCAD bit per bit, e una spline
  con tolleranza non si ricostruisce dai soli punti.
- **Esplodere la spline in una polilinea approssimata,** come fanno altri CAD:
  AutoCAD non lo fa, e la geometria cambierebbe senza dirlo; la conversione
  resta in `SPLINEDIT` *Polyline*, con la precisione scelta.
- **Le richieste di `SPLINEDIT` della versione con l'interfaccia** (*Edit
  vertex*): andrebbero tradotte da una seduta a mano in italiano; la versione
  da riga di comando fa le stesse cose, è quella degli script di AutoCAD e ha
  già la cronologia in inglese (D5).

## Conseguenze

- Il variant delle entità e quello della geometria generata hanno un tipo in
  più, con uno scheletro in testa alla tappa (ADR 0044, punto 1).
- I DXF di AutoCAD con spline si vedono e si riscrivono già prima del
  contratto; selezione, snap e comandi di modifica arrivano dopo.
- La tappa gemella di solid-space è la più grossa finora; le intersezioni fra
  NURBS si valutano per prime.
