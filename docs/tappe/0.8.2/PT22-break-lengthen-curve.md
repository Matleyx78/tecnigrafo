# [0.8.2-PT22] `core` e `cmd`: `BREAK` e `LENGTHEN` su ellissi e spline

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.2-RT22]` (#…), agente claude, fascia forte: i
  pezzi di `BREAK`, le misure e i cambi di `LENGTHEN`, i messaggi; lunghezze e
  punti a una distanza dall'archivio dei casi di solid-space per
  `arc_length.hpp` e `spline.hpp`, citando il caso
  ([ADR 0030](../../adr/0030-solid-space-kernel-di-tecnigrafo.md), punto 14),
  e da `autocad-curve-modifica` (y 500–720), `autocad-break-lengthen` (B11,
  L3, L4, L8, L9, L15, L18) e `autocad-curve-modifica-3`
- **Dipende da:** PT3, PT4, PT18, RT22, Matleyx78/solid-space#388 (PS9),
  Matleyx78/solid-space#400 (PS13): i pacchetti della tappa gemella `ss-0.4` che
  realizzano le funzioni che usa (piano della 0.8.2, sezione 6)
- **Modulo:** `core` (i pezzi e i cambi) e `cmd` (i due comandi)
- **Da leggere:** [ADR 0060](../../adr/0060-curve-nei-comandi-di-modifica.md),
  punti 5, 6 e 8 (con la riga **Corretto:** di D15);
  [REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 3, punti 8–10 (N1–N3);
  le decisioni D12 e D15; in `third_party/solid-space` le intestazioni qui
  sotto; le schede [PT3](PT3-break.md), [PT4](PT4-lengthen.md) (le funzioni
  che questa estende) e [PT18](PT18-trim-extend.md) (`nearestPosition`,
  `partOf`, `extendTo` con ellissi e spline); `core/src/break.cpp`,
  `core/src/lengthen.cpp`, `cmd/src/commands/break_command.cpp`,
  `lengthen_command.cpp`

## Intestazioni di solid-space che usa

Il contratto accettato con gli ADR 0019–0023 di solid-space e rivisto in
[`[0.4-CS]` #333](https://github.com/Matleyx78/solid-space/issues/333), al
commit [`5ea4b19`](https://github.com/Matleyx78/solid-space/commit/5ea4b1966f629be4e4ce12fbc9be7c453190fcd3)
di `main` di solid-space (2026-12-02, #365):

- `arc_length.hpp`: `length` e `pointAtDistance` dell'ellisse e della spline,
  `MeasuredFrom`, `EllipseStation`, `SplineStation`;
- `spline.hpp`: `part` (attraverso `partOf` di PT18), `endpoints`.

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
- `core/include/tg/core/break.hpp`, `core/src/break.cpp` (catena PT3 → PT22)
- `core/include/tg/core/lengthen.hpp`, `core/src/lengthen.cpp` (catena PT4 →
  PT22)
- `core/src/solid_space_bridge.*` (file comune, se servono funzioni)
- `cmd/src/commands/break_command.cpp`, `cmd/src/commands/lengthen_command.cpp`
- `tests/core/break_test.cpp`, `tests/core/lengthen_test.cpp`,
  `tests/cmd/break_command_test.cpp`, `tests/cmd/lengthen_command_test.cpp`
  (le righe nuove)
- `tests/verifica/in-attesa/0.8.2-RT22.txt` (da cancellare)

## Cosa fare

### 1. `BREAK` (ADR 0060, punto 5)

`breakEntity` accetta `Ellipse` e `Spline` (cambia il commento):

- **I punti** si portano sull'oggetto con `nearestPosition` di PT18 (la
  proiezione di solid-space, con il parametro) e si ordinano con la regola N1,
  con il parametro al posto della stazione (per un arco d'ellisse
  `parameter − startParameter` portato in `[0, 2π)`); parametri uguali, `@`
  compreso, valgono come un punto solo.
- **Arco d'ellisse e spline aperta:** restano il pezzo dall'inizio al primo
  punto e quello dal secondo alla fine, con `partOf` (`Direct`); `@` divide in
  due pezzi che si toccano. Un pezzo vuoto o degenere non resta.
- **Ellisse intera:** come il cerchio, resta l'arco d'ellisse antiorario dal
  secondo punto al primo (`AcrossStart` quando il primo viene prima del
  secondo); due punti uguali (anche `@`): `Refused` con `Cannot break a
  closed, periodic curve at only one point.` (B1, B2 di
  `autocad-curve-modifica-3`), sulla giunzione e lontano da lei.
- **Spline chiusa:** si toglie il tratto dal primo al secondo punto nel verso
  della spline (B11 di `autocad-break-lengthen`): resta una spline aperta dal
  secondo al primo, con `partOf` (`AcrossStart` quando il primo viene prima
  del secondo); due punti uguali (anche `@`): `Refused` con lo stesso
  messaggio dell'ellisse intera (B3, B4).
- **I punti di passaggio** (D15, [DECISIONI.md](../../DECISIONI.md),
  2026-12-02): tutti e due i pezzi di una spline li perdono con
  `FitDataDrop::Edit` (`70` 1288, il secondo pezzo di `autocad-curve-modifica`
  a y 500). AutoCAD lascia al primo pezzo una parte dei punti di passaggio
  (B5), con nodi che non corrispondono più alla curva: Tecnigrafo no, e il
  riferimento di quel caso lo dice.
- Una spline che solid-space rifiuta (D12): `NotHandled`, che il comando scrive
  come `Object can't be broken`.

