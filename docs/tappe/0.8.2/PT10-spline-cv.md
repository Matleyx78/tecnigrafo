# [0.8.2-PT10] `core` e `cmd`: `SPLINE` per vertici di controllo

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.2-RT10]` (#…), agente claude, fascia leggera
- **Dipende da:** PT1 (revisione delle interfacce), PT6, PT7, PT9, RT10
- **Modulo:** `cmd` (il comando), più la costruzione in `core`
- **Da leggere:** [ADR 0059](../../adr/0059-spline.md), punti 4 e 5
  (e, per `EXPLODE`, il punto 4); la cronologia in inglese di
  `autocad-spline-cv-a-mano` (fatto a mano in AutoCAD LT 2026: C1–C7) e i
  dati di G1 e G2 di `autocad-spline-a-mano`
  ([dxf-di-prova.md](dxf-di-prova.md), «Nei file pubblicati dopo il piano»);
  [DECISIONI.md](../../DECISIONI.md), 2026-12-01, «Richieste vere della
  `SPLINE`, grado corrente e N1»;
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

1. **La costruzione** (ADR 0059, punto 5):

   ```cpp
   /// The spline that SPLINE with Method CV makes of `points`, as AutoCAD
   /// does: the points are the control points, the knots uniform and clamped
   /// at both ends (0 repeated degree + 1 times, then 1, 2, …, then the last
   /// value repeated degree + 1 times), weights empty, flags kSplinePlanar;
   /// with `closed`, the uniform periodic B-spline of the points taken in a
   /// ring, written clamped as AutoCAD writes it. A degree above
   /// points.size() - 1 becomes points.size() - 1, as AutoCAD does without a
   /// message. Preconditions: 1 <= degree <= 10; points.size() >= 2.
   [[nodiscard]] Spline controlSpline(std::span<const Vec2> points, int degree, bool closed);
   ```

   - Aperta: G1 (grado 1, `0, 0, 1, 2, 3, 4, 4`), C1, C2 e C3 (gradi 2, 3 e
     5).
   - Chiusa: la B-spline periodica uniforme dei punti presi in anello, scritta
     agganciata agli estremi con l'inserimento di nodi di Boehm sui nodi
     uniformi: `n + grado` punti di controllo, il primo uguale all'ultimo, nodi
     `0` ripetuto grado + 1 volte, `1 … n − 1`, `n` ripetuto grado + 1 volte.
     Sono solo medie pesate dei punti dati. La giunta (primo e ultimo punto
     di controllo) è il punto della curva al nodo che dipende dagli ultimi
     `grado` punti dati: nel grado 1 `P[n−1]` (G2), nel grado 2
     `(P[n−2] + P[n−1]) / 2` (C5: 147,95; 100,15), nel grado 3
     `(P[n−3] + 4·P[n−2] + P[n−1]) / 6` (C4: 54,6667; 99,9333). Seguono gli
     altri punti di controllo della conversione e, in mezzo, i punti dati da
     `P[n−1]` in poi, in anello (C4: …, P[4], P[0], P[1], P[2], …; C5: S,
     P[3], P[0], P[1], P[2], S). Il
     gruppo 70 è quello di LT 2026, `2059` (chiusa e periodica, più il bit
     2048 che il modello conserva senza nome); G2 di AutoCAD 2021 ha `9` dopo
     la riapertura: fa fede la versione più recente.
   - Grado più alto dei punti meno uno: il grado scende, senza messaggio (C6:
     grado 5 con 4 punti dà grado 3).
2. **Il comando `SPLINE`** (alias `SPL`), con le richieste della cronologia di
   `autocad-spline-cv-a-mano`, in inglese (AutoCAD LT 2026):
   - `Current settings: Method=CV   Degree=3` (con *Fit*:
     `Current settings: Method=Fit   Knots=Chord`), poi
     `Specify first point or [Method/Degree]:` (con *Fit*:
     `Specify first point or [Method/Knots]:`). *Object* resta fuori (ADR
     0059, punto 9), come *Parameter* in `ELLIPSE`.
   - *Method*: `Enter spline creation method [Fit/CV] <Fit>:` (la `<…>` è il
     metodo corrente); *Knots*: `Enter knot parameterization [Chord/Square
     root/Uniform] <Chord>:`; *Degree*: `Enter degree of spline <3>:`, da 1 a
     10. Un intero fuori dall'intervallo (0, 11) ripete la domanda **senza
     messaggio**, come LT; un valore che non è un intero dà `Requires an
     integer between -32768 and 32767, or option keyword.`. La domanda usa
     `PromptKind::Name`, così anche un token non numerico arriva al comando:
     il comando interpreta l'intero e produce la stessa diagnosi sia per `2.5`
     sia per `C`, invece di lasciare al runner `Requires a number.`. Il grado
     uguale a
     quello corrente si accetta come gli altri: LT lo rifiuta e ripete la
     domanda, e Tecnigrafo non lo copia (DECISIONI.md, 2026-12-01). Ogni
     scelta riscrive la riga `Current settings` e la domanda del primo
     punto.
   - Per vertici: `Enter next point:` (il secondo), `Enter next point or
     [Undo]:` (il terzo), `Enter next point or [Close/Undo]:` (dal quarto),
     come la cronologia di C1–C7. *Undo* toglie l'ultimo punto (C7); *Close*
     chiude e finisce, senza altre domande; Invio finisce. L'anteprima è la spline dei punti dati
     più il puntatore.
   - Metodo, parametrizzazione e grado restano per la `SPLINE` successiva
     (`SPLMETHOD`, `SPLKNOTS`, `SPLDEGREE` di AutoCAD, in `CommandDefaults`);
     all'avvio *Fit*, *Chord* e 3, come `acadiso.dwt`.
   - **Fino a PT14** il metodo per punti di passaggio non c'è: con *Fit* il
     primo punto scrive `The Fit method is not available yet.` e il comando
     finisce senza disegnare. PT14 toglie il messaggio; i casi di RT10 usano
     sempre `M` e `CV`, come la seduta a mano, quindi non cambiano. *Knots*
     cambia già il valore che resta, e la riga `Current settings` lo mostra
     (le richieste di *Fit* sono di PT14).
   - Il risultato è una `SPLINE` nuova, in una transazione `Spline`, con le
     proprietà correnti.
3. **`EXPLODE` di una spline** non la cambia e scrive `Cannot explode SPLINE`
   (ADR 0059, punto 4; `autocad-break-lengthen`, E1).
4. Il comando entra nel catalogo dei comandi; icona e voci le fa PT28.

## Regole della tappa che valgono qui

- Testi in inglese dalla cronologia di LT 2026, con le parole chiave di
  AutoCAD (`M`, `K`, `D`, `F`, `CV`, `C`, `S`, `U`).
- Nessuna richiesta a solid-space: i punti dati sono i punti di controllo, o
  loro medie pesate per la chiusa.
- File comuni: `cmd/include/tg/cmd/command.hpp` (un campo per valore in
  `CommandDefaults`), `cmd/src/builtin_commands.cpp`, `cmd/CMakeLists.txt`,
  `tests/CMakeLists.txt`. `core/src/spline.cpp` e `spline_command.cpp` sono in
  catena (PT6 → PT10 → PT13; PT10 → PT14).

## Test richiesti

- `spline_test.cpp`: `controlSpline` dà G1 di `autocad-spline-a-mano` e C1–C6
  di `autocad-spline-cv-a-mano` (punti di controllo entro l'arrotondamento,
  nodi e segnali esatti), e G2 con il segnale `2059`.
- `spline_command_test.cpp`: le sequenze di C1, C4 e C7 (gradi 0 e 11 senza
  messaggio, *Undo*); il grado uguale a quello corrente accettato; `2.5` e
  `C` con `Requires an integer between -32768 and 32767, or option keyword.`,
  oltre a 0 e 11; Invio dopo due punti; l'anteprima dopo il primo vertice,
  muovendo il puntatore, disegnata tramite PT9; i
  valori che restano; il messaggio con
  *Fit*; Esc a metà, che non crea niente.

## Fatto quando

- I casi di RT10 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/spline/vertici/script.tgs
SPLINE
M
CV
D
2
12.4,11.7
27.9,38.2
44.6,15.3
61.8,41.9
78.3,19.6

SPLINE
D
3
14.7,72.3
39.8,63.4
71.2,79.6
58.3,104.7
23.6,101.2
C
```

Righe da controllare: le due `SPLINE` del rapporto con i dati di C1 e C4 di
`autocad-spline-cv-a-mano.dxf` letti con l'oracolo; la cronologia con
`Current settings: Method=CV   Degree=2` alla seconda `SPLINE` (i valori
restano) e le richieste del punto 2. In altri casi: C6 (grado che scende), C7
(gradi 0 e 11, *Undo*), C5 e G2.

- **Strumenti:** righe normali su `main`; la riga `SPLINE` del rapporto (PT7)
  e dell'oracolo (PT2), in «Dipende da» di RT10 (strada **A**). Le fonti le
  aggiunge RT3.
- **Dipendenze:** PT6 (la spline nel modello), PT7 (il rapporto).
- **Fonte:** `autocad-spline-cv-a-mano` (cronologia in inglese) e i dati di
  G1 e G2 di `autocad-spline-a-mano`; il messaggio di `EXPLODE` da
  `autocad-break-lengthen`.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** ADR 0059, punto 5; DECISIONI.md, 2026-12-01 (il
  grado corrente).
