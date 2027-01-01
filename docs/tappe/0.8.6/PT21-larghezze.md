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

   Segmento dritto: un trapezio con le due larghezze. Per l'arco di raggio `r`, in
   ogni punto la regione va dal raggio interno `max(0, r − w/2)` al raggio
   esterno `r + w/2`, con `w` la larghezza in quel punto. Il bordo interno è al
   centro quando `w/2` raggiunge o supera `r`. La stessa formula vale per la
   rastremazione fra le due larghezze e per entrambi i versi dell'arco, come
   deciso dopo la [prova in AutoCAD del 2027-01-01](https://github.com/Matleyx78/tecnigrafo/issues/1364#issuecomment-8280250600).
   La larghezza costante vale per tutti i segmenti.
2. **I vertici**, come AutoCAD (prova a mano del 2026-12-31,
   [dxf-di-prova.md](dxf-di-prova.md)):

   | Nel vertice | I bordi |
   |---|---|
   | stessa larghezza, `1 / sin(θ / 2) ≤ 4`, con `θ` l'angolo fra i due segmenti (da circa 28,955° in su) | si prolungano fino a incontrarsi |
   | stessa larghezza, `θ` più stretto, fino alla svolta di 180° | taglio dritto sul vertice |
   | larghezze diverse | taglio dritto sul vertice |
   | un arco non tangente | taglio dritto sul vertice |
   | tipo di linea tratteggiato, qualunque angolo | taglio dritto sul vertice |

   Il confronto si fa senza angoli, con il coseno: `u · v ≤ 7/8`, con `u` e `v` i versori
   dei due segmenti che escono dal vertice
   ([REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 2, punto 10). Vale anche nel
   vertice di chiusura di una polilinea chiusa.
3. **Il disegno:** `fillLoops` con il colore dell'entità, senza contorno, in ogni
   posto dove passa la polilinea: disegno, anteprime, evidenziazione, blocchi. Con
   un tipo di linea tratteggiato si riempiono solo i tratti, e il motivo ricomincia a ogni
   segmento, come W4.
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
  retto, acuto e di 180°; polilinea chiusa; tipo di linea tratteggiato, con il
  motivo che ricomincia a ogni segmento e gli angoli tagliati.
- Semicerchio da `(2,0)` a `(-2,0)` per `(0,2)`, larghezza 6: solo il mezzo
  disco superiore di raggio 5, vuoto sotto il centro. Con larghezza 4 si ottiene
  il mezzo disco di raggio 4 e il bordo interno è il centro. Con rastremazione
  da 2 a 6, il raggio interno parte da 1, raggiunge 0 a metà arco e rimane 0
  fino alla fine, tutto nel semipiano superiore. Invertendo il verso e scambiando
  le larghezze agli estremi si ottengono le stesse regioni.
- La soglia: 28° tagliato, 30° prolungato, e i due segmenti con `u · v` uguale a 7/8,
  prolungati; larghezze diverse nel vertice con un angolo retto.

## Fatto quando

- I test passano, nessun rapporto cambia, la CI è verde.
- Da provare a mano: `autocad-ciambelle-nuvole` accanto alle schermate di AutoCAD, che il
  responsabile allega a questa issue.
