# [0.8.2-PT10] `core` e `cmd`: `SPLINE` per vertici di controllo

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.2-RT10]` (#…), agente claude, fascia leggera
- **Dipende da:** PT1 (revisione delle interfacce), PT6, PT7, RT10
- **Modulo:** `cmd` (il comando), più la costruzione in `core`
- **Da leggere:** [ADR 0058](../../adr/0058-spline.md), punti 4 e 5
  (decisioni D8 e, per `EXPLODE`, il punto 4); la cronologia in italiano di
  `autocad-spline-a-mano` (G1, G2) e quella di `autocad-spline-cv-a-mano`
  ([dxf-di-prova.md](dxf-di-prova.md); il secondo file è nella sezione 5 del
  piano, «File di prova che mancano», e deve essere pubblicato prima che RT10
  parta); [DECISIONI.md](../../DECISIONI.md), 2026-11-23, «Domande del testo di
  `-ATTDEF` (PT14)» (come si traduce una cronologia in italiano);
  `cmd/src/commands/ellipse_command.cpp` (un comando di disegno con opzioni e
  anteprima), `cmd/src/commands/explode_command.cpp`,
  `cmd/include/tg/cmd/command.hpp` (`CommandDefaults`); la scheda
  [PT6](PT6-spline-core.md); più avanti PT14 aggiunge allo stesso comando il
  metodo per punti di passaggio

## File

- `core/include/tg/core/spline.hpp`, `core/src/spline.cpp` (la costruzione)
- `cmd/include/tg/cmd/commands/spline_command.hpp`,
  `cmd/src/commands/spline_command.cpp` (nuovi)
- `cmd/src/commands/explode_command.cpp` (il messaggio su una spline)
- `cmd/include/tg/cmd/command.hpp` (file comune: *Method*, *Knots*, *Degree*
  che restano)
- `cmd/src/builtin_commands.cpp`, `cmd/CMakeLists.txt` (file comuni)
- `tests/core/spline_test.cpp`, `tests/cmd/spline_command_test.cpp` (nuovo),
  `tests/CMakeLists.txt` (file comune)

## Cosa fare

1. **La costruzione** (ADR 0058, punto 5):

   ```cpp
   /// The spline that SPLINE with Method CV makes of `points`, as AutoCAD
   /// does: the points are the control points, the knots uniform and clamped
   /// at both ends (0 repeated degree + 1 times, then 1, 2, …, then the last
   /// value repeated degree + 1 times), weights empty, flags kSplinePlanar;
   /// with `closed`, the closed spline of autocad-spline-cv-a-mano.
   /// Preconditions: 1 <= degree <= 10; points.size() >= 2.
   [[nodiscard]] Spline controlSpline(std::span<const Vec2> points, int degree, bool closed);
   ```

   - Aperta: G1 (grado 1, `0, 0, 1, 2, 3, 4, 4`) e le aperte di grado 2, 3 e 5
     di `autocad-spline-cv-a-mano`.
   - Chiusa: come i file. G2 (grado 1) comincia dall'ultimo punto dato e lo
     ripete in fondo; per i gradi 2 e 3 i punti di controllo, i nodi e il
     gruppo 70 del file a mano (con il valore scritto dopo la riapertura,
     come tutti i file pubblicati).
   - Con meno punti di quanti il grado ne chieda, quello che fa AutoCAD nel
     file a mano (il grado che scende, o il rifiuto).
2. **Il comando `SPLINE`** (alias `SPL`), con le richieste tradotte dalla
   cronologia in italiano con i nomi inglesi delle opzioni (decisione D8):
   - `Current settings: Method=CV   Degree=3` (con *Fit*:
     `Current settings: Method=Fit   Knots=Chord`), poi
     `Specify first point or [Method/Degree]:` (con *Fit*:
     `Specify first point or [Method/Knots]:`). *Object* resta fuori (ADR
     0058, punto 9), come *Parameter* in `ELLIPSE`.
   - *Method*: `Enter spline creation method [Fit/CV] <Fit>:` (la `<…>` è il
     metodo corrente); *Knots*: `Enter knot parameterization [Chord/Square
     root/Uniform] <Chord>:`; *Degree*: `Enter degree of spline <3>:`, da 1 a
     10, con il messaggio del file a mano fuori dall'intervallo. Ogni scelta
     riscrive la riga `Current settings` e la domanda del primo punto.
   - Per vertici: `Enter next point:` (il secondo), `Enter next point or
     [Undo]:` (il terzo), `Enter next point or [Close/Undo]:` (dal quarto),
     come la cronologia di G1 e G2. *Undo* toglie l'ultimo punto; *Close*
     chiude e finisce; Invio finisce. L'anteprima è la spline dei punti dati
     più il puntatore.
   - Metodo, parametrizzazione e grado restano per la `SPLINE` successiva
     (`SPLMETHOD`, `SPLKNOTS`, `SPLDEGREE` di AutoCAD, in `CommandDefaults`);
     all'avvio *Fit*, *Chord* e 3, come `acadiso.dwt`.
   - **Fino a PT14** il metodo per punti di passaggio non c'è: con *Fit* il
     primo punto scrive `The Fit method is not available yet.` e il comando
     finisce senza disegnare. PT14 toglie il messaggio; i casi di RT10 usano
     sempre `M` e `CV`, come la seduta a mano, quindi non cambiano.
   - Il risultato è una `SPLINE` nuova, in una transazione `Spline`, con le
     proprietà correnti.
3. **`EXPLODE` di una spline** non la cambia e scrive il messaggio di
   `autocad-break-lengthen` (ADR 0058, punto 4; «Cannot explode SPLINE» nella
   seduta della #921).
4. Il comando entra nel catalogo dei comandi; icona e voci le fa PT28.

## Regole della tappa che valgono qui

- Testi in inglese tradotti dalla cronologia in italiano (D8), con le parole
  chiave di AutoCAD (`M`, `K`, `D`, `F`, `CV`, `C`, `S`, `U`).
- Nessuna richiesta a solid-space: i punti dati sono già i punti di controllo.
- File comuni: `cmd/include/tg/cmd/command.hpp` (un campo per valore in
  `CommandDefaults`), `cmd/src/builtin_commands.cpp`, `cmd/CMakeLists.txt`,
  `tests/CMakeLists.txt`. `core/src/spline.cpp` e `spline_command.cpp` sono in
  catena (PT6 → PT10 → PT13; PT10 → PT14).

## Test richiesti

- `spline_test.cpp`: `controlSpline` dà G1 e G2 di `autocad-spline-a-mano` e
  le spline di `autocad-spline-cv-a-mano`, punti di controllo, nodi e segnali.
- `spline_command_test.cpp`: le sequenze di G1 e G2; *Degree* 0 e 11; *Undo*;
  Invio dopo due punti; i valori che restano; il messaggio con *Fit*; Esc a
  metà, che non crea niente.

## Fatto quando

- I casi di RT10 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/spline/vertici/script.tgs
SPLINE
M
CV
D
1
101.7,12.4
118.3,33.9
136.2,16.8
152.9,35.2
169.4,14.6

SPLINE
104.3,52.6
123.8,73.1
146.5,66.7
155.2,47.9
C
```

Righe da controllare: le due `SPLINE` del rapporto con i dati di G1 e G2 di
`autocad-spline-a-mano.dxf` letti con l'oracolo (G2 con l'ordine dei punti del
file); la cronologia con `Current settings: Method=CV   Degree=1` alla seconda
`SPLINE` (i valori restano) e le richieste del punto 2.

- **Strumenti:** righe normali su `main`; la riga `SPLINE` del rapporto (PT7)
  e dell'oracolo (PT2), in «Dipende da» di RT10 (strada **A**). Le fonti le
  aggiunge RT3.
- **Dipendenze:** PT6 (la spline nel modello), PT7 (il rapporto).
- **Fonte:** `autocad-spline-a-mano` e `autocad-spline-cv-a-mano`, con le
  cronologie in italiano tradotte come dice il punto 2; il messaggio di
  `EXPLODE` da `autocad-break-lengthen`.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** D8 (traduzione); ADR 0058, punto 5.
