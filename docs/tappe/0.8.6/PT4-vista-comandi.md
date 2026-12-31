# [0.8.6-PT4] `cmd` e `script`: la vista per i comandi e `view:` nel rapporto

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: strumento di verifica, che i RT usano; test di unità
- **Dipende da:** PT2
- **Modulo:** `cmd` e `script` (con l'attacco in `app`)
- **Da leggere:** `cmd/include/tg/cmd/document_host.hpp` e `command.hpp` (`CommandContext`);
  `script/src/level1.cpp`; `app/src/cad_view.hpp` (`setView`, `zoomExtents`),
  `app/src/script_session.cpp`; [script.md](../../verifica/script.md), `!view`;
  [rapporto.md](../../verifica/rapporto.md), «Struttura»

## File

- `cmd/include/tg/cmd/view_host.hpp` (nuovo), `command.hpp`,
  `command_runner.hpp`, `command_runner.cpp`
- `script/include/tg/script/report.hpp`, `script/src/report.cpp`,
  `script/src/level1.cpp`
- `app/src/cad_view.hpp`, `app/src/cad_view.cpp`, `app/src/main_window.cpp`,
  `app/src/script_session.cpp`
- `docs/verifica/rapporto.md`, `docs/verifica/script.md`
- test in `tests/cmd/`, `tests/script/` e `tests/app/`

## Cosa fare

Oggi un comando non vede la vista: il runner sa solo quanto misura un pixel.
`ZOOM`, `PAN`, `REGEN` e `PDSIZE` relativo ne hanno bisogno.

1. **L'interfaccia:**

   ```cpp
   /// What the view of the active document shows.
   struct ViewArea {
       core::Vec2 center;
       double unitsPerPixel{1.0};  ///< > 0
       double widthPixels{800};
       double heightPixels{600};
   };
   /// The view, for the commands that change it (ZOOM, PAN, REGEN). It is not
   /// part of the drawing: nothing here is undone.
   class ViewHost {
   public:
       virtual ~ViewHost() = default;
       [[nodiscard]] virtual ViewArea view() const = 0;
       /// Keeps the current view for restorePreviousView(), then shows this one.
       virtual void setView(const core::Vec2& center, double unitsPerPixel) = 0;
       /// The view before the last change; false when there is none.
       virtual bool restorePreviousView() = 0;
       virtual void redraw() = 0;
   };
   ```

   `CommandContext` riceve `ViewHost* view{nullptr}`; il runner lo imposta con
   `setViewHost()` e lo conserva in `setDocumentFile()`. Con `nullptr` i comandi
   della vista scrivono il messaggio di PT7 e finiscono.
2. **Livello 1:** la sessione tiene una vista vera, con centro, scala e misure
   dell'ultima `!view` (senza, `0,0`, 1, 800×600). `setView()` aggiorna anche
   `setPixelSize()` del runner. Un documento nuovo prende la vista di quello
   che lascia, come oggi la misura del pixel.
3. **Livello 2:** la realizza `CadView`, con il suo `Viewport`. Le viste
   precedenti sono le ultime 10, anche quelle della rotella: i passi consecutivi
   della rotella e di uno spostamento con il mouse contano come uno.
4. **Il rapporto:** `view: <x>,<y> <scala> <W>x<H>`, con la forma degli argomenti
   di `!view`, dopo `documents:` e prima di `pointer:`. Si scrive **solo se un
   comando ha cambiato la vista** dall'inizio o dall'ultima `!view`: così nessun
   rapporto già unito cambia.

## Regole della tappa che valgono qui

- `script.md` e `rapporto.md` sono contratti: si aggiunge, non si cambia.
- La vista non è una modifica del disegno: `U` non la tocca e il disegno non
  risulta modificato.

## Test richiesti

- Al livello 1: `setView` da un comando di prova, `view:` nel rapporto, la misura
  del pixel che cambia la scelta con un clic; `!view` dopo toglie il campo.
- Viste precedenti: undici cambi, dieci ritorni, poi falso.
- Due documenti: ognuno riprende la sua vista al livello 2.
- Tutti i casi già uniti restano uguali.

## Fatto quando

- I test passano, i documenti descrivono `view:`, la CI è verde.
