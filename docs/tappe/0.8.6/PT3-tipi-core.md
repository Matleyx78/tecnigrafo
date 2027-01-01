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
       /// Radians, in [0, 2π): how far the figure is turned in the drawing,
       /// counter-clockwise. The tick of PDMODE 4 points to 90 degrees plus
       /// this. NOT group 50 of the file: only io converts, with the normal.
       double angle{0.0};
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
   /// Two points of the carrier of an XLine or a Ray, the first its base.
   /// Rule N1 limits the rounding in the construction of the second point
   /// (docs/REGOLE-NUMERICHE.md, section 1, point 9). Intersection decisions
   /// and their error bounds apply to the carrier through these two points.
   /// For nearly parallel intersections, the small angle can amplify the
   /// construction error into a displacement along the line. Reference cases
   /// do not impose an outcome within that rounding band.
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
   - grip, come al punto 5;
   - trasformazioni: la base come un punto, la direzione con la sola parte
     lineare, senza cambiarne la lunghezza nelle similitudini; un'affinità
     singolare non dà niente. L'angolo del punto come qui
     sotto, «La rotazione del punto»;
   - `intersections()`: con ogni altra curva, attraverso la portante presa
     `Extended`; per il `RAY` si tolgono i punti `BeforeStart`.
   **La rotazione del punto** segue il suo trattino (`PDMODE` 4), che sta a 90° più
   `angle` e si trasforma come una direzione:
   - rotazione di `θ`: `angle + θ`;
   - specchio rispetto a un asse a `φ`: `2φ + 180° − angle`, cioè
     `rotationAngle() − angle + π`, la stessa regola di un `INSERT` riflesso
     (`transformedOf` in `core/src/insert.cpp`). **Non `2φ − angle`**, che specchia l'asse
     X e dà il trattino opposto;
   - affinità di un inserimento a scala non uniforme: l'angolo del trattino trasformato,
     meno 90°.

   Il risultato si riporta in [0, 2π). I 180° si vedono solo con 4, 36, 68 e 100: le altre
   figure sono uguali dopo mezzo giro. Che cosa scrive AutoCAD con `ROTATE` e `MIRROR` di
   un `POINT` non è registrato: la regola è quella della figura che si vede. Lo specchio
   non cambia la normale.
5. **I grip**, provati a mano in AutoCAD 2021
   ([dxf-di-prova.md](dxf-di-prova.md), «Prove a mano»):

   | Entità | Grip, nell'ordine |
   |---|---|
   | `POINT` | la posizione |
   | `XLINE` | la base; un punto nel verso della direzione; uno nel verso opposto |
   | `RAY` | l'inizio; un punto nel verso della direzione |

   In AutoCAD i grip della direzione stanno a **un decimo dell'altezza della vista**
   dalla base. `core` non conosce la vista: la distanza la dà chi chiama.

   ```cpp
   /// `reach` is how far from the base the direction grips of an XLine and a
   /// Ray stand, in drawing units, > 0; the other types ignore it.
   [[nodiscard]] std::vector<Vec2> gripPoints(const Entity& entity, double reach = 1.0);
   ```

   La base sposta la retta senza girarla. Gli altri la girano intorno alla base, che
   resta ferma: la direzione nuova è il versore **dalla base al punto dato**, anche dal
   grip opposto, quindi `moveGrip()` non ha bisogno di `reach`. Un punto uguale alla
   base è `Invalid`. Il runner passa la distanza con
   [PT15](PT15-rette.md), punto 8.
6. **Nessuno li crea:** finché PT13 non è unito, i lettori li lasciano non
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
- Incontro quasi parallelo: base `(1000000; 1000000)`, direzione `(3; 1)` e
  segmento da `(1000000; 1000000 − 1/2048)` a `(4000000; 2000000 + 1/2048)`.
  L'incontro deve rispettare l'errore di solid-space sulle due curve che riceve.
  Con la portante N1 di lunghezza nominale `2^22` costruita in `double`, il
  risultato è circa `(2500000,3595; 1500000,1198)`. Il test confronta l'incontro
  con quello della portante costruita, secondo la regola 1.3.
- Trasformazioni: rotazione di 90° esatta, specchio, scala, scala non uniforme.
- Lo specchio del punto, con il trattino a 90° più l'angolo:

  | `angle` | Asse | `angle` dopo | Trattino prima | Trattino dopo |
  |---|---|---|---|---|
  | 0° | verticale | 0° | 90° | 90° |
  | 0° | orizzontale | 180° | 90° | 270° |
  | 30° | verticale | 330° | 120° | 60° |
  | 30° | orizzontale | 150° | 120° | 240° |

  Due specchi sullo stesso asse ridanno l'angolo di prima.
- Grip: tre per la `XLINE` e due per il `RAY`, con due `reach`; la base sposta e non
  gira; i due grip opposti portati nello stesso punto danno la stessa direzione; un
  punto uguale alla base; gli altri tipi non cambiano con `reach`.
- Annulla e ripeti di aggiunta, modifica e cancellazione di una retta: l'elenco
  delle entità senza ingombro torna uguale.

## Fatto quando

- I test passano, i casi di verifica sono invariati, la CI è verde.
