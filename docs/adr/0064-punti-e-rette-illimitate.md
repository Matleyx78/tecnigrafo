# ADR 0064: Punti e rette illimitate

- **Stato:** Accettato
- **Data:** 2026-12-29
- **Corretto:** 2026-12-31 — punto 1: con la normale `(0,0,−1)` le tre entità si
  gestiscono come la `LINE`, su decisione del responsabile dopo la revisione del piano
  (#1353; [DECISIONI.md](../DECISIONI.md)); l'angolo del `Point` è la rotazione della
  figura nel disegno, non il gruppo 50. Nessun codice unito attua ancora questo ADR

## Contesto

`POINT`, `XLINE` e `RAY` oggi restano dati non gestiti: si leggono da DXF e DWG,
si riscrivono intatti ([ADR 0018](0018-conservazione-dati-non-gestiti.md)) e non
si vedono. La [tappa 0.8.6](../tappe/0.8.6-comandi-mancanti.md) li porta nel
documento, con i loro comandi. Il punto è un'entità semplice, ma si disegna con
una forma scelta dal disegno (`PDMODE`, `PDSIZE`). Le due rette **non hanno un
ingombro**, e l'ingombro oggi lo usano l'indice spaziale
([ADR 0007](0007-indice-spaziale.md)), la selezione, lo zoom sulle estensioni e
il disegno.

## Decisione

### 1. Tipi

- `core::Entity` riceve in coda `Point`, `XLine` e `Ray`, con uno **scheletro**
  che aggiunge in una volta tutte le righe delle visite, come per la `SPLINE`
  ([ADR 0044](0044-entita-composte-e-geometria-generata.md), punto 1).
- `Point`: posizione e **rotazione della figura nel disegno**, antioraria: il trattino di
  `PDMODE` 4 sta a 90° più quella rotazione. Non è il valore del file. Il gruppo 50 è
  l'opposto dell'angolo dell'asse X dell'UCS misurato nel sistema dell'oggetto, quindi la
  rotazione è `−g50` con la normale `(0,0,1)` e `+g50` con `(0,0,−1)`. La conversione la
  fa **solo `io`**, in lettura e in scrittura, e il gruppo 50 di un punto non cambiato si
  riscrive uguale: modifiche e disegno non devono conoscere la normale.
- `XLine` e `Ray`: punto base (o d'inizio) e direzione, come nel file.
- Z e spessore stanno negli extra, come per la `LINE`
  ([ADR 0018](0018-conservazione-dati-non-gestiti.md)).
- **Normale `(0,0,−1)`:** come la `LINE` (ADR 0018, punto 5). Le coordinate sono globali
  e non si specchiano; l'entità ricorda l'estrusione, che si riscrive com'era.
- **Fuori dal piano** (normale diversa da `(0,0,1)` e da `(0,0,−1)`, direzione con Z
  diversa da 0) o con direzione nulla: restano non gestiti, come le altre entità.

### 2. Il punto

- `PDMODE` e `PDSIZE` sono variabili del disegno (intestazione DXF), con un
  comando ciascuna. Valgono tutte le forme di `PDMODE`: 0–4, più 32, 64 e 96.
- `PDSIZE` maggiore di 0 è in unità del disegno; 0 è il 5% dell'altezza della
  vista; minore di 0 è una percentuale di quell'altezza.
- **L'ingombro è la sola posizione**, come la scelta: la forma dipende dalla
  vista e non entra nel documento.
- **Trasformazioni:** la rotazione segue il trattino, che si trasforma come una direzione.
  Una rotazione si somma; uno specchio rispetto a un asse a `φ` porta la rotazione `r` a
  `2φ + 180° − r`, come per un inserimento
  ([ADR 0031](0031-modifiche-alle-entita.md), punto 3).
- Lo snap **Nodo** (`nod`) dà la posizione, fra gli snap di punto
  dell'[ADR 0033](0033-nuovi-snap-e-tracciamento-polare.md); spento per difetto, come
  i modi aggiunti dall'[ADR 0057](0057-snap-vicino-prolungamento-parallelo.md).

### 3. Le rette

- **Nessun ingombro:** non contano per lo zoom sulle estensioni.
- **Selezione e snap:** stanno in un elenco a parte accanto all'indice
  spaziale, interrogato sempre. Clic e attraversamento le prendono dove passano;
  la finestra mai, perché non stanno mai tutte dentro.
- **Disegno:** la parte che cade nella vista; il tipo di linea parte dal punto
  base, quindi non scorre spostando la vista.
- **Snap:** *Medio* sul punto base della `XLINE`, *Fine* sull'inizio del `RAY`;
  *Intersezione*, *Perpendicolare*, *Vicino* e *Parallelo* come una linea.
- **Trasformazioni** delle rette: la base come un punto, la direzione ruota o si specchia. In
  un inserimento a scala non uniforme la direzione segue l'affinità.

### 4. Le rette nei comandi di modifica

- Una retta è la **linea con il suo prolungamento** di `geom2d` di solid-space
  (`Extension::extended`): nessuna geometria nuova in Tecnigrafo. Per il `RAY` si
  scartano i punti dietro l'inizio, come li classifica solid-space.
- **Il secondo punto della linea sta lontano.** La direzione del file è lunga 1:
  con una base a coordinate grandi, `base + direzione` si arrotonda e la retta
  ruota. Il secondo punto si prende a distanza `L` dalla base, con `L` la più
  piccola potenza di 2 non minore di 1, delle coordinate della base e di quelle
  degli altri dati della domanda (regola N1, [REGOLE-NUMERICHE.md](../REGOLE-NUMERICHE.md), sezione 1, punto 9).
- `TRIM` e `BREAK`: tagliata da una parte, una `XLINE` diventa un `RAY`, da
  tutte e due una `LINE`; un `RAY` diventa una `LINE` o un `RAY` più corto. Un
  taglio in mezzo dà due entità.
- `EXTEND`: valgono come limite, ma non si prolungano.
- `OFFSET`: dà lo stesso tipo. `FILLET`: le accorcia come `TRIM`. `JOIN` e
  `LENGTHEN` le rifiutano.
- I casi si registrano in AutoCAD (`autocad-rette`) prima dei riferimenti: dove
  AutoCAD fa altro, vale AutoCAD e questo punto si corregge.

## Alternative considerate

- **Una `LINE` lunghissima al posto della retta:** cambierebbe tipo nel file
  (contro l'[ADR 0006](0006-modello-dati-dwg-e-formato-cadx.md)) e rovinerebbe le
  estensioni.
- **Un ingombro finto, grande quanto il disegno:** va rifatto a ogni modifica, e
  lo zoom sulle estensioni non saprebbe distinguerlo.
- **Un tipo solo per `XLINE` e `RAY`** con un campo: nel DXF sono due entità, e
  ogni visita dovrebbe guardare il campo.

## Conseguenze

- L'elenco a parte costa un passaggio su tutte le rette a ogni domanda: sono
  poche in un disegno vero. Se un caso lo smentisce, lo misura la 1.0.
- I casi già uniti che si aspettano `POINT`, `XLINE` e `RAY` non gestiti
  cambiano, anche quelli dei DWG della 0.8.3: li corregge un solo pacchetto di
  riferimenti, che aspetta la fine di quei casi.
