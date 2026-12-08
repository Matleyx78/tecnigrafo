# [0.8.2-PT19] `core` e `cmd`: `OFFSET` di ellissi e spline

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.2-RT19]` (#…), agente codex, fascia forte: il
  lato, il numero dei pezzi, i loro segnali e la distanza dalla curva esatta;
  i pezzi dall'archivio dei casi di solid-space per `free_offset.hpp`,
  citando il caso ([ADR 0030](../../adr/0030-solid-space-kernel-di-tecnigrafo.md),
  punto 14), e da `autocad-curve-modifica` (O1–O3) e
  `autocad-curve-modifica-2` (O1–O5)
- **Dipende da:** PT13, RT19, Matleyx78/solid-space#382 (PS7),
  Matleyx78/solid-space#405 (PS15): i pacchetti della tappa gemella `ss-0.4` che
  realizzano le funzioni che usa (piano della 0.8.2, sezione 6)
- **Modulo:** `core` (la copia) e `cmd` (più pezzi per una copia)
- **Da leggere:** [ADR 0060](../../adr/0060-curve-nei-comandi-di-modifica.md),
  punti 2 e 8; [ADR 0035](../../adr/0035-taglio-offset-raccordi-unione.md),
  punti 9–12 e 23; le decisioni D12 e D13 del piano
  ([DECISIONI.md](../../DECISIONI.md), 2026-12-02); in `third_party/solid-space`
  le intestazioni qui sotto; le schede [PT12](PT12-ponte.md) e
  [PT13](PT13-selezione-snap.md) (`closestPosition`);
  `core/include/tg/core/offset.hpp`, `cmd/src/commands/offset_command.cpp`

## Intestazioni di solid-space che usa

Il contratto accettato con gli ADR 0019–0023 di solid-space e rivisto in
[`[0.4-CS]` #333](https://github.com/Matleyx78/solid-space/issues/333), al
commit [`5ea4b19`](https://github.com/Matleyx78/solid-space/commit/5ea4b1966f629be4e4ce12fbc9be7c453190fcd3)
di `main` di solid-space (2026-12-02, #365):

- `free_offset.hpp`: `offsetCurve` dell'ellisse e della spline,
  `SplineOffset`, `kRelativeOffsetSplineTolerance`;
- `spline.hpp` ed `ellipse.hpp`: `nearest` (il lato e la distanza di
  *Through*).

## Prima di cominciare

- **Sottomodulo.** Il pacchetto sposta `third_party/solid-space` al commit della
  riga «Sottomodulo di solid-space» della issue: quello che chiude l'ultimo dei
  pacchetti di solid-space che realizzano le intestazioni qui sopra (i pacchetti
  PS della riga «Dipende da»). Se la riga manca, fermati
  ([contratto.md](../../agenti/contratto.md)).
- Prima della pull request confronta le intestazioni al commit di destinazione
  con quelle di `5ea4b19` ([contratto.md](../../agenti/contratto.md), «Prima
  della pull request, se sposti il sottomodulo»).

## File

- `third_party/solid-space` (il sottomodulo, spostato al commit della issue)
- `core/include/tg/core/offset.hpp`, `core/src/offset.cpp`
- `core/src/solid_space_bridge.*` (file comune, se servono funzioni)
- `cmd/src/commands/offset_command.cpp`
- `script/src/curve_questions.cpp` (le domande `offset`, `offset-pieces` e
  `offset-distance`), `script/src/question_table.cpp` (collegare le due
  domande annunciate alle loro funzioni), `docs/verifica/domande.md` (le
  righe delle tre domande)
- `tests/core/offset_test.cpp`, `tests/cmd/offset_command_test.cpp` (le righe
  nuove)
- `tests/script/questions_test.cpp` (le domande sui pezzi e sulle distanze)
- `tests/verifica/in-attesa/0.8.2-RT19.txt` (da cancellare)

## Cosa fare

### 1. Il lato (D13)

`free_offset.hpp` lascia al chiamante il segno della distanza: per l'ellisse e
la spline lo legge Tecnigrafo, come il clic di `TRIM` (ADR 0035, punto 5;
[DECISIONI.md](../../DECISIONI.md), 2026-12-02, D13):

- il punto `q` più vicino al punto indicato `p` è quello di `nearest()` di
  solid-space; per la spline con il suo parametro (`closestPosition` di PT13),
  per l'ellisse con il parametro calcolato da Tecnigrafo dal punto, come in
  PT18 (`robust::atan2` nelle coordinate degli assi);
- la tangente in `q` la calcola Tecnigrafo: per l'ellisse `−sin t · a + cos t
  · b` con `core::sinCos`; per la spline la derivata della NURBS al
  parametro, con l'algoritmo di de Boor nella forma razionale (in `offset.cpp`,
  non pubblica: serve solo a leggere il lato);
- il segno di `cross(tangente, p − q)`, confrontato esattamente con 0: positivo
  `Left` (distanza positiva, a sinistra guardando lungo la curva; dentro per
  un'ellisse), negativo `Right`, zero o tangente nulla `NoSide`, con il
  messaggio di oggi;
- **in uno spigolo** della spline (`q` su un nodo dove la curva ha due
  tangenti diverse, come lo spigolo di *Kink*): le due derivate da una parte e
  dall'altra; se i due prodotti hanno lo stesso segno, quel lato; se hanno
  segni opposti (il punto sta nel settore esterno dello spigolo), il lato
  **esterno della svolta**, cioè il segno opposto a quello di
  `cross(tangente prima, tangente dopo)`, come per lo spigolo di una
  polilinea; se uno solo dei prodotti è zero, vale il segno di quello non
  nullo, che è ancora il lato esterno della svolta; svolta nulla (la curva torna indietro): `NoSide` (decisione D17,
  [DECISIONI.md](../../DECISIONI.md), 2026-12-02). Esempio: tratti da
  (−10,0) a (0,0) e da (0,0) a (−10,10), punto (2,1): la svolta è a sinistra,
  il lato è `Right`, fuori dallo spigolo.

Una sola chiamata a `nearest()` alimenta punto, tangente, lato e distanza di
*Through*: non si riproietta il punto. La distanza zero è `NoSide` prima del
kernel. Con *Through* la distanza è quella di tale risultato e il lato è
quello del punto (ADR 0035, punto 10).

### 2. La copia

In `offset.hpp`, `OffsetResult` riceve i pezzi in più:

```cpp
/// With Done for an ellipse or a spline: the pieces after `entity`, in the
/// order of solid-space (along the curve; a piece through the start of a
/// closed curve last). Empty for the other types.
std::vector<Entity> more;
```

`offsetEntity` accetta ellissi, archi d'ellisse e spline (cambia la
precondizione e il commento):

- `offsetCurve` di `free_offset.hpp` con la distanza con segno;
- ogni pezzo con `bridge::splineFrom`: segnali `kSplinePlanar` (8) per un pezzo
  aperto, più `kSplineClosed` (9) per uno chiuso, come AutoCAD dopo la
  riapertura del file (ADR 0022 di solid-space, «Conseguenze»; O1 e O3 di
  `autocad-curve-modifica`, O1 di `autocad-curve-modifica-2`); la Z della
  spline di partenza (0 per un'ellisse);
- `done` dà `Done`, con il primo pezzo in `entity` e gli altri in `more`;
  `vanished` `Vanished`; `failed` e ogni diagnosi `Failed`;
- una spline che solid-space rifiuta (D12): `Failed`, senza chiamare
  solid-space.

### 3. Il comando

`OFFSET` aggiunge tutti i pezzi, ognuno con le proprietà dell'oggetto di
partenza (o del layer corrente con *Layer* *Current*), nella stessa transazione;
*Undo* li toglie tutti; *Erase* toglie l'oggetto di partenza come oggi. Gli
esiti `Vanished` e `Failed` danno i messaggi di oggi (ADR 0035, punto 9).

### 4. Le domande `offset`, `offset-pieces` e `offset-distance`

`? offset` scrive tutti i pezzi, `entity` e poi quelli di `more`, separati da
`; ` come le risposte di `fillet`; la riga di domande.md lo dice. Le risposte
di oggi, con un pezzo solo, non cambiano.

Per verificare le spline approssimate senza imporne nodi e punti di controllo,
PT19 realizza in `script/src/curve_questions.cpp` le due domande annunciate
nel catalogo e in `script/src/question_table.cpp`
([DECISIONI.md](../../DECISIONI.md), 2026-12-08, scelta A della #1109):

- `offset-pieces <E> <d> x,y [units=<n>]`: con `Done`, per ogni pezzo spline,
  nell'ordine di `OffsetResult` (`entity`, poi `more`), scrive
  `SPLINE degree=3 closed=yes|no start=x,y end=x,y`, separando i pezzi con
  `; `. `start` ed `end` sono gli estremi della curva. Per linee, archi,
  cerchi e polilinee con `Done` scrive `none`. Gli altri esiti sono
  `vanished`, `failed` e `no-side`, come `offset`. L'ordine si conserva anche
  nel confronto della risposta (`AnswerShape::Single`, non `Items`).
- `offset-distance <E> <d> x,y x1,y1 [units=<n>]`: con `Done` scrive la
  distanza di `x1,y1` dal pezzo più vicino, fra `entity` e `more`; altrimenti
  gli stessi esiti di `offset`. Il punto `x,y` sceglie il lato; `d` (> 0) e
  `units=` seguono le regole di `offset`.

Fino a PT19 le due righe annunciate rispondono
`error: question not implemented yet`, così i casi di RT19 sono in attesa,
mai non validi per un nome di domanda sconosciuto. Le domande verificano
numero, ordine, chiusura, estremi e distanza dei pezzi; i segnali completi
(compreso il bit 8, piana, assente dal rapporto) restano nei test di unità.

## Regole della tappa che valgono qui

- **D13** e **D17**: il lato è la lettura di un clic, non una decisione
  geometrica; i confronti con 0 sono esatti e non hanno soglie.
- **D12**: una spline rifiutata non si copia.
- La valutazione di PT6 (`pointAt`) resta per lo schermo: la derivata del
  punto 1 è un calcolo a parte, usato solo per il lato.
- File comuni: `core/src/solid_space_bridge.*`, `tests/CMakeLists.txt`.

## Test richiesti

- `offset_test.cpp`: un'ellisse fuori e dentro (O1, O5: due pezzi), un arco
  d'ellisse (O2), una spline aperta dai due lati, una chiusa (un pezzo chiuso,
  `70` 9), una razionale e una di grado 2 (pezzi di grado 3 senza pesi), il
  punto sulla curva (`NoSide`), una spline rifiutata (`Failed`), *Through*;
  lo spigolo di una spline con *Kink* (D17): il punto (2,1) dell'esempio
  (`Right`), un punto dentro lo spigolo, una spline che torna indietro
  (`NoSide`); con i tratti `(-10,0),(0,0),(-10,10)` il punto `(2,0)` dà
  `Right`, e con il verso inverso dà `Left`.
- `offset_command_test.cpp`: due pezzi aggiunti e tolti insieme con *Undo*.
- `questions_test.cpp`: le due domande del punto 4, compresi `none` per i
  tipi non spline di `offset-pieces` e gli esiti senza pezzi. Esempio O1 dal
  corpus: ellisse centro `(40,200)`, asse maggiore `(25,0)`, rapporto `0.4`,
  distanza `3.7`, punto di lato `(80,200)`; `offset-pieces` dà
  `SPLINE degree=3 closed=yes start=68.7,200 end=68.7,200`. Per il campione
  della parallela esatta `(64.37919166574368,207.59000055621303)`,
  `offset-distance` dà `0` entro `0.000762939453125` (`50 * 2^-16`). O5:
  due pezzi aperti, estremi dal corpus e ordine lungo la curva dal contratto,
  e la distanza dei campioni da entrambi i pezzi tramite il minimo. Il corpus
  di O5 confronta i pezzi come insieme: non impone l'ordine del file AutoCAD.
  Le domande si provano dai due lati,
  anche su un arco d'ellisse e sulle spline aperte e chiuse dei test di
  `offset_test.cpp`.

## Fatto quando

- I casi di RT19 passano.
- La CI è verde.

## Prova a secco dei riferimenti

```text
# casi/offset/curve-autocad-o5/script.tgs
OPEN
ingresso.dxf
OFFSET
3.8
342.6,220.7
320.4,224

