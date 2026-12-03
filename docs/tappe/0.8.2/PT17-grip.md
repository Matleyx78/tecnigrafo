# [0.8.2-PT17] `core`: grip della spline

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.2-RT17]` (#…), agente codex, fascia forte: i
  grip e le spline che escono dallo stiramento; con un grip di passaggio i
  valori dell'interpolazione dall'archivio dei casi di solid-space per
  `spline_fit.hpp`, citando il caso
  ([ADR 0030](../../adr/0030-solid-space-kernel-di-tecnigrafo.md), punto 14),
  e da `autocad-splinedit` (F10, V4, V6)
- **Dipende da:** PT13, PT15, RT17
- **Modulo:** `core`
- **Da leggere:** [ADR 0059](../../adr/0059-spline.md), punto 7; [ADR
  0034](../../adr/0034-grip.md), punti 4 e 5; le decisioni D11, D12 e D14 del
  piano; la scheda [PT15](PT15-splinedit-core.md) (`refittedSpline`,
  `splineWithControlPoint`); `core/include/tg/core/grips.hpp`,
  `core/include/tg/core/spline.hpp` (`gripPointsOf`, `moveGripOf` di PT5 e PT6)

## File

- `core/include/tg/core/spline.hpp`, `core/src/spline.cpp` (catena PT5 → PT6 →
  PT10 → PT13 → PT17)
- `docs/verifica/domande.md` (la riga `SPLINE` dei grip, se la tabella dei
  grip ha le righe per tipo)
- `tests/core/spline_grips_test.cpp` (nuovo), `tests/CMakeLists.txt` (file
  comune)
- `tests/verifica/in-attesa/0.8.2-RT17.txt` (da cancellare)

## Cosa fare

`gripPointsOf` e `moveGripOf` della spline (ADR 0059, punto 7), al posto di
quelli vuoti di PT6:

- **Una spline con punti di passaggio** (`fitInputOf` di PT14 dà un valore): un
  grip per punto di passaggio, in ordine. Portare il grip `i` in `target` è
  *Fit data* *Move*: `refittedSpline` con il punto `i` in `target` (F10 di
  `autocad-splinedit`).
- **Le altre:** un grip per punto di controllo, in ordine; su una spline
  chiusa con il primo punto uguale all'ultimo, uno solo per i due. Portare il
  grip `i` in `target` è *Move vertex*: `splineWithControlPoint` (V4, V6).
- `GripOutcome::Invalid` (la spline non cambia) quando la funzione di PT15 dà
  `std::nullopt`, il risultato non è `supported` oppure
  `acceptedBySolidSpace` non lo accetta.
- **D12**: una spline che solid-space rifiuta non ha grip, come prima del
  contratto.
- Le spline della geometria generata non hanno grip (come oggi per i tipi
  generati: i grip sono dell'entità).

## Regole della tappa che valgono qui

- Niente menu dei grip (ADR 0059, punto 9): aggiungere o togliere punti si fa
  con `SPLINEDIT`.
- Un grip di passaggio dà una spline per passaggi con la tolleranza che aveva:
  `refittedSpline` ne porta `fitByTecnigrafo`, e la scrittura segue D11 e D14
  (PT8).
- File comuni: `tests/CMakeLists.txt`; `docs/verifica/domande.md` solo per la
  riga `SPLINE`.

## Test richiesti

- `spline_grips_test.cpp`: i grip di S1 (punti di passaggio), di V3 (punti di
  controllo), di VC (chiusa: il primo una volta); lo stiramento di un grip di
  passaggio e di uno di controllo, con i segnali del file (F10, V4); un grip
  che dà dati rifiutati (`Invalid`); in particolare, per grado 1, nodi
  `0,0,1,1` e vertici `(0,0),(10,0)`, portare il secondo grip in `(0,0)` è
  `Invalid` e non cambia la spline; una spline rifiutata (nessun grip).

## Fatto quando

- I casi di RT17 passano.
- La CI è verde.

## Prova a secco dei riferimenti

```text
# casi/grip/spline/domande.tgq
; source: autocad-splinedit (le basi F e V, dal log dell'oracolo)
F = SPLINE degree=3 … (la base F copiata dal log dell'oracolo)
V = SPLINE degree=3 … (la base V copiata dal log dell'oracolo)
? grips F
? grips V
? grip F <primo punto di passaggio> <il punto di F10>
? grip V <primo punto di controllo> <il punto di V4>
```

Righe da controllare: i grip nell'ordine dei punti; le spline dopo lo
stiramento con i dati di F10 e V4 di `autocad-splinedit.dxf` letti con
l'oracolo (F10 entro l'errore dell'interpolazione, V4 bit per bit); una
chiusa (VC di `autocad-spline-vertici`): il primo grip una volta.

- **Strumenti:** `grips` e `grip` di `main`; la riga `SPLINE` delle domande
  (PT7).
- **Dipendenze:** PT15 e PT17; `main` per il resto.
- **Fonte:** `autocad-splinedit` (F10, V4, V6), `autocad-spline-vertici` (VC);
  l'interpolazione dall'archivio dei casi di solid-space.
- **Risposte condivise:** `grips` della spline passa da vuoto ai punti: i casi
  di RT8 e RT10 che lo chiedono si correggono qui, con `; cambia con #<PT17>`.
- **Regole già scritte:** ADR 0059, punto 7; ADR 0034, punti 4 e 5; D12.
