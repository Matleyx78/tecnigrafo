# [0.8.6-PT3] `core`: `Point`, `XLine` e `Ray` nel modello

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** non servono: nessun lettore e nessun comando li crea ancora; test di unità, casi di verifica invariati
- **Dipende da:** PT1, PT4
- **Modulo:** `core` (più le righe delle visite negli altri moduli, perché compilino)
- **Da leggere:** [ADR 0064](../../adr/0064-punti-e-rette-illimitate.md);
  [ADR 0044](../../adr/0044-entita-composte-e-geometria-generata.md), punti 1 e
  2; `core/include/tg/core/solid.hpp` (le funzioni per tipo), `entity_record.hpp`,
  `generated.hpp`, `document.hpp`, `document_query.hpp`,
  `core/src/solid_space_bridge.hpp`; la scheda
  [0.8.2-PT5](../0.8.2/PT5-scheletro.md) (come si è aggiunta la `SPLINE`);
  [REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezioni 1 e 4

## File

- `core/include/tg/core/point.hpp`, `core/src/point.cpp`,
  `core/include/tg/core/construction_line.hpp`,
  `core/src/construction_line.cpp` (nuovi)
- `entity_record.hpp`, `generated.hpp`, `document.hpp`, `drawing_settings.hpp` e
  i loro `.cpp`; le visite di `core` (`proximity`, `snap_points`, `grips`,
  `similarity`, `dashes`, `explode`, `insert`, `document_query`,
  `entity_properties`, `intersections`)
- le righe che fanno compilare le altre visite, senza comportamento nuovo, in
  `render`, `script`, `io`, `cmd` e `app`
- `core/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)
- `tests/core/point_test.cpp`, `tests/core/construction_line_test.cpp` (nuovi)

Sono più di quindici file, ma quasi tutti con una riga: è lo scheletro, e toglie
questi file dalle catene del resto della tappa.

## Cosa fare

1. **I tipi**, in coda al variant `Entity` e a `GeneratedShape`. Z e spessore
   stanno negli `EntityExtras`, come per `LINE`:

   ```cpp
   /// DXF POINT (docs/adr/0064). How it is drawn is a setting of the drawing.
   struct Point {
       Vec2 position;      ///< 10/20
       double angle{0.0};  ///< 50, radians: the x axis the figure follows
   };
   /// DXF XLINE: the whole line through `base` along `direction`.
   struct XLine {
       Vec2 base;       ///< 10/20
       Vec2 direction;  ///< 11/21, as read or made; never null
   };
   /// DXF RAY: the half line from `start` along `direction`.
   struct Ray {
       Vec2 start;
       Vec2 direction;
   };
   /// $PDMODE and $PDSIZE (docs/adr/0064, point 2).
   struct PointStyle {
       int mode{0};
       double size{0.0};
   };
   ```

   `supported()`: numeri finiti, e per le rette direzione non nulla.
2. **`Document`** tiene il `PointStyle` (`pointStyle()`, `setPointStyle()`) e
   l'elenco delle entità **senza ingombro**: le rette, e gli inserimenti la cui
   geometria generata ne contiene una. `query()` le aggiunge sempre in coda ai
   risultati dell'indice; chi chiama decide già con la geometria esatta.
   `extents()` non le conta; di un inserimento conta il resto.
3. **La retta portante** per solid-space:

   ```cpp
   /// Two points of the line that carries an XLine or a Ray, the first its
   /// base, far enough for the rounding of the second not to turn the line
   /// (rule N1: docs/REGOLE-NUMERICHE.md, section 1, point 9).
   /// `reach` is the largest coordinate of the other data of the question.
   [[nodiscard]] Line carrierOf(const XLine& line, double reach);
   [[nodiscard]] Line carrierOf(const Ray& ray, double reach);
   ```

4. **Le funzioni per tipo**, come `solid.hpp`:
   - distanza e punto più vicino: dalla retta o dalla semiretta, con il punto
     iniziale del `RAY` per chi sta dietro;
   - finestra: mai per le rette; il punto se sta dentro, bordo compreso;
   - attraversamento: la retta tocca il rettangolo quando i quattro angoli non
     stanno tutti strettamente dalla stessa parte (`side.hpp` di solid-space); il
     `RAY` quando tocca un lato, o comincia dentro;
   - snap: `POINT` nessuno (il *Nodo* arriva con PT14); `XLINE` *Medio* sulla
     base; `RAY` *Fine* sull'inizio; tutte e due *Perpendicolare* con `from` e
     *Vicino*;
   - grip: la posizione; la base e un punto della direzione a distanza 1 dalla
     base. La base sposta la retta, l'altro la gira intorno alla base. È una regola
     nostra: i grip di AutoCAD non si leggono da un DXF, e si confrontano a mano
     prima di RT15 ([dxf-di-prova.md](dxf-di-prova.md), «Prove a mano»);
   - trasformazioni: la base come un punto, la direzione con la sola parte
     lineare, senza cambiarne la lunghezza nelle similitudini; un'affinità
     singolare non dà niente. L'angolo del punto ruota e si specchia;
   - `intersections()`: con ogni altra curva, attraverso la portante presa
     `Extended`; per il `RAY` si tolgono i punti `BeforeStart`.
5. **Nessuno li crea:** finché PT13 non è unito, i lettori li lasciano non
   gestiti.

## Regole della tappa che valgono qui

- Le decisioni esatte (lato, incontro, ordine) sono di solid-space
  ([REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 1).
- Nessuna soglia nuova.

## Test richiesti

- `extents()` con solo rette è vuoto; con una linea e una retta è quello della
  linea; `query()` di un'area lontana trova la retta.
- Un inserimento con una retta e un cerchio: ingombro del cerchio, scelto con un
  clic sulla retta lontana.
- Attraversamento: retta per un angolo del rettangolo, retta parallela a un lato
  e sovrapposta, `RAY` che punta via, che comincia dentro, che finisce sul bordo.
- Portante con base a `1e6`, `1e12` e direzione a 30°: l'intersezione con una
  linea a distanza `1e6` entro l'errore dichiarato.
- Trasformazioni: rotazione di 90° esatta, specchio, scala, scala non uniforme.
- Annulla e ripeti di aggiunta, modifica e cancellazione di una retta: l'elenco
  delle entità senza ingombro torna uguale.

## Fatto quando

- I test passano, i casi di verifica sono invariati, la CI è verde.
