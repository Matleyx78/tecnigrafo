# [0.8.2-PT23] `core`: proprietà della spline e lunghezza dell'ellisse

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.2-RT23]` (#…), agente codex, fascia leggera: le
  domande `properties`, `set-property` e `length` sulla spline e
  sull'ellisse; lunghezze e aree dall'archivio dei casi di solid-space per
  `arc_length.hpp`, citando il caso
  ([ADR 0030](../../adr/0030-solid-space-kernel-di-tecnigrafo.md), punto 14),
  e le righe `Current length` di `autocad-break-lengthen` (L3, L4, L8, L9)
- **Dipende da:** PT15, RT23, Matleyx78/solid-space#388 (PS9),
  Matleyx78/solid-space#400 (PS13): i pacchetti della tappa gemella `ss-0.4` che
  realizzano le funzioni che usa (piano della 0.8.2, sezione 6)
- **Modulo:** `core` (le proprietà) e `script` (la domanda `length`)
- **Da leggere:** [ADR 0059](../../adr/0059-spline.md), punto 7; la decisione
  D12; la scheda della 0.8.1 [PT22](../0.8.1/PT22-proprieta-core.md) (come
  sono fatte le proprietà dei tipi della 0.8); la scheda [PT15](PT15-splinedit-core.md)
  (le operazioni che una proprietà cambiata chiama) e [PT14](PT14-spline-fit.md)
  (`fitInputOf`); in `third_party/solid-space` l'intestazione qui sotto;
  `core/include/tg/core/entity_properties.hpp`, `core/src/entity_properties_shapes.cpp`

## Intestazioni di solid-space che usa

Il contratto accettato con gli ADR 0019–0023 di solid-space e rivisto in
[`[0.4-CS]` #333](https://github.com/Matleyx78/solid-space/issues/333), al
commit [`5ea4b19`](https://github.com/Matleyx78/solid-space/commit/5ea4b1966f629be4e4ce12fbc9be7c453190fcd3)
di `main` di solid-space (2026-12-02, #365):

- `arc_length.hpp`: `length` e `area` dell'ellisse e della spline.

## Prima di cominciare

- **Sottomodulo.** Il pacchetto sposta `third_party/solid-space` al commit della
  riga «Sottomodulo di solid-space» della issue: quello che chiude il pacchetto
  di solid-space che realizza `arc_length.hpp` (il pacchetto PS della riga
  «Dipende da»). Se la riga manca, fermati
  ([contratto.md](../../agenti/contratto.md)).
- Prima della pull request confronta l'intestazione al commit di destinazione
  con quella di `5ea4b19` ([contratto.md](../../agenti/contratto.md), «Prima
  della pull request, se sposti il sottomodulo»).

## File

- `third_party/solid-space` (il sottomodulo, spostato al commit della issue)
- `core/include/tg/core/entity_properties.hpp` (le righe della spline)
- `core/src/entity_properties_spline.cpp` (nuovo: le proprietà della spline)
- `core/src/entity_properties_shapes.cpp` (`~length` dell'ellisse)
- `core/src/entity_properties.cpp` (la visita), `core/CMakeLists.txt`,
  `tests/CMakeLists.txt` (file comuni)
- `script/src/question_table.cpp` (`lengthOf`, che oggi è una funzione
  locale della domanda: per `ELLIPSE` e `SPLINE` legge `~length`)
- `docs/verifica/domande.md` (le righe `SPLINE` ed `ELLIPSE` delle tabelle
  delle proprietà e dei tipi)
- `tests/core/entity_properties_spline_test.cpp` (nuovo),
  `tests/core/entity_properties_test.cpp` (le righe dell'ellisse)
- `tests/verifica/in-attesa/0.8.2-RT23.txt` (da cancellare)

## Cosa fare

### 1. Le proprietà della spline

`ownPropertiesOf` e `withOwnPropertyOf` della spline (ADR 0059, punto 7), in
quest'ordine:

| Nome | Tipo | Quando c'è | Si cambia con |
|---|---|---|---|
| `method` | Choice (`fit`, `cv`) | sempre: `fit` con `kSplineFitMethod` e punti di passaggio | sola lettura |
| `degree` | Number | sempre | sola lettura |
| `closed` | Flag | sempre: `isClosed` per una spline accettata; per D12 il segnale `kSplineClosed` in sola lettura | `closedSpline`, `openedSpline` solo se accettata |
| `knots-from` | Choice (`chord`, `square-root`, `uniform`) | con i punti di passaggio | `refittedSpline` con il metodo nuovo |
| `fit-tolerance` | Distance | con i punti di passaggio | `refittedSpline` con la tolleranza nuova (non negativa) |
| `start-tangent`, `end-tangent` | Point | con quella tangente | sola lettura (si cambiano con `SPLINEDIT`) |
| `control1` … `controlN` | Point | sempre | `splineWithControlPoint` |
| `weight1` … `weightN` | Number | sempre (1 senza pesi) | `splineWithWeight` (maggiore di 0) |
| `fit1` … `fitM` | Point | con i punti di passaggio | `refittedSpline` con il punto nuovo |
| `~length` | Distance | sempre | sola lettura: `length()` di solid-space |
| `~area` | Number | con una spline chiusa | sola lettura: `area()` di solid-space |

- Un valore non valido, o un'operazione di PT15 che dà `std::nullopt`:
  `kInvalidPropertyValue`, e la spline non cambia. La proprietà in sola lettura
  restituisce prima il rifiuto di sola lettura, non l'invalidità del valore.
- **D12**: una spline che solid-space rifiuta ha tutte le proprietà in sola
  lettura e niente `~length` né `~area`; `closed` viene dal segnale del file,
  senza chiamare `isClosed`.

### 2. La lunghezza dell'ellisse

L'ellisse riceve `~length` (`length()` di solid-space, Distance, sola lettura)
dopo `end-angle` e prima di `~area` (ADR 0059, punto 7: «Con la lunghezza
arriva anche quella dell'ellisse»). Se solid-space rifiuta l'ellisse, per
esempio con asse maggiore `(2^51,0)`, `~length` manca invece di valere zero.

### 3. Le domande

- `length` di una spline e di un'ellisse: la domanda la calcola in
  `script/src/question_table.cpp` con una funzione sua (`lengthOf`, oggi
  `none` per i tipi della 0.8); per `ELLIPSE` e `SPLINE` prende il valore di
  `~length` da `core::ownProperties` (punti 1 e 2), così non dipende da
  `lengthOf` di `lengthen.hpp` (PT4, PT22); di una spline rifiutata `none`.
- domande.md: le righe `SPLINE` ed `ELLIPSE` della tabella delle proprietà
  (con il pacchetto PT23 della 0.8.2) e la colonna `length` della tabella dei
  tipi.

## Regole della tappa che valgono qui

- La riga `Current length` di AutoCAD su L9 (82.5787) **non** è un
  riferimento alle quattro cifre: la curva del file misura 82.57846 (piano,
  «Note per le schede dopo il contratto»).
- **D12**, come sopra.
- File comuni: `core/src/entity_properties.cpp`, `core/CMakeLists.txt`,
  `tests/CMakeLists.txt`; domande.md solo nelle righe di questi due tipi.

## Test richiesti

- `entity_properties_spline_test.cpp`: le proprietà di S2 (per passaggi, con
  le tangenti), V3 (per vertici), R2 (chiusa e razionale, con `~area`); ogni
  proprietà cambiata, con il risultato dell'operazione di PT15; i rifiuti; una
  spline rifiutata (sola lettura): grado 1, nodi `0,0,1,1`, vertici
  `(2,3),(2,3)` e bit spento espone `closed=false` ma non `~length`/`~area`;
  sulla spline lineare `(0,0),(10,0)`, portare il secondo controllo in `(0,0)`
  dà `kInvalidPropertyValue`; lo stesso per peso `2000000` con gli altri a 1.
- `entity_properties_test.cpp`: `~length` di un'ellisse intera e di un arco;
  ellisse con asse maggiore `(2^51,0)` senza `~length`.

## Fatto quando

- I casi di RT23 passano.
- La CI è verde.

## Prova a secco dei riferimenti

```text
# casi/proprieta/spline/domande.tgq
; source: autocad-spline-passaggi (S2), autocad-spline-razionali (R2)
S = SPLINE degree=3 … (S2 dal log dell'oracolo)
R = SPLINE degree=3 … (R2 dal log dell'oracolo)
E = ELLIPSE center=0,0 major-axis=10,0 ratio=0.5
? properties S
? properties R
? length S
? length E
? set-property S fit-tolerance=0.4
? set-property R weight2=1.5
```

Righe da controllare: l'elenco e l'ordine delle proprietà, i valori letti dai
dati del file; `~length`, `~area` e `length` dall'archivio dei casi di
solid-space (le righe `Current length` di L3, L4, L8 alle quattro cifre; L9
con la lunghezza vera); dopo `set-property` la spline che esce, come
l'operazione di PT15 (per `weight2` i segnali di R1 di
`autocad-spline-razionali`).

- **Strumenti:** `properties`, `set-property`, `length` di `main`; la riga
  `SPLINE` delle domande (PT7).
- **Dipendenze:** PT15 (le operazioni), PT23; `main` per il resto.
- **Fonte:** i file della #921 e `autocad-break-lengthen` (L3, L4, L8, L9);
  lunghezze e aree dall'archivio dei casi di solid-space.
- **Risposte condivise:** `properties` e `set-property` di un'ellisse ricevono
  `~length`, e `length` di un'ellisse passa da `none` a un numero. I casi già
  uniti che cambiano (cercati in tutti i `domande.tgq` e nei DXF dei casi,
  `grezzo.dxf` compreso, la cui spline resta grezza anche con PT8):
  `ellipse/query-distanza` (`? length E -> none`),
  `proprieta-proprie/autocad-ellissi` (le righe `? properties`) e
  `proprieta-proprie/ellisse` (`? properties` e le risposte delle
  `? set-property` riuscite, che finiscono con l'elenco delle proprietà). RT23
  li corregge con `; cambia con #<PT23>` e li elenca nel suo file di
  `in-attesa/`.
- **Regole già scritte:** ADR 0059, punto 7; domande.md, «Proprietà»; D12.
