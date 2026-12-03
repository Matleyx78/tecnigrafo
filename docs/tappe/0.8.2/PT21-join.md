# [0.8.2-PT21] `core` e `cmd`: `JOIN` con ellissi e spline

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.2-RT21]` (#…), agente codex, fascia forte: che
  cosa si unisce, l'ellisse o la spline che esce; i punti di controllo e i
  nodi dall'archivio dei casi di solid-space per `spline_fit.hpp`
  (`joinToSpline`) e `any_curve.hpp` (`onSameEllipse`), citando il caso
  ([ADR 0030](../../adr/0030-solid-space-kernel-di-tecnigrafo.md), punto 14),
  e da `autocad-curve-modifica` (J1–J4), `autocad-curve-modifica-2` (J1–J5) e
  `autocad-splinedit` (F3)
- **Dipende da:** PT13 (RT21 sceglie le spline con il clic), RT21,
  Matleyx78/solid-space#394 (PS11), Matleyx78/solid-space#397 (PS12): i
  pacchetti della tappa gemella `ss-0.4` che realizzano le funzioni che usa
  (piano della 0.8.2, sezione 6)
- **Modulo:** `core` (l'unione) e `cmd` (le domande del comando)
- **Da leggere:** [ADR 0060](../../adr/0060-curve-nei-comandi-di-modifica.md),
  punti 4 e 8; [ADR 0035](../../adr/0035-taglio-offset-raccordi-unione.md),
  punti 17–20 e 23; [REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione
  4, «`JOIN`»; la decisione D12; in `third_party/solid-space` le intestazioni
  qui sotto; `core/include/tg/core/join.hpp`, `core/src/join.cpp`,
  `cmd/src/commands/join_command.cpp`

## Intestazioni di solid-space che usa

Il contratto accettato con gli ADR 0019–0023 di solid-space e rivisto in
[`[0.4-CS]` #333](https://github.com/Matleyx78/solid-space/issues/333), al
commit [`5ea4b19`](https://github.com/Matleyx78/solid-space/commit/5ea4b1966f629be4e4ce12fbc9be7c453190fcd3)
di `main` di solid-space (2026-12-02, #365):

- `any_curve.hpp`: `onSameEllipse`;
- `spline_fit.hpp`: `joinToSpline`, `JoinedCurve`, `ChainPiece`;
- `spline.hpp` ed `ellipse.hpp`: `endpoints`.

## Prima di cominciare

- **Sottomodulo.** Il pacchetto sposta `third_party/solid-space` al commit della
  riga «Sottomodulo di solid-space» della issue: quello che chiude l'ultimo dei
  pacchetti di solid-space che realizzano le intestazioni qui sopra (i pacchetti
  PS della riga «Dipende da»). Se la riga manca, fermati
  ([contratto.md](../../agenti/contratto.md)).
- Prima della pull request confronta le intestazioni al commit di destinazione
  con quelle di `5ea4b19` ([contratto.md](../../agenti/contratto.md), «Prima
  della pull request, se sposti il sottomodulo»).

## File

- `third_party/solid-space` (il sottomodulo, spostato al commit della issue)
- `core/include/tg/core/join.hpp`, `core/src/join.cpp`
- `core/src/solid_space_bridge.*` (file comune, se servono funzioni)
- `cmd/src/commands/join_command.cpp`
- `tests/core/join_test.cpp`, `tests/cmd/join_command_test.cpp` (le righe
  nuove)
- `tests/verifica/in-attesa/0.8.2-RT21.txt` (da cancellare)

## Cosa fare

### 1. Archi della stessa ellisse

Come gli archi dello stesso cerchio (ADR 0035, punti 17–19; REGOLE-NUMERICHE.md,
sezione 4, «`JOIN`», punto 3), con `onSameEllipse` di solid-space e la regola
delle tolleranze del documento al posto di `onSameCircle`:

- gli estremi dell'altro arco sono `endpoints()` di solid-space, portati sui
  parametri della sorgente da Tecnigrafo (`robust::atan2` nelle coordinate
  degli assi della sorgente), come dice `onSameEllipse` («The caller maps the
  ends of the other arc onto the source with its own parameters»);
- un vuoto fra due archi si riempie; archi che arrivano all'ellisse intera
  danno un'`ELLIPSE` intera, **senza** la domanda del cerchio (`formsCircle`
  resta falso: J1 di `autocad-curve-modifica-2`);
- con un arco d'ellisse come sorgente si uniscono solo archi d'ellisse (J3: la
  linea non entra).

### 2. Una spline dalla catena

In `join.hpp`:

```cpp
/// JOIN with a spline as source, Join of SPLINEDIT and a multiple JOIN with
/// an elliptical arc or a spline among other curves (docs/adr/0060, point
/// 4): `entities[0]` the source: an open spline or an elliptical arc for JOIN
/// with a source and for SPLINEDIT Join; for a multiple JOIN (`join`), the
/// first object chosen, of any type that joins, when the chain holds a spline
/// or an elliptical arc. The others are lines, arcs, elliptical arcs, open
/// polylines and open splines. The contiguous chain grows from `entities[0]`
/// and keeps its direction (docs/adr/0035, point 18, the order fixed), each
/// piece in its direction or reversed; joinToSpline() of solid-space makes one
/// open spline of it, with bridge::splineFrom: kSplinePlanar,
/// kSplineRational when solid-space gives weights (a piece that is not a
/// spline, F3 of autocad-splinedit: 70 = 12), no fit data, the Z of the
/// source. The result is `source` when `entities[0]` is a spline, otherwise
/// `created` (docs/adr/0031, points 6--7). `consumed` indexes into `entities`.
/// std::nullopt when nothing joins, when the source is a closed spline, a
/// whole ellipse or a spline refused by solid-space (decision D12), and when
/// solid-space refuses the chain.
[[nodiscard]] std::optional<JoinResult> joinIntoSpline(std::span<const Entity> entities,
                                                       const ToleranceRule& rule);