ERASE
W
301,217
339,224

U
U
```

Il DXF del caso contiene solo l'ellisse di partenza di O5 (centro
`320.4,220.7`, semiassi `22.2` e `6.1`, con i valori esatti del corpus).
La finestra contiene entrambi i pezzi, ma non l'ellisse intera. Controllare
`2 found` nella cronologia di `ERASE`: Invio cancella i due pezzi, il primo
`U` annulla `ERASE`, il secondo `U` annulla `OFFSET` e toglie insieme i due
pezzi. Nessun `!report` mentre nel disegno ci sono i pezzi; anche il rapporto
finale contiene solo l'ellisse di partenza. Per *Through* lo script usa `T`
e il punto della ricetta O4, poi toglie le copie prima del rapporto.

In casi di domande separati, con gli ingressi O1–O3 di
`autocad-curve-modifica.dxf` e O1–O5 di `autocad-curve-modifica-2.dxf`
letti con l'oracolo, `offset-pieces` confronta numero, `closed` ed estremi
con il corpus di solid-space, ordinando i pezzi lungo la curva secondo il
contratto di `free_offset.hpp`, non secondo il file AutoCAD. Per O5 (inizio
al parametro 0), prima il pezzo sopra, da `(337.097745447719,220.7)` a
`(303.70225455228103,220.7)`, poi quello sotto con gli estremi invertiti.
`offset-distance` confronta con `0` la distanza dei campioni della parallela
esatta dai pezzi prodotti. **Ogni caso usa la propria tolleranza**
`T = 2^-16 * S`, come `kRelativeOffsetSplineTolerance` di `free_offset.hpp`:
`S` è il maggiore fra `|d|` e il lato più lungo del riquadro esatto della
curva data. Prima delle domande sui campioni si scrive `!tolerance absolute`
con il valore numerico di `T` calcolato per quel caso. La tolleranza
`0.000762939453125` vale solo per l'esempio O1 (`S = 50`), non per tutti i
casi. Per gli estremi si usa la loro tolleranza del corpus, separata da
quella dei campioni. Esempio O1:

```text
E = ELLIPSE center=40,200 major-axis=25,0 ratio=0.4
!tolerance absolute 0.000000000013
? offset-pieces E 3.7 80,200 -> SPLINE degree=3 closed=yes start=68.7,200 end=68.7,200
!tolerance absolute 0.000762939453125
? offset-distance E 3.7 80,200 64.37919166574368,207.59000055621303 -> 0
```

O1 è il caso `tests/corpus/casi/geom2d/parallela-libera-autocad-o1-ellisse-fuori.json`
e O5 `tests/corpus/casi/geom2d/parallela-code-autocad2-o5.json`, in solid-space
al commit `4ed0575949e82e476b6381f69e414da6e4e0fc4f`. I punti di controllo
**non** si confrontano con quelli di AutoCAD: la costruzione è entro la
tolleranza di solid-space, con un numero di punti suo.

- **Strumenti:** comandi di `main` (`OFFSET`, `ERASE` a finestra, `U`);
  l'oracolo (PT2) per gli ingressi; le domande `offset-pieces` e
  `offset-distance`, annunciate prima di RT19 e realizzate da PT19.
- **Dipendenze:** PT13 (la distanza), PT19; `main` per il resto.
- **Fonte:** `autocad-curve-modifica` e `autocad-curve-modifica-2`, con le
  cronologie; i pezzi e i loro punti dall'archivio dei casi di solid-space
  per `free_offset.hpp`, che li confronta con questi file.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** ADR 0060, punto 2; ADR 0035, punti 9–12; D12, D13,
  D17; decisione RT19 del 2026-12-08 (punto 4).
