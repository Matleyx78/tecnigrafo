# [0.8.2-PT16] `cmd`: `SPLINEDIT`

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.2-RT16]` (#…), agente claude, fascia forte: le
  sequenze del comando e le spline che escono, opzione per opzione; i valori
  geometrici delle costruzioni dall'archivio dei casi di solid-space, citando
  il caso ([ADR 0030](../../adr/0030-solid-space-kernel-di-tecnigrafo.md),
  punto 14), e da `autocad-splinedit` e `autocad-splinedit-2`
- **Dipende da:** PT15, PT21, RT16
- **Modulo:** `cmd`
- **Da leggere:** [ADR 0059](../../adr/0059-spline.md), punto 6; la decisione
  D5 e D12 del piano; la scheda [PT15](PT15-splinedit-core.md) (le operazioni)
  e [PT21](PT21-join.md) (`joinIntoSpline`); la cronologia di
  `autocad-splinedit.txt` (le richieste, in inglese); `cmd/src/commands/pedit_command.cpp`
  (un comando di modifica a menu, con *Undo* interno), `cmd/src/commands/join_command.cpp`

## File

- `cmd/src/commands/splinedit_command.cpp`, `cmd/src/commands/splinedit_command.hpp`
  (nuovi)
- `cmd/src/builtin_commands.cpp`, `cmd/src/command_descriptions.cpp`,
  `cmd/CMakeLists.txt` (file comuni)
- `tests/cmd/splinedit_command_test.cpp` (nuovo), `tests/CMakeLists.txt` (file
  comune)
- `tests/verifica/in-attesa/0.8.2-RT16.txt` (da cancellare)

## Cosa fare

`SPLINEDIT` (alias `SPE`) con le richieste della versione da riga di comando
di AutoCAD 2021, come la cronologia di `autocad-splinedit` (D5):

1. `Select spline:` (domanda `Object`). Un oggetto che non è una spline:
   `Object selected is not a spline.` e la domanda si ripete; Invio finisce
   senza cambiare niente (`autocad-splinedit-2`, LN).
2. Il menu: `Enter an option [Fit data/Close/Join/Move vertex/Refine/rEverse/convert
   to Polyline/Undo/eXit] <eXit>:` per una spline con punti di passaggio,
   senza `Fit data/` per le altre; su una chiusa `Open` al posto di `Close`
   e senza `Join/` (`Enter an option [Open/Move vertex/Refine/rEverse/convert
   to Polyline/Undo/eXit] <eXit>:`, `autocad-splinedit-2`; seduta della #921,
   punto 3). Dopo *Close* o *Open* il menu si riscrive per la spline nuova. Ogni opzione cambia la spline subito, in una
   transazione `Splinedit` per tutto il comando; *Undo* annulla l'ultima
   opzione; *eXit* e Invio finiscono.
   - *Close*/*Open*: `closedSpline`/`openedSpline`.
   - *Join*: `Select any open curves to join to source:` (la domanda di
     AutoCAD per `JOIN` con una spline come sorgente, ADR 0060, punto 4), poi
     `joinIntoSpline` di PT21 con la spline come sorgente (J5 di
     `autocad-curve-modifica-2`, F3 di `autocad-splinedit`).
   - *Move vertex*: `Specify new location or [Next/Previous/Select
     point/eXit] <N>:` sul vertice corrente, che parte dal primo ed è segnato
     nell'anteprima; il vertice corrente all'inizio è il punto 0 (su una
     chiusa la giunzione, `1A6`); `splineWithControlPoint`.
   - *Refine*: `Enter a vertex editing option [Add/Delete/Elevate
     order/Move/Weight/eXit] <eXit>:`; *Add* `Specify a point on the spline
     <exit>:` (`splineWithKnotAt`, la domanda si ripete); *Delete*
     `Specify control vertex to delete:` (il punto più vicino al clic,
     `splineWithoutControlPoint`; la domanda si ripete fino a Invio); *Elevate order* (l'ordine,
     `splineWithOrder`); *Move* come *Move vertex*; *Weight* (il peso del
     vertice corrente, `splineWithWeight`).
   - *rEverse*: `reversedSpline`.
   - *convert to Polyline*: `Specify a precision <10>:`, poi `polylineOf`;
     la `LWPOLYLINE` prende il posto della spline con le stesse proprietà
     (stesso id) e il comando finisce, come AutoCAD.
   - *Fit data*: `Enter a fit data option
     [Add/Close/Delete/Kink/Move/Purge/Tangents/toLerance/eXit] <eXit>:`; *Add*
     `Specify existing fit point on spline <exit>:` e i punti nuovi dopo di
     lui, come la cronologia (F7); *Delete*, *Move* e *Tangents* come la
     cronologia (F8, F10, F12: `Specify start tangent or [System default]:`);
     *toLerance* `Enter fit tolerance <…>:` (F13); ognuno con
     `refittedSpline`; *Kink* (`kinkedSpline`) e *Purge* (`purgedSpline`)
     tolgono i punti di passaggio e chiudono il sottomenu, che non c'è più.
3. Una spline che solid-space rifiuta (D12): `Select spline:` la accetta, ogni
   opzione che chiede una costruzione la rifiuta con il messaggio dell'operazione
   non riuscita (ADR 0035, punto 23) e lascia la spline com'è.
4. Il comando entra nel catalogo dei comandi; icona e voci le fa PT28.

## Regole della tappa che valgono qui

- **D5**: le richieste della versione da riga di comando, in inglese, dalla
  cronologia; nessuna traduzione.
- **D12**: niente costruzioni su una spline rifiutata.
- File comuni: `cmd/src/builtin_commands.cpp`, `cmd/src/command_descriptions.cpp`,
  `cmd/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- `splinedit_command_test.cpp`: ogni opzione del menu principale, di *Fit
  data* e di *Refine*, con la sequenza della cronologia; *Undo* dopo due
  opzioni; *eXit*; il menu senza *Fit data* e con *Open*; una spline rifiutata;
  `Esc` a metà, che lascia le opzioni già fatte (ADR 0035, punto 21).

## Fatto quando

- I casi di RT16 passano.
- La CI è verde.

## Prova a secco dei riferimenti

```text
# casi/splinedit/autocad/script.tgs
OPEN
ingresso.dxf
SPLINEDIT
<la base F>
C
X
SPLINEDIT
<la base V>
R
E
6
X
X
```

Righe da controllare: le `SPLINE` dopo ogni `SPLINEDIT`, con i dati di F1 e V3
di `autocad-splinedit.dxf` letti con l'oracolo; la cronologia con i menu.
L'`ingresso.dxf` ha le due basi del file (F e V) nei punti della ricetta; un
caso per ogni opzione della tabella di PT15, con la sua base, e i casi di
`autocad-splinedit-2`.

- **Strumenti:** righe di `main`; la riga `SPLINE` del rapporto (PT7) e
  dell'oracolo (PT2); `LWPOLYLINE` per *convert to Polyline*.
- **Dipendenze:** PT15, PT16, PT21 (*Join*); `main` per il resto.
- **Fonte:** `autocad-splinedit` (cronologia e risultati) e
  `autocad-splinedit-2`; i valori delle costruzioni (chiusura, interpolazione,
  nodo inserito, grado, polilinea) dall'archivio dei casi di solid-space, che
  li confronta con questi file; F13 con la distanza dai punti di passaggio
  (D3).
- **Risposte condivise:** nessuna.
- **Regole già scritte:** ADR 0059, punto 6; D5, D12, D14; la tabella di PT15.