```

- Una polilinea entra pezzo per pezzo (`bridge::anyPiecesOf`, nell'ordine o al
  contrario).
- Due estremi si toccano con la regola delle tolleranze, come nella catena
  delle polilinee; a `joinToSpline` arrivano i pezzi già scelti, e lei
  sostituisce l'inizio di ognuno con la fine del precedente. Questa scelta può
  differire dall'estremo seguente al più di epsilon(M): non si ricuce nel
  ponte e nessun riferimento dipende da quale lato della fascia resta.
- Il risultato è `source` se la sorgente è una spline, altrimenti `created`
  (ADR 0031, punti 6–7; ADR 0035, punto 20).

### 3. `join` e `joinToSource`

- `joinToSource` (la sequenza degli script e la sorgente scelta, ADR 0035,
  punto 19): una spline come sorgente usa `joinIntoSpline`; un arco d'ellisse
  come sorgente **solo** il punto 1 (si uniscono solo archi d'ellisse: una
  linea non entra, J3), con `close` che lo chiude in un'ellisse intera.
- `join` (più oggetti insieme, senza sorgente): archi d'ellisse tutti sulla
  stessa ellisse come il punto 1; una catena che contiene una spline o un arco
  d'ellisse insieme ad altre curve dà una spline (ADR 0060, punto 4), con
  `joinIntoSpline`. La sorgente resta sempre `entities[0]`, il primo oggetto scelto: da quello
  partono catena, verso, proprietà e identità; `consumed` resta indicizzato
  nell'ingresso originale. Se il tipo cambia nasce una nuova entità secondo
  ADR 0031; il resto come oggi. È diverso da `joinToSource` con un arco d'ellisse
  sorgente, che la linea non la prende.

### 4. Il comando

Le domande di AutoCAD (`autocad-curve-modifica-2`, cronologia): con una spline
come sorgente `Select any open curves to join to source:`; con un arco
d'ellisse `Select elliptical arcs to join to source or [cLose]:`; il resto
come oggi. I messaggi finali come la cronologia.

## Regole della tappa che valgono qui

- Chi si tocca lo dice la regola delle tolleranze, come per le polilinee; il
  ponte non aggiunge soglie.
- **D12**: una spline rifiutata non entra in un'unione.
- File comuni: `core/src/solid_space_bridge.*`, `tests/CMakeLists.txt`.

## Test richiesti

- `join_test.cpp`: due archi della stessa ellisse con il vuoto e che la
  chiudono (J1, J2), con gli assi invertiti; un arco d'ellisse sorgente con una
  linea (niente); spline con linea e arco d'ellisse (J2 della prima), due
  spline (J3), spline e linea (J4), spline e polilinea (J4 della seconda), una
  spline al contrario; una sorgente chiusa; una spline rifiutata; un arco
  d'ellisse e una linea scelti insieme, senza spline (una spline), e lo
  stesso arco come sorgente con la linea (niente, J3); prima una linea rossa
  `(10,0)→(0,0)`, poi una spline blu `(10,0)→(20,0)`: nuova spline rossa
  `(20,0)→(0,0)`, proprietà della linea e `consumed={1}`; con la spline scelta
  prima, sostituzione della stessa entità. La giunzione `(10,0)` con una linea
  che parte da `(10+5e-7,0)` resta sull'estremo precedente, anche nel verso
  inverso e in *SPLINEDIT Join*, verificando gli estremi entro epsilon(M).
- `join_command_test.cpp`: le due domande nuove; *cLose* su un arco d'ellisse.
  Per un quarto di giro nella fascia #361 controlla curva, estremi e giunzioni,
  non il numero di vertici o la particolare suddivisione.

## Fatto quando

- I casi di RT21 passano.
- La CI è verde.

## Prova a secco dei riferimenti

```text
# casi/join/curve-autocad/script.tgs
OPEN
ingresso.dxf
JOIN
<clic sulla spline J2>
<clic sulla linea J2>
<clic sull'arco d'ellisse J2>

JOIN
<clic sul primo arco J1 di autocad-curve-modifica-2>
<clic sul secondo>

```

Righe da controllare: l'entità che esce (`SPLINE` o `ELLIPSE`) con i dati di
J1–J4 di `autocad-curve-modifica.dxf` e J1–J4 di
`autocad-curve-modifica-2.dxf` letti con l'oracolo (segnali e nodi esatti dove
il file li dà, tranne i pezzi che vengono da un arco d'ellisse nella fascia
della #361: per quelli si controllano curva, estremi e giunzioni; punti di
controllo entro l'errore di solid-space); le entità
consumate che spariscono; la cronologia con le domande.

- **Strumenti:** righe di `main`; le righe `SPLINE` (PT7) ed `ELLIPSE` del
  rapporto; l'oracolo (PT2).
- **Dipendenze:** PT21; `main` per il resto.
- **Fonte:** `autocad-curve-modifica`, `autocad-curve-modifica-2` e
  `autocad-splinedit` (F3), con le cronologie; le spline unite dall'archivio
  dei casi di solid-space per `spline_fit.hpp`, che le confronta con questi
  file.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** ADR 0060, punto 4; ADR 0035, punti 17–20;
  REGOLE-NUMERICHE.md, sezione 4; D12.
