# DXF di prova della tappa 0.8.6

Disegni da preparare sul PC del responsabile con AutoCAD (2021 completo o LT
2026), con la skill delle ricette ([DECISIONI.md](../../DECISIONI.md),
2026-11-28, «File di prova preparati da Claude con AutoCAD 2021»). Vanno in
[Matleyx78/dxf-test-file](https://github.com/Matleyx78/dxf-test-file) (CC0), in
DXF 2018, in millimetri. Accanto a ogni disegno la ricetta (`.scr`) e la
**cronologia** (`.txt`), **in inglese**.

**Stato: da fare.** Quando sono pubblicati, qui vanno commit, hash SHA-256 e ciò
che si è visto. I riferimenti della tappa partono solo dopo.

Regole per tutti:

- valori **non tondi** (`37,4` e non `40`), così un errore si vede;
- ogni prova sta in una zona sua, e il documento dice dove; dove serve il
  confronto, l'oggetto di partenza resta accanto a quello modificato;
- le risposte rifiutate si provano: la cronologia dà il messaggio;
- dopo un messaggio che ferma lo script si riprende con `'_RESUME`, come nelle
  tappe precedenti.

## `autocad-misure` (PT5, PT6)

- `ID` di tre punti, uno con lo snap a un estremo.
- `DIST` fra due punti obliqui, fra due uguali, e *Multiple points* con tre punti
  e *Total*.
- `AREA` con quattro punti dati in senso orario e antiorario, e con due punti;
  *Object* su cerchio, ellisse, polilinea chiusa con archi, polilinea aperta,
  polilinea a otto, spline aperta e chiusa, retino, linea, arco, testo; *Add* e
  *Subtract* con un oggetto e con dei punti; Esc a metà.
- `LIST` di un oggetto per ogni tipo: linea, arco, cerchio, ellisse, arco
  d'ellisse, polilinea con archi e larghezze, spline per passaggi e per vertici,
  testo, `MTEXT`, attributo, inserimento con attributi, quote lineare, angolare e
  radiale, retino, `SOLID`, `POINT`, `XLINE`, `RAY`; un oggetto con colore, tipo,
  spessore e scala propri; due oggetti insieme.

## `autocad-viste` (PT7)

Dopo ogni comando `VIEWCTR` e `VIEWSIZE`; prima, `SCREENSIZE` e i limiti.

- `ZOOM` con due punti, *Window*, *Extents*, *All* con i limiti più grandi e più
  piccoli del disegno, *Center* con altezza e con `2X`, *Object*, *Previous* tre
  volte e una in più, `0.5`, `0.5X`, `0`, `-1`; con una `XLINE` e un `RAY` nel
  disegno; con un disegno vuoto.
- `-PAN` con due punti e con uno spostamento. `REGEN`.

## `autocad-stretch` (PT8)

`STRETCH` con spostamento `(23,7, 11,3)`:

- linea con un estremo dentro, con tutti e due, con nessuno (attraversata), con un
  estremo esattamente sul bordo;
- arco con l'inizio, la fine, tutti e due; arco d'ellisse e spline (per passaggi e
  per vertici) con un punto dentro;
- polilinea aperta e chiusa con uno e due vertici, con archi e larghezze;
- cerchio ed ellisse con il centro dentro e fuori; `SOLID`; testo, testo *Fit*,
  `MTEXT`, inserimento con attributi, punto;
- quota lineare, allineata, angolare, radiale, con una parte dei punti dentro, e
  con il solo testo dentro;
- retino associativo e non, con una parte del contorno dentro; `XLINE` e `RAY`;
- due finestre sullo stesso oggetto; un oggetto aggiunto con un clic; uno tolto;
  una finestra a destra (*Window*); la selezione già fatta prima del comando;
- una linea i cui estremi vanno a coincidere.

## `autocad-array` (PT9)

Con `-ARRAY`:

- rettangolare 3 × 4 con passi positivi e negativi, 1 × 5, 1 × 1, cella data con
  due punti; due oggetti insieme;
- polare 5 elementi su 360°, 4 su 137°, 4 su −90°, angolo fra gli elementi al
  posto del numero; con e senza rotazione, per linea, cerchio, testo, inserimento,
  polilinea, quota; con *Base point*;
- un numero di oggetti oltre `MAXARRAY`.

## `autocad-matchprop-align` (PT10, PT11)

- `MATCHPROP` da una linea con proprietà proprie a cerchio, testo, quota; da testo
  a testo e a `MTEXT`; da `MTEXT` a testo; da quota (con una variabile
  sovrascritta) a quota; da retino a retino, pieno e a righe; da polilinea larga a
  polilinea; partenza e destinazione su un layer bloccato.
- `ALIGN` con una coppia, due senza e con scala, tre; con i due punti di partenza
  uguali e con i due arrivi uguali.

## `autocad-ciambelle-nuvole` (PT12, PT21)

- `DONUT` 5/10, 0/8, 10/5, 6/6, tre centri di fila, un diametro negativo.
- `REVCLOUD` *Rectangular* dato nei due versi, *Polygonal* concava, *Object* su
  cerchio e polilinea, con e senza *Reverse direction*, lunghezza d'arco 7 e 20.
- Per PT21, con una schermata: polilinee con larghezza costante e variabile, angoli
  retti, acuti e di 180°, archi, un tipo di linea tratteggiato, una freccia.

## `autocad-punti` (PT13, PT14, PT17)

- `POINT` con ognuno dei 20 valori di `PDMODE` (uno per disegno non serve: basta la
  cronologia dei valori accettati, più 5 e 101 rifiutati) e con `PDSIZE` 0, 3,5 e
  −7; un punto con UCS ruotato (gruppo 50); un punto con spessore.
- `LINE` che parte da un punto con `_nod`, e con *Nodo* e *Fine* sullo stesso
  posto.
- `DIVIDE` in 5 di linea, arco, cerchio, polilinea aperta e chiusa con archi,
  ellisse, arco d'ellisse, spline aperta e chiusa; in 1 e in 32768; un testo.
- `MEASURE` 7,3 degli stessi, dai due estremi; 10 su una linea lunga 30; un tratto
  più lungo dell'oggetto.
- Tutti e due con *Block*, allineato e no.

## `autocad-rette` (PT13, PT15, PT16)

- `XLINE` con ogni opzione (*Hor*, *Ver*, *Ang* e *Reference*, *Bisect* anche con
  angolo piatto e nullo, *Offset* e *Through*); `RAY` con tre punti; un punto di
  passaggio uguale alla base; *Undo* dentro il comando, se c'è.
- `_mid` e `_end` sulle rette, i loro grip, le estensioni del disegno.
- `TRIM` di una `XLINE` con uno e due limiti, tagliando in mezzo e ai lati, e senza
  limiti; di un `RAY`, anche con il limite sull'inizio; una retta come limite per
  linea, arco, ellisse, spline e polilinea.
- `EXTEND` fino a una retta, e di una retta.
- `BREAK` con due punti e con lo stesso punto; `OFFSET`; `FILLET` con raggio 0 e
  4,7 fra due rette, fra retta e linea, fra retta e arco; `CHAMFER`; `JOIN`,
  `LENGTHEN` ed `EXPLODE`.
- `MOVE`, `ROTATE`, `SCALE`, `MIRROR` di tutte e due; un blocco con una retta,
  inserito a scala non uniforme ed esploso.