### 2. `LENGTHEN` (ADR 0060, punto 6)

- **`lengthOf`**: anche ellissi (intere e archi) e spline (aperte e chiuse),
  con `length()` di solid-space; una spline rifiutata `std::nullopt`.
  `includedAngleOf` resta degli archi: un arco d'ellisse non ha la riga
  dell'angolo (L3).
- **`lengthened`, arco d'ellisse** (`autocad-curve-modifica` a y 600–720 e
  `autocad-curve-modifica-3`, L1–L6):
  - *DElta*, *Percent*, *Total* in lunghezza: la lunghezza nuova `L'` (`L + Δ`,
    `L · p / 100`, il totale) si misura dall'estremo che resta, con
    `pointAtDistance(ellisse, from, L')`, che oltre l'arco continua
    sull'ellisse; il parametro nuovo (`EllipseStation::parameter`) prende il
    posto di quello dell'estremo `end`, bit per bit;
  - *DElta* *Angle* e *Total* *Angle* lavorano sul **parametro**, non
    sull'angolo polare. *DElta* `δ` (in radianti) allunga l'arco dalla parte
    dell'estremo `end`: alla fine `endParameter + δ` (L1), all'inizio
    `startParameter − δ`; un `δ` negativo lo accorcia. *Total* fa l'ampiezza
    del parametro uguale all'angolo, dall'estremo che resta: alla fine
    `startParameter + α` (L2), all'inizio `endParameter − α`;
  - un pezzo vuoto o degenere usa il ramo di `isDegenerate` definito da PT18;
  - un arco che passa per il parametro 0 si scrive come AutoCAD, con il
    parametro finale **maggiore di 2π** e la differenza uguale all'ampiezza
    (L6: `42` 6,928…), non riportato in `[0, 2π)`;
  - `L'` (o l'ampiezza) non maggiore di 0: `Results in zero length
    geometry.`. *DElta* *Angle* che porta l'ampiezza a 2π o oltre è `Refused`
    con `Invalid angle.`, come PT4 per l'arco (`autocad-lengthen-2`); *Total*
    *Angle* fuori da `(0°, 360°)` lo rifiuta già la domanda (PT4). `L'` oltre
    la lunghezza dell'ellisse intera (`length()` di un'ellisse con i parametri
    0 e 2π) non cambia niente e non dà messaggi (L5): l'esito è `Done` con
    l'entità com'era. Lo stesso silenzio vale solo per *DElta*, *Percent* e
    *Total* in lunghezza. Vicino al giro intero decide la fascia di
    `arc_length.hpp` (#341), e i casi non la impongono (L6 ne sta fuori: 66,1
    contro 67,0006).
- **`lengthened`, spline aperta:** *Total* `T` non maggiore di 0: `Refused`
  con `Results in zero length geometry.` (ADR 0060, punto 6), senza passare a
  `partOf` un tratto nullo; *Total* più corto: il punto a distanza `T`
  dall'estremo che resta (`pointAtDistance`), poi `partOf` con
  `FitDataDrop::Edit` (`70` 1288, *Total* su una spline di
  `autocad-curve-modifica`); *Total* uguale: niente cambia; *DElta*,
  *Percent*, *Total* più lungo: `Refused` con `Cannot LENGTHEN this object.`
  (L15).
- **Ellisse intera e spline chiusa:** `NotHandled` (si misurano, non si
  cambiano: L8, L9).
