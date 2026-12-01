# ADR 0061: Retini con contorni curvi

- **Stato:** Accettato
- **Data:** 2026-11-29
- **Aggiorna:** [ADR 0048](0048-retini.md), punto 1
- **Corretto:** 2026-12-01 — contesto: la tappa è la 0.8.5, non più la 0.8.2
  (D9, decisa dopo le valutazioni della gemella della 0.8.2); la decisione non
  cambia

## Contesto

L'[ADR 0048](0048-retini.md), punto 1, lascia non gestiti i retini con lati
d'ellisse o di spline (tipi di lato 3 e 4 del gruppo 72), e `-HATCH` rileva
solo contorni di linee, archi, cerchi e polilinee. Con l'ellisse della 0.8 e la
spline della 0.8.2 ([ADR 0059](0059-spline.md)) i contorni curvi sono gli
ultimi che mancano. Il responsabile li aveva messi nella
[0.8.2](../tappe/0.8.2-curve.md) **se la gemella lo reggeva**, altrimenti
nella [0.8.5](../tappe/0.8.5-blocchi.md) con una sua gemella
([DECISIONI.md](../DECISIONI.md), 2026-11-28, «0.8.3 e ridistribuzione»).
Dopo le valutazioni della gemella della 0.8.2 li ha passati alla **0.8.5**
([DECISIONI.md](../DECISIONI.md), 2026-12-01, «Retini con lati curvi alla
0.8.5»): questo ADR vale lì, e la richiesta a solid-space del punto 4 si
valuta per la sua gemella.

## Decisione

### 1. Il modello

- `core::HatchEdge` ha due lati in più (aggiorna il punto 1): l'**arco
  d'ellisse** (72 = 3: centro 10/20, estremo dell'asse maggiore relativo al
  centro 11/21, rapporto 40, parametri iniziale e finale 50 e 51 in gradi,
  verso 73) e la **spline** (72 = 4: grado 94, razionale 73, periodica 74, nodi
  95 e 40, punti di controllo 96 e 10/20, pesi 42, e dal DXF 2010 i punti di
  passaggio 97 e 11/21 e le tangenti 12/22 e 13/23). Un arco d'ellisse in senso
  orario si porta in senso antiorario, come gli archi (aggiorna il punto 1).
- Le regole di validità di un lato spline sono quelle della `SPLINE` (ADR
  0059, punto 1); un retino con un lato non valido resta non gestito.
- I retini con sfumatura restano non gestiti.

### 2. Disegno

- Le righe del motivo si tagliano sulla regione dei contorni, archi d'ellisse
  e spline compresi, con solid-space, come oggi per i contorni di linee e
  archi (ADR 0048, punto 3).
- Un riempimento pieno ha gli anelli con le loro curve: `render` disegna i lati
  d'ellisse e di spline con la stessa spezzata dello schermo delle entità
  (ADR 0052, punto 3; ADR 0059, punto 2).
- Lettura e scrittura conservano i lati come il file li porta: un retino di
  AutoCAD con lati curvi si riscrive uguale (ADR 0006).

### 3. `-HATCH`

- Il contorno rilevato da un punto interno può essere fatto anche di ellissi,
  archi d'ellisse e spline, aperte o chiuse, e le isole curve si trovano come
  le altre; i contorni scelti come oggetti accettano anche un'ellisse intera e
  una spline chiusa.
- Il retino nuovo scrive i lati come AutoCAD li scrive nei retini di
  `autocad-retini-curvi` (H1–H4): un'ellisse come lato 3, una spline come lato
  4, con i dati che AutoCAD vi mette.

### 4. Che cosa chiede a solid-space

La richiesta «regioni e contorni dei retini con ellissi e spline»: contorno e
isole da un punto fra curve che comprendono ellissi e spline, annidamento dei
contorni, parti di una riga dentro una regione con anelli curvi. Dopo le
prestazioni della [solid-space#304](https://github.com/Matleyx78/solid-space/issues/304)
su `detectBoundary` e `clipToRegion`.

## Alternative considerate

- **Approssimare i lati curvi con polilinee prima del taglio:** il retino
  uscirebbe diverso da quello di AutoCAD vicino ai lati, e la scrittura
  perderebbe i lati veri.
- **Leggere i lati curvi senza disegnarli:** un retino visibile in AutoCAD e
  vuoto in Tecnigrafo è peggio di uno non gestito, che almeno si conserva
  senza promettere niente.

## Conseguenze

- `HatchEdge` cambia variant: le visite dei lati (`hatch.cpp`, il lettore e
  lo scrittore DXF, il rapporto) imparano due tipi.
- Il rapporto ha due forme di lato nuove, `ellipse=` e `spline=`
  ([verifica/rapporto.md](../verifica/rapporto.md)).
