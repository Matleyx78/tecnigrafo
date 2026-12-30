# [0.8.6-PT7] `cmd` e `app`: `ZOOM`, `PAN`, `REGEN`

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.6-RT7]` (#…), agente codex
- **Dipende da:** PT4, RT7
- **Modulo:** `cmd` (con il disegno delle anteprime in `app`)
- **Da leggere:** [PT4](PT4-vista-comandi.md) (`ViewHost`); `render/include/tg/render/viewport.hpp`
  (`zoomToBox`, `kMinScale`, `kMaxScale`); la cronologia di `autocad-viste`

## File

- `cmd/include/tg/cmd/commands/view_commands.hpp`,
  `cmd/src/commands/view_commands.cpp`
- `app/src/builtin_actions.cpp` solo per far passare *Zoom Extents* dal comando
- `tests/cmd/view_commands_test.cpp`

## Cosa fare

1. **`ZOOM`** (alias `Z`), con la domanda della cronologia. Opzioni:

   | Opzione | Che cosa fa |
   |---|---|
   | due punti, o *Window* | mostra il rettangolo; un punto solo apre la finestra |
   | *Extents* | l'ingombro del disegno, con il margine di `zoomToBox` (5%; AutoCAD circa 1%) |
   | *All* | l'ingombro unito ai limiti del disegno (`$LIMMIN`, `$LIMMAX`), se il file li ha |
   | *Center* | un centro, poi l'altezza in unità (predefinita quella della vista) o un fattore `nX`: `2X` dimezza l'altezza |
   | *Object* | l'ingombro degli oggetti scelti |
   | *Previous* | la vista di prima, anche quando è uguale a quella corrente; senza, `No previous view saved.` e il comando finisce |
   | *Scale*, o un numero | il centro resta. `n`: la scala a cui i limiti (senza limiti, l'ingombro) riempiono la vista **senza margine**, per `n`; `nX` rispetto alla vista |

   *Dynamic*, *Real time* e il fattore `nXP` non ci sono: la domanda non li
   propone, e Invio finisce il comando senza cambiare la vista. Un fattore 0 o
   negativo: `Value must be positive and nonzero.`, e la domanda si ripete.
2. **`PAN`** (alias `P`; anche `-PAN`, `-P`): chiede il punto base o lo
   spostamento, poi il secondo punto, e sposta la vista (decisione D5). Con Invio
   al secondo punto il primo è lo spostamento.
3. **`REGEN`** (alias `RE`): scrive `Regenerating model.` e ridisegna. `ZOOM` non
   lo scrive mai: in AutoCAD dipende da quando rigenera.
4. Le scale restano fra `kMinScale` e `kMaxScale`; un rettangolo di area zero non
   cambia la vista. **Con un disegno vuoto** *Extents* e *All* mostrano i limiti,
   come AutoCAD; se il file non li ha, la vista non cambia.
5. Senza `ViewHost` (un runner da solo) i tre comandi scrivono `This command needs
   a view.` e finiscono.
6. **Fuori:** i comandi trasparenti (`'ZOOM`, decisione D6).

## Regole della tappa che valgono qui

- Richieste e messaggi in inglese, dalla cronologia di `autocad-viste` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- La vista non è una modifica: niente passi di annullamento, `drawing:` non diventa `modified`.
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- Un disegno vuoto con e senza limiti; due *Extents* di fila, poi due *Previous*.
- Ogni opzione con la vista 800×600 e con una più alta che larga; un ingombro
  che è un punto o una linea orizzontale; `0`, un numero negativo e `0X`
  rifiutati; Esc a metà; *Previous* dopo tre cambi.
- Con una `XLINE` nel disegno *Extents* non la conta (dopo PT13).

## Fatto quando

- I casi di RT7 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/viste/zoom-finestra/script.tgs
!view 0,0 1 800x600
LINE
0,0
100,50

ZOOM
0,0
100,50
!report
ZOOM
P
!report
```

Righe da controllare: `view:` nelle due sezioni.

- **Strumenti:** `view:` del rapporto, da PT4.
- **Dipendenze:** PT4.
- **Fonte:** il centro si confronta con `VIEWCTR` di `autocad-viste`. La scala si
  **calcola** da finestra e misure in pixel, perché il margine di *Extents* è
  nostro e la console di AutoCAD ha un'altra forma.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** `zoomToBox` in `viewport.hpp`.
