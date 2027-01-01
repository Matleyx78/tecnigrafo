# [0.8.6-PT7] `cmd` e `app`: `ZOOM`, `PAN`, `REGEN`

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.6-RT7]` (#…), agente codex
- **Dipende da:** PT1, PT4, RT7
- **Modulo:** `cmd` (con una funzione in `core` e una in `io`, e l'attacco in `render` e `app`)
- **Da leggere:** [PT4](PT4-vista-comandi.md) (`ViewHost`); `render/include/tg/render/viewport.hpp`
  (`zoomToBox`, `kMinScale`, `kMaxScale`); `io/src/block_import.cpp` (`insertionBase()`:
  una variabile letta dall'intestazione conservata);
  [ARCHITETTURA.md](../../ARCHITETTURA.md) (chi può includere chi); la cronologia di
  `autocad-viste`

## File

- `cmd/include/tg/cmd/commands/view_commands.hpp`,
  `cmd/src/commands/view_commands.cpp`
- `core/include/tg/core/view_fit.hpp`, `core/src/view_fit.cpp` (nuovi),
  `render/include/tg/render/viewport.hpp`, `render/src/viewport.cpp` (`zoomToBox` chiama
  la funzione comune)
- `io/include/tg/io/drawing_limits.hpp`, `io/src/drawing_limits.cpp` (nuovi)
- `core/CMakeLists.txt`, `io/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)
- `app/src/builtin_actions.cpp` solo per far passare *Zoom Extents* dal comando
- `tests/cmd/view_commands_test.cpp`; `tests/core/view_fit_test.cpp`,
  `tests/io/drawing_limits_test.cpp` (nuovi)

## Cosa fare

1. **Il calcolo della vista, uno solo per i due livelli.** Oggi sta in
   `Viewport::zoomToBox`, in `render`, da cui `cmd` e il livello 1 non dipendono. Passa in
   `core`, e lo chiamano `Viewport` e `ZOOM`:

   ```cpp
   /// The scale limits of a view, in pixels per drawing unit.
   inline constexpr double kMinViewScale = 1e-9;
   inline constexpr double kMaxViewScale = 1e9;
   /// Center and scale of a view.
   struct FittedView {
       Vec2 center;
       double pixelsPerUnit{1.0};  ///< clamped to the limits above
   };
   /// The view that shows `box` in widthPixels x heightPixels, leaving
   /// `marginFraction` of free space on every side. A box that is a point keeps
   /// `pixelsPerUnit`. std::nullopt for an empty box.
   [[nodiscard]] std::optional<FittedView> fittedView(const BBox& box, double widthPixels,
                                                      double heightPixels, double marginFraction,
                                                      double pixelsPerUnit);
   ```

   `Viewport::kMinScale` e `kMaxScale` prendono i due valori di qui, e `zoomToBox` dà gli
   stessi risultati di oggi. **Attenzione alle unità:** `Viewport` e `FittedView` hanno i
   pixel per unità, `ViewArea` di PT4 le unità per pixel, cioè l'inverso. Il comando
   converte quando legge la vista e quando chiama `setView()`.
2. **I limiti del disegno.** `$LIMMIN` e `$LIMMAX` sono gruppi dell'intestazione
   conservata (`Document::raw()`) e lì restano. Li legge una funzione di `io`, che `cmd`
   può usare:

   ```cpp
   /// $LIMMIN and $LIMMAX of the header kept as read (docs/adr/0018). Read only.
   /// std::nullopt when one is missing, repeated or not a number, or when they
   /// enclose no area.
   [[nodiscard]] std::optional<core::BBox> drawingLimits(const core::RawDrawing& raw);
   ```

   Un disegno nuovo non ha intestazione conservata, quindi non ha limiti.
