# [0.8.6-PT21] `render`: le polilinee con larghezza

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: è disegno, e il rapporto non cambia; test con il `Painter` di prova e prova manuale
- **Dipende da:** PT1, PT22
- **Modulo:** `render` (con la funzione delle regioni in `core`)
- **Da leggere:** `core/include/tg/core/polyline.hpp` (`startWidth`, `endWidth`,
  `constantWidth`); `render/src/generated_drawing.cpp`, `linework.cpp`;
  `render/include/tg/render/painter.hpp` (`fillLoops`);
  [ADR 0025](../../adr/0025-tipi-di-linea-e-spessori.md);
  [ADR 0018](../../adr/0018-conservazione-dati-non-gestiti.md), «Conseguenze»; i
  disegni di `autocad-ciambelle-nuvole`

## File

- `core/include/tg/core/polyline_width.hpp`, `core/src/polyline_width.cpp`
  (nuovi), `core/CMakeLists.txt` (file comune)
- `render/src/generated_drawing.cpp`
- `core/include/tg/core/polyline.hpp` (solo i commenti «not drawn yet»)
- `tests/core/polyline_width_test.cpp`, `tests/render/generated_drawing_test.cpp`,
  `tests/CMakeLists.txt` (file comune)

## Cosa fare

Oggi le larghezze si leggono, si scrivono e si modificano, ma non si disegnano: una
ciambella sembra un cerchio, e così un `RECTANG` con *Width* o una freccia fatta con
una polilinea.

1. **Le regioni:**

   ```cpp
   /// The filled regions of the segments of a polyline with width, in
   /// drawing units, one or more loops per segment with a width above 0;
   /// empty for a polyline without widths. `maxChordError` as tessellate().
   [[nodiscard]] std::vector<std::vector<Vec2>> widthRegions(const Polyline& polyline,
                                                             double maxChordError);
   ```

   Segmento dritto: un trapezio con le due larghezze. Arco: fra due curve a metà
   larghezza, che cambiano con regolarità da una larghezza all'altra. La larghezza
   costante vale per tutti i segmenti.
2. **I vertici.** Fra due segmenti con la stessa larghezza nel vertice i bordi si
   prolungano fino a incontrarsi, come AutoCAD; con larghezze diverse, un angolo
   troppo stretto o un arco non tangente i segmenti restano tagliati dritti. Da che
   angolo in giù AutoCAD smette di prolungare i bordi non si legge da un DXF: lo dice
   la **schermata** di W1–W5 di `autocad-ciambelle-nuvole`, che ha un angolo retto,
   uno di circa 55° e una svolta di 180°
   ([dxf-di-prova.md](dxf-di-prova.md), «Prove a mano»). Serve **prima di cominciare
   questo pacchetto**, non prima dell'apertura della tappa.
3. **Il disegno:** `fillLoops` con il colore dell'entità, senza contorno, in ogni
   posto dove passa la polilinea: disegno, anteprime, evidenziazione, blocchi. Con
   un tipo di linea tratteggiato si riempiono solo i tratti.
4. Sotto un pixel di larghezza si disegna la linea di oggi.
5. **Non cambiano** la selezione, gli snap, l'ingombro e lo zoom sulle estensioni:
   seguono la linea d'asse, come oggi.
6. Restano fuori gli inserimenti stirati, che sono della 0.8.5
   ([#762](https://github.com/Matleyx78/tecnigrafo/issues/762)).

## Regole della tappa che valgono qui

- Decisione D9 del piano. Le opzioni *Width* e *Halfwidth* di `PLINE` restano dopo
  la 1.0.
- Le immagini di riferimento già unite che contengono una polilinea con larghezza
  cambiano: cercale prima di cominciare; se ce ne sono, fermati e scrivilo nella
  issue, perché serve un pacchetto di riferimenti.

## Test richiesti

- Trapezio; larghezza 0 a un capo (una freccia); ciambella piena e forata; angolo
  retto, acuto e di 180°; polilinea chiusa; arco con larghezza maggiore del
  raggio; tipo di linea tratteggiato.

## Fatto quando

- I test passano, nessun rapporto cambia, la CI è verde.
- Da provare a mano: `autocad-ciambelle-nuvole` accanto ad AutoCAD.
