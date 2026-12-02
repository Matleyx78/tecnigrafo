# ADR 0060: Ellissi e spline nei comandi di modifica, `BREAK` e `LENGTHEN`

- **Stato:** Accettato
- **Data:** 2026-11-29
- **Aggiorna:** [ADR 0035](0035-taglio-offset-raccordi-unione.md), punti 4, 5,
  6, 9, 13 e 17–20
- **Corretto:** 2026-12-02 — punti 2, 5 e 6: il lato di `OFFSET` letto da
  Tecnigrafo (D13, D17), i pezzi di `BREAK` su una spline per passaggi (D15),
  il verso e il singolo taglio delle polilinee chiuse e il limite di un giro
  di `LENGTHEN` (revisione PT1), con le schede dopo il contratto; il resto non
  cambia

## Contesto

L'[ADR 0035](0035-taglio-offset-raccordi-unione.md) ha portato `TRIM`,
`EXTEND`, `OFFSET`, `FILLET`, `CHAMFER` e `JOIN` su linee, archi, cerchi e
polilinee; l'[ADR 0052](0052-ellisse.md), punto 6, ha lasciato fuori le
ellissi (idea [#663](https://github.com/Matleyx78/tecnigrafo/issues/663)), e
`BREAK` e `LENGTHEN` mancano per tutti i tipi. Il responsabile li ha messi
nella [0.8.2](../tappe/0.8.2-curve.md), insieme alla spline
([ADR 0059](0059-spline.md); [DECISIONI.md](../DECISIONI.md), 2026-11-21,
«Curve della 0.8.2», punti 1 e 2). Come AutoCAD si comporta lo dicono
`autocad-curve-modifica` e la seduta della
[#921](https://github.com/Matleyx78/tecnigrafo/issues/921)
([0.8.2/dxf-di-prova.md](../tappe/0.8.2/dxf-di-prova.md)).

Tagli, prolungamenti, curve parallele, raccordi e unioni con un'ellisse o una
spline sono decisioni e costruzioni di solid-space; la facciata di `core` le
traduce soltanto (ADR 0035, punto 1).

## Decisione

### 1. `TRIM` ed `EXTEND`

- Fanno da **bordo** anche ellissi, archi d'ellisse e spline (aggiorna il
  punto 4), e si **tagliano** o si **prolungano** come oggetti.
- Un'ellisse intera tagliata diventa un arco d'ellisse (resta un `ELLIPSE`,
  come in AutoCAD); un arco d'ellisse si prolunga lungo la sua ellisse;
  un'ellisse intera non si prolunga. Una spline tagliata, o prolungata, perde i
  punti di passaggio (ADR 0059, punto 4); come si prolunga una spline lo
  decide il contratto di solid-space sui dati di AutoCAD (`autocad-curve-modifica`,
  X4).
- Il clic sceglie il pezzo con la regola del punto 5, con la proiezione di
  solid-space sull'ellisse e sulla spline.

### 2. `OFFSET`

L'`OFFSET` di un'ellisse, di un arco d'ellisse o di una spline dà una `SPLINE`
approssimata, entro la tolleranza che il contratto di solid-space dichiara,
come AutoCAD (seduta della #921, punto 6: 64 punti di controllo per
un'ellisse, 12 per un arco). Il lato si sceglie con il punto indicato, con la
regola del punto 10; per un'ellisse e una spline il segno lo legge Tecnigrafo
rispetto alla tangente nel punto più vicino di solid-space, come il clic di
`TRIM` (D13, [DECISIONI.md](../DECISIONI.md), 2026-12-02); in uno spigolo
della spline con due tangenti che danno lati opposti, il lato esterno della
svolta (D17, stesso giorno). Gli esiti «non resta niente» e «non si può» danno i
messaggi del punto 9. Come AutoCAD, la spline che esce non è periodica né
razionale ed è di grado 3, anche da una chiusa, da una razionale o da una di
grado 2; l'`OFFSET` di un'ellisse verso l'interno oltre il raggio di curvatura
minimo dà due spline aperte senza le code, senza messaggio
(`autocad-curve-modifica-2`, O1–O5).

### 3. `FILLET`

- La regola del punto 13 vale anche per gli archi d'ellisse e per le spline:
  si accorciano o si allungano fino ai punti di tangenza; un'ellisse intera,
  come un cerchio, non si taglia (seduta della #921, punto 4).
- Fra due ellissi AutoCAD rifiuta: `Unable to fillet curves.`, nessuna entità
  cambia. Raccorda invece ellisse e spline, due spline, spline e arco, e con
  raggio 0 spline e linea, che si accorciano fino allo stesso punto
  (`autocad-curve-modifica-2`, F1–F6).
- `CHAMFER` resta sugli oggetti lineari, come AutoCAD.

### 4. `JOIN`

- Gli archi della stessa ellisse si uniscono come quelli dello stesso cerchio
  (punti 17–19; [REGOLE-NUMERICHE.md](../REGOLE-NUMERICHE.md), sezione 4,
  «`JOIN`», punto 3), con la coincidenza dell'ellisse di solid-space: un vuoto
  si riempie, e archi che chiudono l'ellisse danno un'`ELLIPSE` intera, senza
  domande. Un arco d'ellisse come sorgente accetta solo archi d'ellisse
  (`Select elliptical arcs to join to source or [cLose]`;
  `autocad-curve-modifica-2`, J1–J3).
- Con una **linea** come sorgente si uniscono solo linee (`Select lines to join
  to source`). Con una **spline** come sorgente (`Select any open curves to join
  to source`) si uniscono linee, archi, archi d'ellisse, polilinee e spline
  aperte contigue, e il risultato è una `SPLINE`: per vertici, senza punti di
  passaggio; razionale quando entra una curva che non è una spline (seduta
  della #921, punto 2). La costruzione della spline unita è di solid-space.
- `SPLINEDIT` *Join* fa lo stesso con la spline scelta come sorgente.

### 5. `BREAK`, comando nuovo

- Su linee, archi, cerchi, polilinee, ellissi, archi d'ellisse e spline, con le
  richieste della cronologia di AutoCAD: `Select object:`, `Specify second break
  point or [First point]:`, `Specify first break point:`, `Specify second break
  point:`. Senza *First point* il primo punto è quello del clic; `@` come
  secondo punto spezza l'oggetto in un punto solo, in due pezzi, come
  `BREAK` con l'interfaccia di AutoCAD LT 2026 e come `BREAKATPOINT`. Nella
  console di AutoCAD `@` cancella invece un pezzo: è un difetto della sola
  console, e quei casi non sono riferimenti (`autocad-spline-cv-a-mano`;
  [DECISIONI.md](../DECISIONI.md), 2026-12-01).
- Si toglie il tratto fra i due punti, portati sull'oggetto. Sul cerchio e
  sull'ellisse intera, che restano un arco, si toglie il tratto in senso
  antiorario dal primo al secondo punto ([DECISIONI.md](../DECISIONI.md),
  2026-11-21, «Curve della 0.8.2», punto 2). Per una polilinea chiusa il verso
  viene dal segno dell'area orientata (lacci più segmenti circolari dei bulge):
  positiva antioraria, negativa oraria, zero nel verso di memorizzazione; si
  toglie il tratto antiorario e quella aperta che resta segue il verso di
  partenza. Due punti con lo stesso posto di taglio per N1 (stesso segmento e
  stessa stazione dopo la forma canonica), `@` compreso, danno `Cannot break a
  closed, periodic curve at only one point.` e non cambiano la polilinea. Su
  una spline chiusa si toglie il tratto nel verso della spline
  (`autocad-break-lengthen`, B9–B11). Lo stesso punto due volte sul cerchio:
  `Arc cannot be full 360 degrees`; un oggetto che non si spezza: `Object
  can't be broken`.
- **Proiezione dei punti:** sulle linee, sugli archi, sui cerchi e sulle
  polilinee quella di Tecnigrafo, come il clic di `TRIM` (punto 5), con
  l'ordine dei due punti di [REGOLE-NUMERICHE.md](../REGOLE-NUMERICHE.md),
  sezione 3, punto 8 ([DECISIONI.md](../DECISIONI.md), 2026-11-30, D6 e N1); sulle
  ellissi e sulle spline quella di solid-space.
- Un pezzo degenere per la regola delle tolleranze non resta (ADR 0036, punto
  5). Tutti e due i pezzi di una spline perdono i punti di passaggio: AutoCAD
  ne lascia una parte al primo, con nodi che non corrispondono più alla curva
  (B5 di `autocad-curve-modifica`), e Tecnigrafo non lo copia (D15,
  [DECISIONI.md](../DECISIONI.md), 2026-12-02).

### 6. `LENGTHEN`, comando nuovo

- Opzioni *DElta* (lunghezza e *Angle*), *Percent*, *Total* (lunghezza e
  *Angle*), *DYnamic*, *Undo*, con le richieste della cronologia di AutoCAD:
  `Select an object to measure or [DElta/Percent/Total/DYnamic] <Total>:`,
  `Enter delta length or [Angle] <0.0000>:`, `Enter percentage length
  <100.0000>:`, `Specify total length or [Angle] <1.0000>:`, `Select an object
  to change or [Undo]:`. L'opzione scelta e il valore restano per il
  `LENGTHEN` successivo, come la richiesta `<…>` di AutoCAD.
- Su linee, archi, polilinee aperte (l'ultimo o il primo segmento, quello
  dell'estremo più vicino al clic), archi d'ellisse e spline aperte. Cambia
  l'estremo più vicino al clic, con la regola di
  [REGOLE-NUMERICHE.md](../REGOLE-NUMERICHE.md), sezione 3, punto 9; *DYnamic*
  con il punto 10.
- Linee, archi e polilinee: lunghezze e angoli di Tecnigrafo (`length()` delle
  entità, trigonometria deterministica di `robust`), senza richieste nuove.
  Archi d'ellisse: lunghezza d'arco e punto a una distanza di solid-space.
- Spline: *DElta*, *Percent* e *Total* più lungo si rifiutano con `Cannot
  LENGTHEN this object.`; *Total* più corto accorcia la spline e le toglie i
  punti di passaggio (seduta della #921, punto 5); *DYnamic* si rifiuta con
  `Cannot LENGTHEN this object by dynamic point.`.
- Su una polilinea aperta *Percent* e *Total* misurano l'intera entità, pur
  spostando solo il segmento dell'estremo scelto. Un arco o un segmento curvo
  portato da *DElta*, *Percent* o *Total* di lunghezza a un'ampiezza di `2π` o
  oltre dà `Invalid angle.` ai due estremi e non cambia.
- Cerchi, ellissi intere, polilinee e spline chiuse si misurano (la riga
  `Current length`, senza angolo) ma non si cambiano: `Cannot LENGTHEN this
  object.`. Una lunghezza che arriva a 0: `Results in zero length geometry.`
  (`autocad-break-lengthen`, L1–L19).

### 7. `EXPLODE`

`EXPLODE` di una spline non la cambia e lo dice (ADR 0059, punto 4); `EXPLODE`
di un inserimento con spline dà le spline trasformate (stesso punto).

### 8. Messaggi e dati fuori dominio

Come il punto 22 e il punto 23: in inglese, dalla cronologia di AutoCAD; i dati
che solid-space rifiuta non tagliano, non si raccordano e non si uniscono, e
il comando lo dice con il messaggio dell'operazione non riuscita.

### 9. Che cosa chiede a solid-space

Le richieste «intersezioni e tagli con ellissi e spline», «lunghezza d'arco e
punto a una distanza di ellissi e spline, con il prolungamento» e «tangenti,
perpendicolari, curve parallele e raccordi con ellissi e spline», più la
coincidenza dell'ellisse per `JOIN` e la costruzione della spline unita nella
richiesta della spline per punti di passaggio (ADR 0059, punto 8).

## Alternative considerate

- **`OFFSET` di un'ellisse come ellisse:** la curva parallela di un'ellisse non
  è un'ellisse; AutoCAD dà una spline, e i file restano confrontabili.
- **`BREAK` sulle entità della 0.7 con le proiezioni di solid-space:** chiede
  una richiesta in più per un'operazione che parte da un clic, già decisa così
  per `TRIM` (punto 5); `BREAK` e `LENGTHEN` su quei tipi partono subito.
- **`LENGTHEN` *DElta* sulle spline:** AutoCAD lo rifiuta; allungare una spline
  in modo diverso da AutoCAD darebbe file che AutoCAD non ripete.

## Conseguenze

- I pacchetti `BREAK` e `LENGTHEN` sulle entità della 0.7 partono con la
  tappa; ellissi e spline negli stessi comandi arrivano dopo il contratto, sugli
  stessi file.
- La facciata di `core` cresce di un tipo di curva in tutte le funzioni dei
  comandi di modifica: `cutsAlong`, `partOf`, `extendTo`, `offsetEntity`,
  `fillet`, `join`.