3. **`ZOOM`** (alias `Z`), con la domanda della cronologia. Opzioni:

   | Opzione | Che cosa fa |
   |---|---|
   | due punti, o *Window* | mostra il rettangolo, senza margine; un punto solo apre la finestra |
   | *Extents* | l'ingombro del disegno, con il margine di oggi di `zoomToBox` (5%; AutoCAD circa 1%) |
   | *All* | l'ingombro unito ai limiti del disegno (punto 2), se il file li ha, con lo stesso margine |
   | *Center* | un centro, poi l'altezza in unità (predefinita quella della vista) o un fattore `nX`: `2X` dimezza l'altezza |
   | *Object* | l'ingombro degli oggetti scelti |
   | *Previous* | la vista di prima, anche quando è uguale a quella corrente; senza, `No previous view saved.` e il comando finisce |
   | *Scale*, o un numero | il centro resta. `n`: la scala a cui i limiti (senza limiti, l'ingombro) riempiono la vista **senza margine**, per `n`; `nX` rispetto alla vista |

   *Dynamic*, *Real time* e il fattore `nXP` non ci sono: la domanda non li
   propone, e Invio finisce il comando senza cambiare la vista. Un fattore 0 o
   negativo: `Value must be positive and nonzero.`, e la domanda si ripete.
4. **`PAN`** (alias `P`; anche `-PAN`, `-P`): chiede il punto base o lo
   spostamento, poi il secondo punto, e sposta la vista (decisione D5). Con Invio
   al secondo punto il primo è lo spostamento.
5. **`REGEN`** (alias `RE`): scrive `Regenerating model.` e ridisegna. `ZOOM` non
   lo scrive mai: in AutoCAD dipende da quando rigenera.
6. Le scale restano fra `kMinViewScale` e `kMaxViewScale`. Una finestra indicata
   dall'utente, con due punti o con *Window*, lascia la vista com'è se ha area
   zero. *Extents*, *Object* e *All* senza limiti inquadrano anche un ingombro
   di area zero: `fittedView` centra il punto mantenendo la scala, oppure calcola
   la scala lungo l'unica dimensione non nulla. **Con un disegno vuoto**
   *Extents* e *All* mostrano i limiti, come AutoCAD; se il file non li ha, la
   vista non cambia.
7. Senza `ViewHost` (un runner da solo) i tre comandi scrivono `This command needs
   a view.` e finiscono.
8. **Fuori:** i comandi trasparenti (`'ZOOM`, decisione D6). `ZOOM` *Extents* con una
   retta nel disegno lo prova [PT15](PT15-rette.md), perché qui le rette non si leggono
   ancora.

## Regole della tappa che valgono qui

- Richieste e messaggi in inglese, dalla cronologia di `autocad-viste` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- La vista non è una modifica: niente passi di annullamento, `drawing:` non diventa `modified`.
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- Un disegno vuoto con e senza limiti; due *Extents* di fila, poi due *Previous*.
- Ogni opzione con la vista 800×600 e con una più alta che larga; un ingombro
  che è un punto o una linea orizzontale; `0`, un numero negativo e `0X`
  rifiutati; Esc a metà; *Previous* dopo tre cambi.
- Con una vista 800×600 e solo la linea `(0,0)–(100,0)`, *Extents* e *All*
  senza limiti danno centro `(50,0)` e scala `7,2` pixel per unità con il margine
  del 5%. *Object* inquadra la stessa linea quando è l'unico oggetto scelto.
  Con il solo `POINT` in `(5,5)`, i tre modi centrano `(5,5)` e conservano la
  scala. Con gli stessi due estremi della linea, `ZOOM` da due punti e *Window*
  lasciano la vista com'è.
- `fittedView` con una vista larga e una alta, ai due limiti di scala, con un rettangolo
  vuoto e uno ridotto a un punto; i test di oggi di `Viewport` restano uguali.
- `drawingLimits` con i due valori, con uno solo, con uno non numerico, con un'area nulla,
  senza intestazione.

## Fatto quando

- I casi di RT7 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/viste/zoom-finestra/script.tgs
!view 0,0 1 800x600
ZOOM
12.6,9.3
98.4,61.7
!report
ZOOM
W
151.2,22.8
223.9,84.1
!report
ZOOM
P
!report
```

Righe da controllare: `view:` nelle tre sezioni. Le finestre sono le prime due di
`autocad-viste`, con centro `55.5,35.5` e `187.55,53.45`; *Previous* torna alla prima.

- **Strumenti:** `view:` del rapporto, da PT4.
- **Dipendenze:** PT4.
- **Fonte:** il centro si confronta con `VIEWCTR` di `autocad-viste`. La scala si
  **calcola** da finestra e misure in pixel, perché la console di AutoCAD ha un'altra
  forma (942 × 534) e il margine di *Extents* è nostro: in unità per pixel è la più grande
  fra larghezza / 800 e altezza / 600, senza margine per una finestra.
- **Risposte condivise:** nessuna. RT7 non apre `autocad-viste`, che contiene una `XLINE`
  e un `RAY`: i casi che servono hanno un `ingresso.dxf` scritto a mano, con i limiti e
  senza i tre tipi nuovi, così PT13 non li cambia.
- **Regole già scritte:** `zoomToBox` in `viewport.hpp`.
