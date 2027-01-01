# [0.8.6-PT17] `core` e `cmd`: `DIVIDE` e `MEASURE`

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.6-RT17]` (#…), agente claude
- **Dipende da:** PT1, PT14, RT17
- **Modulo:** `core` (i punti) e `cmd` (i comandi)
- **Da leggere:** `core/include/tg/core/spline.hpp` e `ellipse.hpp` (lunghezza e punto a una
  distanza di solid-space); `arc_length.hpp` di solid-space;
  `cmd/src/commands/insert_command.cpp`;
  [REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 3, punti 9, 11 e 12; le
  cronologie di `autocad-punti` e `autocad-086-integrazioni`

## File

- `core/include/tg/core/stations.hpp`, `core/src/stations.cpp`
- `cmd/include/tg/cmd/commands/divide_measure_commands.hpp`,
  `cmd/src/commands/divide_measure_commands.cpp`
- `tests/core/stations_test.cpp`, `tests/cmd/divide_measure_commands_test.cpp`

## Cosa fare

1. **I punti sulla curva:**

   ```cpp
   /// A point along a curve and the direction of the curve there.
   struct Station {
       Vec2 point;
       double angle{0.0};  ///< tangent in radians; at a vertex, see rule D15 below
   };
   /// The points that divide the entity into `count` equal parts, ends left
   /// out; on a closed curve its start is the first. std::nullopt for a type
   /// DIVIDE refuses. Precondition: count >= 2.
   [[nodiscard]] std::optional<std::vector<Station>> divisionPoints(const Entity& entity,
                                                                    int count);
   /// The points at every multiple of `length` from the end `from`, as far as
   /// the curve goes, an end reached exactly included. In the order of the
   /// curve by distance from its start, whatever `from` is. On a closed curve
   /// both ends are the same point: it comes last when a full turn is reached
   /// forwards and first when reached backwards.
   [[nodiscard]] std::optional<std::vector<Station>> measurePoints(const Entity& entity,
                                                                   double length, EntityEnd from);
   ```

   Linee, archi, cerchi e polilinee con le lunghezze di `core`; ellissi e spline
   con `length()` e il punto a una distanza di solid-space. Ogni distanza si
   calcola come `k · L / n` o `k · lunghezza`, mai sommando. Per `MEASURE`, le
   progressive lungo la curva sono `k · passo` in avanti e `L − k · passo`
   all'indietro, per `k` a partire da 1. Se si raggiunge l'estremo entro l'errore
   della lunghezza, la progressiva vale rispettivamente `L` o `0`, anche quando
   nelle chiuse il punto dei due estremi coincide.
2. **`DIVIDE`** (alias `DIV`): un oggetto, il numero di parti (da 2 a 32767) o
   *Block*.
3. **`MEASURE`** (alias `ME`): un oggetto, la lunghezza del tratto o *Block*.
   - Su una curva aperta si parte dall'estremo più vicino al clic, con la regola di
     `LENGTHEN`.
   - Su una curva chiusa (polilinea, ellisse, spline) si parte sempre dal suo inizio,
     **in avanti se il clic è nella prima metà della sua lunghezza, all'indietro se è
     nella seconda**; a metà esatta, all'indietro (REGOLE-NUMERICHE.md, sezione 3,
     punto 11).
   - Un cerchio si misura sempre dall'angolo 0 in senso antiorario, ovunque sia il
     clic.
   - Un tratto più lungo dell'oggetto: `Object isn't that long.`, e il comando
     finisce.