- **Il comando:** l'estremo più vicino al clic con la regola N2, sui punti di
  `endpoints()`; *DYnamic* su una spline: `Cannot LENGTHEN this object by
  dynamic point.` (L18); *DYnamic* su un arco d'ellisse: l'estremo va sul
  punto dell'ellisse **sulla retta dal centro al punto dato**, cioè con il
  parametro `robust::atan2` del punto nelle coordinate degli assi divise per i
  semiassi (L3: non il punto più vicino; L4: un punto sull'ellisse resta
  quello), calcolato da Tecnigrafo come il clic (regola N3). Se il punto è il
  centro, la direzione non esiste: `Refused`, messaggio `Cannot LENGTHEN this
  object by dynamic point.`, e nessuna modifica.

### 3. I messaggi

Dalle cronologie: `Cannot break a closed, periodic curve at only one point.`,
`Object can't be broken`, `Results in zero length geometry.`, `Cannot
LENGTHEN this object.`, `Cannot LENGTHEN this object by dynamic point.`; la
riga `Current length: …` di un arco d'ellisse senza `included angle` (L3 di
`autocad-break-lengthen`, le sei misure di `autocad-curve-modifica-3`).

## Regole della tappa che valgono qui

- N1–N3 con il parametro al posto della stazione: è la scelta di un clic, non
  una decisione (ADR 0035, punto 5).
- **D12** e **D15**, come sopra.
- File comuni: `core/src/solid_space_bridge.*`, `tests/CMakeLists.txt`.

## Test richiesti

- `break_test.cpp`: conserva l'ordine dei due ingressi sulle chiuse e usa
  l'ordine lungo curva solo per scegliere `AcrossStart`: ellisse con primo
  punto `3π/2` e secondo `π/2` conserva il semiarco `π/2→3π/2`, e prova anche
  l'ordine inverso; riconosce le due rappresentazioni della giunzione di una
  spline come la stessa posizione. Un arco d'ellisse e una spline aperta con due punti e con
  `@`; un'ellisse intera nei due ordini e con lo stesso punto (B1, B2); una
  spline chiusa con lo stesso punto (B3, B4); una spline chiusa (B11); i segnali dei
  due pezzi di una spline per passaggi (1288); una spline rifiutata.
- `lengthen_test.cpp`: `lengthOf` di L3, L4, L8, L9; un arco d'ellisse con
  *DElta*, *Percent*, *Total* dai due estremi, *DElta* *Angle* e *Total*
  *Angle* (L1, L2) dai due estremi e con `δ` positivo e negativo (un arco da
  50° a 160° di parametro, *DElta* *Angle* 23 all'inizio: l'inizio va a 27°),
  *Total* in lunghezza oltre il giro (L5: niente) e uno che passa per 0 (L6: parametro
  finale oltre 2π); *Total* 0 su una spline (il messaggio); una spline con *Total* più corto
  dai due estremi e più lungo (rifiuto); *DElta* su una spline (rifiuto).
- I comandi: le righe `Current length` di L3, L4, L8, L9; *DYnamic* su una
  spline; *DElta Angle* al giro e oltre segue il rifiuto dell'input di PT4,
  non il silenzio di L5; *DYnamic* dell'arco centro `(0,0)`, semiassi 10 e 5,
  parametri `π/3→2π/3`, con punto `(0,0)`, è `Refused`, mostra il messaggio e
  non cambia.

## Fatto quando

- I casi di RT22 passano.
- La CI è verde.

## Prova a secco dei riferimenti

```text
# casi/lengthen/curve-autocad/script.tgs
OPEN
ingresso.dxf
LENGTHEN
<clic su L3>
<clic su L4>
DE
4.2
<clic sull'arco d'ellisse di autocad-curve-modifica a y 600, vicino all'estremo della ricetta>

BREAK
<clic sull'arco d'ellisse a y 500>
F
<primo punto della ricetta>
<secondo punto della ricetta>
```

Righe da controllare: le righe `Current length` (L3, L4 alle quattro cifre; L9
con la lunghezza vera, non 82.5787: piano, «Note per le schede dopo il
contratto»); l'arco d'ellisse dopo *DElta*, *Percent* e *Total* (y 600–720 di
`autocad-curve-modifica.dxf`, letti con l'oracolo); i pezzi di `BREAK` a y 500
(il primo pezzo della spline senza punti di passaggio, D15, con una nota sul
caso); B11 di `autocad-break-lengthen`.

- **Strumenti:** righe di `main`; le righe `SPLINE` (PT7) ed `ELLIPSE` del
  rapporto; l'oracolo (PT2).
- **Dipendenze:** PT3, PT4, PT18, PT22; `main` per il resto.
- **Fonte:** `autocad-curve-modifica`, `autocad-break-lengthen` e
  `autocad-curve-modifica-3`, con le cronologie; lunghezze e punti
  dall'archivio dei casi di solid-space per `arc_length.hpp`.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** ADR 0060, punti 5 e 6; N1–N3; D12, D15.
