# [0.8.6-PT22] `render`: punti e rette illimitate

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: fino a PT13 nessuno crea queste entità; test con il `Painter` di prova, poi i casi di RT14 e RT15
- **Dipende da:** PT3; la schermata di `PDMODE` 4 (qui sotto, punto 1)
- **Modulo:** `render`
- **Da leggere:** [ADR 0064](../../adr/0064-punti-e-rette-illimitate.md), punti 2 e 3;
  [ADR 0025](../../adr/0025-tipi-di-linea-e-spessori.md);
  `render/src/generated_drawing.cpp`, `linework.cpp`, `scene_renderer.cpp`;
  `core/include/tg/core/dashes.hpp`

## File

- `render/src/generated_drawing.cpp`, `render/src/linework.cpp`,
  `render/src/scene_renderer.cpp`, `render/include/tg/render/scene_renderer.hpp`
- `render/src/point_figure.hpp`, `render/src/point_figure.cpp` (nuovi),
  `render/CMakeLists.txt`
- `tests/render/point_figure_test.cpp` (nuovo),
  `tests/render/generated_drawing_test.cpp`, `tests/CMakeLists.txt` (file comune)

## Cosa fare

Il disegno viene prima della lettura (PT13): così un disegno non ha mai entità che
si possono scegliere ma non si vedono.

1. **Il punto:** la figura di `PDMODE`, con la croce, la X, il trattino o niente
   dal resto della divisione per 32, e il cerchio (32) e il quadrato (64) intorno.
   La misura: `PDSIZE` maggiore di 0 in unità del disegno, 0 il 5% dell'altezza
   della vista, minore di 0 quella percentuale. `PDMODE` 0 è un pixel. La figura
   segue l'angolo del punto (gruppo 50). **Il verso è da vedere in AutoCAD, prima di
   cominciare:** il punto `A5` di `autocad-punti` (`2.2267,37.5432`) è disegnato con l'UCS
   girato di +30° e nel file ha 330°. La schermata con `PDMODE` 4 dice se il trattino pende
   a sinistra (+30°, il gruppo 50 cambiato di segno) o a destra (330°, il valore com'è)
   ([dxf-di-prova.md](dxf-di-prova.md), «Prove a mano»). Il tratto è largo un pixel, senza tipo di linea.
2. **Le rette:** la parte dentro la vista, allargata di un tratto del tipo di
   linea, calcolata tagliando la retta con il rettangolo della vista. Il motivo
   parte dalla base nelle due direzioni: spostando la vista i tratti stanno fermi.
   A distanze enormi il primo tratto visibile si trova con il resto della
   divisione, non contando dalla base.
3. Vale anche nelle anteprime, nell'evidenziazione e nei blocchi.
4. Spessori e colori come le altre linee.

## Regole della tappa che valgono qui

- Il disegno non decide niente: né selezione né snap leggono le figure.

## Test richiesti

- Ogni `PDMODE`; i tre segni di `PDSIZE` con due altezze di vista; un punto ruotato, nel verso
  della schermata.
- Retta che attraversa la vista, che la sfiora in un angolo, che non la tocca; base
  a `1e9` dalla vista con un tipo tratteggiato; `RAY` che comincia dentro la vista;
  una retta in un inserimento ruotato.

## Fatto quando

- I test passano, nessun caso cambia, la CI è verde.
