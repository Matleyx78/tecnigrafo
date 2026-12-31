# [0.8.6-PT15] `cmd`: `XLINE` e `RAY`

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.6-RT15]` (#…), agente codex
- **Dipende da:** PT6, PT7, PT8, PT13, RT15
- **Modulo:** `cmd`
- **Da leggere:** [ADR 0064](../../adr/0064-punti-e-rette-illimitate.md), punto 3;
  `core/include/tg/core/construction_line.hpp` (PT3);
  `cmd/src/commands/line_command.cpp`, `offset_command.cpp`; la cronologia di
  `autocad-rette`

## File

- `cmd/include/tg/cmd/commands/construction_line_commands.hpp`,
  `cmd/src/commands/construction_line_commands.cpp`, `cmd/src/list_text.cpp` (le
  righe di `LIST`, anche quella di `POINT`)
- `core/src/stretch.cpp` (i tre tipi nuovi)
- `cmd/include/tg/cmd/command_runner.hpp`, `cmd/src/command_runner.cpp` (solo la
  distanza dei grip)
- `cmd/src/object_tracking.cpp` (solo *Prolungamento* e *Parallelo* con le rette)
- `tests/cmd/construction_line_commands_test.cpp`,
  `tests/cmd/command_runner_test.cpp`

## Cosa fare

1. **`XLINE`** (alias `XL`), con la domanda della cronologia:

   | Opzione | Che cosa fa |
   |---|---|
   | un punto | il punto base, poi un punto di passaggio dopo l'altro: una retta ciascuno |
   | *Hor*, *Ver* | orizzontale o verticale per ogni punto, direzione esatta |
   | *Ang* | un angolo scritto, o *Reference* rispetto a una linea scelta; poi un punto di passaggio dopo l'altro |
   | *Bisect* | vertice, punto d'inizio, poi un punto di fine dopo l'altro: una retta ciascuno, con la base nel vertice |
   | *Offset* | distanza o *Through*, un oggetto lineare, il lato; poi un altro oggetto. Con la distanza la base è quella dell'oggetto spostata di lato; con *Through* è il punto dato |

2. **`RAY`:** punto d'inizio, poi un punto di passaggio dopo l'altro.
3. La direzione è lunga 1, come nel file di AutoCAD. Un punto di passaggio uguale
   alla base dà `*Invalid*` e la domanda resta.
4. **Un passo di annullamento per comando**, `Xline` e `Ray`; Esc tiene le rette
   già fatte (ADR 0015). *Undo* dentro il comando non c'è, come in AutoCAD.
5. **Tracciamento:** una retta si può acquisire per *Parallelo* come una linea; non
   ha estremi da prolungare, tranne l'inizio del `RAY`.
6. **`LIST`**, per i tre tipi nuovi: del punto la posizione (`at point`); delle rette
   `base point`, `unit direction` e `angle in XY plane` (`autocad-misure`, L11–L13).
7. **`STRETCH`** per i tre tipi nuovi, come registrato in `autocad-stretch`: si
   spostano se la posizione o il punto base è dentro.
8. **I grip della direzione.** Punti e spostamenti sono in PT3; qui il runner dà la
   distanza, uguale per `grips()` e per il clic: un decimo dell'altezza della vista
   (`heightPixels · unitsPerPixel / 10` di `ViewHost`; 1 senza vista), **presa quando
   l'oggetto entra nella selezione**. Zoom e spostamenti dopo non la cambiano: i grip
   restano fermi sul disegno, come in AutoCAD, e si ricalcolano scegliendo di nuovo
   l'oggetto. Per il `RAY` la distanza non è stata misurata: vale la stessa regola.
9. Gli snap sono già in PT3: qui i casi li provano con il mouse.

## Regole della tappa che valgono qui

- Richieste e messaggi in inglese, dalla cronologia di `autocad-rette` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- Il lato di *Offset* e la bisettrice: il lato con solid-space, la bisettrice dalla
  somma dei due versori; con lati opposti la perpendicolare, 90° in senso antiorario
  dal lato del punto d'inizio (160° e 340° danno 250°); con lati uguali la retta
  lungo i due punti.
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- Ogni opzione; *Bisect* con angolo piatto e nullo; *Offset* con il punto sulla
  retta; tre rette con Esc; una retta scelta con clic, finestra e attraversamento
  lontano dalla base; `ERASE` e `U`.
- I grip di una `XLINE` con due altezze della vista; zoom dopo la scelta; il clic su
  quello opposto; quello del `RAY`.
- `ZOOM` *Extents* con una linea e una retta, e con sole rette: le rette non contano
  ([PT7](PT7-zoom-pan-regen.md)).

## Fatto quando

- I casi di RT15 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/rette/xline-opzioni/script.tgs
XLINE
0,0
10,10
-10,10

XLINE
B
0,0
10,0
0,10

!report
```

Righe da controllare, in `entities:` del rapporto: `base=` e `direction=` di ogni
`XLINE`. Le domande (`entity`, `bbox`, `crosses`) si fanno sulla fonte `autocad-rette`.

```text
# casi/viste/zoom-estensioni-con-retta/script.tgs
!view 0,0 1 800x600
LINE
0,0
100,50

XLINE
500,500
600,700

ZOOM
E
!report
```

Righe da controllare: `view:` è quella della sola linea, con centro `50,25`.

- **Strumenti:** le domande di PT13; `view:` del rapporto, da PT4.
- **Dipendenze:** PT13 e i suoi riferimenti; PT7 per `ZOOM`, che anche RT15 aspetta; la
  fonte `autocad-rette`.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** ADR 0064, punto 3.
