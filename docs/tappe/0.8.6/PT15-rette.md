# [0.8.6-PT15] `cmd`: `XLINE` e `RAY`

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.6-RT15]` (#…), agente codex
- **Dipende da:** PT6, PT8, PT13, RT15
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
- `cmd/src/object_tracking.cpp` (solo *Prolungamento* e *Parallelo* con le rette)
- `tests/cmd/construction_line_commands_test.cpp`

## Cosa fare

1. **`XLINE`** (alias `XL`), con la domanda della cronologia:

   | Opzione | Che cosa fa |
   |---|---|
   | un punto | il punto base, poi un punto di passaggio dopo l'altro: una retta ciascuno |
   | *Hor*, *Ver* | orizzontale o verticale per ogni punto, direzione esatta |
   | *Ang* | un angolo scritto, o *Reference* rispetto a una linea scelta |
   | *Bisect* | vertice, punto d'inizio e punto di fine dell'angolo |
   | *Offset* | distanza o *Through*, un oggetto lineare, il lato |

2. **`RAY`:** punto d'inizio, poi un punto di passaggio dopo l'altro.
3. La direzione è lunga 1, come nel file di AutoCAD. Un punto di passaggio uguale
   alla base dà il messaggio della cronologia e la domanda resta.
4. **Un passo di annullamento per comando**, `Xline` e `Ray`; Esc tiene le rette
   già fatte (ADR 0015). *Undo* dentro il comando solo se la cronologia lo ha.
5. **Tracciamento:** una retta si può acquisire per *Parallelo* come una linea; non
   ha estremi da prolungare, tranne l'inizio del `RAY`.
6. **`LIST`**, per i tre tipi nuovi: del punto la posizione; delle rette punto base,
   vettore e angolo.
7. **`STRETCH`** per i tre tipi nuovi, come registrato in `autocad-stretch`: si
   spostano se la posizione o il punto base è dentro.
8. Grip e snap sono già in PT3: qui i casi li provano con il mouse.

## Regole della tappa che valgono qui

- Richieste e messaggi in inglese, dalla cronologia di `autocad-rette` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- Il lato di *Offset* e la bisettrice: il lato con solid-space, la bisettrice dalla
  somma dei due versori; con lati opposti la perpendicolare, come la cronologia.
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- Ogni opzione; *Bisect* con angolo piatto e nullo; *Offset* con il punto sulla
  retta; tre rette con Esc; una retta scelta con clic, finestra e attraversamento
  lontano dalla base; `ERASE` e `U`.
- `ZOOM` *Extents* con una linea e una retta (con PT7).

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

Domande: `entity`, `bbox`, `crosses` di ogni retta.

- **Strumenti:** le domande di PT13.
- **Dipendenze:** PT13 e i suoi riferimenti; la fonte `autocad-rette`.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** ADR 0064, punto 3.