4. ***Block*:** `Enter name of block to insert:`, il nome di un blocco del disegno;
   `Align block with object? [Yes/No] <Y>:`; poi il numero o la lunghezza. Con *Yes*
   l'inserimento ruota con la tangente **nel verso della curva**, anche quando si
   misura dalla fine; con *No* ha rotazione 0.

   **Su un vertice** (decisione D15) la direzione è quella del **primo tratto non
   nullo che comincia lì**, nel verso della polilinea, anche misurando dalla fine.
   Un tratto è nullo se i suoi estremi sono esattamente uguali. Si saltano i tratti
   nulli consecutivi alla stessa progressiva. All'estremo finale di una curva
   aperta si usa l'ultimo tratto non nullo, anche con duplicati in coda. Sul
   punto iniziale di una chiusa si usa il primo tratto non nullo, sia alla
   progressiva `0` sia a `L`. Se il tratto è un arco, si usa la tangente al suo
   inizio (o alla sua fine, per l'ultimo tratto della curva aperta). Vale per
   l'angolo di `Station`, quindi in `core`. Con tutti i tratti nulli il calcolo
   non si arresta e non propaga NaN (regola 1.6). Un punto che cade su un vertice
   entro l'errore della lunghezza **sta sul vertice**
   ([REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 3, punto 12).
   I valori di `autocad-086-integrazioni`, sulla polilinea `0,0` `10,0` `10,10`:

   | | Comando | Polilinea | Sul vertice | Altro blocco |
   |---|---|---|---|---|
   | D1 | `DIVIDE` 2 | dritta | 90° | — |
   | D2 | `DIVIDE` 2 | al contrario | 180° | — |
   | M1 | `MEASURE` 10 dall'inizio | dritta | 90° | 90° sulla fine |
   | M2 | `MEASURE` 10 dall'inizio | al contrario | 180° | 180° sulla fine |
   | M3 | `MEASURE` 10 dalla fine | dritta | 90° | 0° sull'inizio |
   | M4 | `MEASURE` 10 dalla fine | al contrario | 180° | 270° sull'inizio |

5. Punti e inserimenti prendono le proprietà correnti e l'ordine lungo la curva, dal
   suo inizio alla sua fine, in ordine di progressiva crescente anche quando si
   misura dalla fine: così nel DXF di AutoCAD. Un passo `Divide` o `Measure`.
   Più di 32767 punti si rifiutano prima di cominciare.
6. **I rifiuti:** un numero di parti fuori da 2–32767: `Requires an integer between 2
   and 32767, or option keyword.`, e la domanda si ripete. Un tipo che non si divide:
   `Cannot divide that object.`, poi `*Invalid*`, e il comando finisce; per `MEASURE`
   `Cannot measure that object.` (non registrato).

## Regole della tappa che valgono qui

- Richieste e messaggi in inglese, dalla cronologia di `autocad-punti` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- Un punto finale che cade sull'estremo entro l'errore della lunghezza
  (`MEASURE` 10 su una linea lunga 30) c'è, e sta esattamente sull'estremo: tre
  punti, come nel disegno di prova.
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- `DIVIDE` di linea, arco, cerchio, polilinea aperta e chiusa con archi, ellisse,
  arco d'ellisse, spline aperta e chiusa; 2 parti; 1 e 32768 rifiutate.
- `MEASURE` dai due estremi, con un tratto più lungo dell'oggetto, con uno che lo
  divide esattamente; una polilinea chiusa, un'ellisse e una spline chiusa con il
  clic nelle due metà; un cerchio con il clic a 180°; blocco allineato e no, anche
  misurando dalla fine; testo rifiutato.
- Un blocco allineato sul vertice, nei due versi e dai due estremi; sull'ultimo vertice; su
  una polilinea chiusa, inizio compreso; fra un segmento dritto e un arco; un vertice a una
  distanza che in `double` non è esatta (lati lunghi 0,1).
- `MEASURE` 10 sul quadrato chiuso `(0,0) (10,0) (10,10) (0,10)`: in avanti crea
  `(10,0) (10,10) (0,10) (0,0)`, all'indietro `(0,0) (10,0) (10,10) (0,10)`.
  In entrambi i casi la tangente all'inizio è a 0°. Sul cerchio, con un passo
  che divide la circonferenza, il punto ad angolo 0 si crea per ultimo.
- `DIVIDE` 2 sulla polilinea `(0,0) (10,0) (10,0) (10,10)` dà il punto `(10,0)`
  a 90°. `MEASURE` 10 dall'inizio su `(0,0) (10,0) (10,0)` dà `(10,0)` a 0°.
  Ripetere l'inizio nel quadrato chiuso e verificare la stessa direzione a 0°
  nei due versi. Provare anche una polilinea con tutti i tratti nulli.

## Fatto quando

- I casi di RT17 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/divide/curve/script.tgs
CIRCLE
0,0
10
DIVIDE
10,0
4
!report
```

Righe da controllare: i quattro `POINT`, dal punto a 0°.

```text
# casi/measure/blocco-sul-vertice/script.tgs
OPEN
ingresso.dxf
MEASURE
10,7
B
FLAG-BLK
Y
10
!report
```

`ingresso.dxf` ha la polilinea `0,0` `10,0` `10,10` e il blocco `FLAG-BLK` della fonte.
Righe da controllare: i due `INSERT`, `rotation=0` a `0,0` e `rotation=90` a `10,0` (M3).

- **Strumenti:** le domande di PT13.
- **Dipendenze:** PT14; le fonti `autocad-punti` e `autocad-086-integrazioni`.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** REGOLE-NUMERICHE.md, sezione 3, punto 9.
