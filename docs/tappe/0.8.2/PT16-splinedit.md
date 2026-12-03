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
- **Dipende da:** PT15 (e con lui PT13 e PT14), PT21, RT16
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
   to Polyline/Undo/eXit] <eXit>:` per una spline con i punti di passaggio (`fitInputOf` dà un valore,
   D18), senza `Fit data/` per le altre; su una chiusa (`isClosed` di PT12) `Open`
   al posto di `Close` e senza `Join/` (`Enter an option [Open/Move
   vertex/Refine/rEverse/convert to Polyline/Undo/eXit] <eXit>:`,
   `autocad-splinedit-2`; seduta della #921, punto 3). Dopo *Close* o *Open*
   il menu si riscrive per la spline nuova. Ogni opzione cambia la spline
   subito, in una transazione `Splinedit` per tutto il comando; *Undo* annulla
   l'ultima opzione; *eXit* e Invio finiscono.
   - *Close*/*Open*: `closedSpline`/`openedSpline`. Nello stesso `SPLINEDIT`,
     *Open* dato immediatamente dopo *Close*, senza altre modifiche, ripristina
     la copia precedente cifra per cifra (`1A1`, `1A3`); ogni altro *Open* usa
     `openedSpline` (`1A4`, `1A7`). La copia speciale scade a ogni altra
     operazione e all'uscita dal comando.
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
     `Specify control vertex to delete:` (il punto di controllo più vicino al
     clic, a pari distanza il primo nell'ordine: decisione D16,
     [DECISIONI.md](../../DECISIONI.md), 2026-12-02;
     `splineWithoutControlPoint`; la domanda si ripete fino a Invio); *Elevate order* (l'ordine,
     `splineWithOrder`); *Move* come *Move vertex*; *Weight* (il peso del
     vertice corrente, `splineWithWeight`).
   - *rEverse*: `reversedSpline`.
   - *convert to Polyline*: `Specify a precision <10>:`, poi `polylineOf`;
     la `LWPOLYLINE` prende il posto della spline con le stesse proprietà
     (stesso id) e il comando finisce, come AutoCAD. La precisione data resta
     per il `SPLINEDIT` successivo, nella sessione (`CommandDefaults`): F4 la
     porta a 4 e F5 chiede `<4>`.
   - *Fit data* c'è nel menu quando la spline ha i punti di passaggio
     (`fitInputOf` di PT14 dà un valore). AutoCAD lo mostra anche su una
     spline con `kSplineFitMethod` ma senza punti (dopo *Kink*, o una `70`
     1288 letta da un file), perché tiene i punti nella sessione o li rifà
     dalla curva; Tecnigrafo no (decisione D18,
     [DECISIONI.md](../../DECISIONI.md), 2026-12-02). `Enter a fit data option
     [Add/Close/Delete/Kink/Move/Purge/Tangents/toLerance/eXit] <eXit>:`, e la
     domanda si ripete dopo ogni opzione fino a *eXit*, che torna al menu
     principale:
     - *Add* `Specify existing fit point on spline <exit>:` e i punti nuovi
       dopo di lui, come la cronologia (F7); sul **primo** punto di passaggio
       prima `Specify new point or [After/Before] <exit>:` (vista in una sonda
       di `autocad-splinedit-3`, non nella cronologia pubblicata: i casi non la
       usano); *Delete*, *Move* e *Tangents* come la cronologia
       (F8, F10, F12: `Specify start tangent or [System default]:`);
       *toLerance* `Enter fit tolerance <…>:` (F13); ognuno con
       `refittedSpline` (i nodi del metodo della spline, D18);
     - *Close* e *Open* del sottomenu: `closedSpline` e `openedSpline`; il
       sottomenu resta aperto e mostra *Open* al posto di *Close* (e il
       contrario); uscendo, il menu principale è quello della spline nuova
       (`autocad-splinedit-3`);
     - *Kink* `Specify a point on the spline <exit>:`: lo spigolo nel punto di
       passaggio più vicino al clic (a pari distanza il primo, D16),
       `kinkedSpline`. La spline non ha più punti di passaggio (`70` 1288,
       come F9), quindi il sottomenu si chiude e torna il menu principale,
       senza *Fit data*: uno spigolo per volta (D18; AutoCAD ne prende altri
       alla stessa domanda e torna al sottomenu);
     - *Purge* (`purgedSpline`) toglie i punti di passaggio e `kSplineFitMethod`
       (`70` 8) e torna al menu principale, senza *Fit data* (F11).
3. **Una spline che solid-space rifiuta** (D12): con il clic non si sceglie
   (PT13), ma può arrivare con *Last* (`L`) o con la sua id. Allora il comando
   scrive `Cannot edit this spline.` e torna a `Select spline:`, senza menu e
   senza chiamare `isClosed`, che vuole una spline accettata (PT12). Anche
   ogni `std::nullopt` di PT15 scrive lo stesso messaggio, non cambia la spline
   e non registra una modifica. Il
   messaggio è di Tecnigrafo: AutoCAD non crea spline così, quindi non ha una
   cronologia da copiare (ADR 0035, punto 23).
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
  opzioni; *eXit*; il menu senza *Fit data* e con *Open*; la precisione che
  resta fra due comandi; *Kink* che torna al menu principale senza *Fit
  data* (D18); una spline `70` 1288 letta dal file senza *Fit data* nel menu;
  *Kink* seguito da *Undo*, che ripristina i punti di passaggio e *Fit data*
  nel menu; *Close* e *Open* del sottomenu; *Refine* *Delete* con
  il clic alla stessa distanza da due vertici (il primo, D16); una spline
  rifiutata scelta con *Last* (il messaggio) e la stessa non scelta con il
  clic; *Close* seguito subito da *Open* ripristina `1A1` e `1A3` cifra per
  cifra, mentre `1A4` e `1A7` seguono `openedSpline`; la chiusa senza doppione
  del test PT15 scrive `Cannot edit this spline.`; spostamento degenere e peso
  `2000000` scrivono lo stesso messaggio e non cambiano la spline; *Undo* di
  *Join* ripristina anche tutte le entità assorbite;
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
  li confronta con questi file; F13, e F1 di `autocad-spline-cv-a-mano` fatta
  con `SPLINE` (da PT14), con la distanza dai punti di passaggio (D3, domanda
  `distance` di PT13).
- **Risposte condivise:** nessuna.
- **Regole già scritte:** ADR 0059, punto 6; D5, D12, D14, D16, D18; la
  tabella di PT15. Per D18 i casi di *Add* (F7) controllano i punti di
  passaggio e la curva che passa per loro, non i nodi; *Kink* controlla la
  spline dopo uno spigolo e il menu che torna.
