# DXF di prova della tappa 0.8.2

Disegni preparati da Claude Code sul PC del responsabile, con AutoCAD 2021
completo (`accoreconsole` in inglese) e il modello `acadiso-Tecnigrafo.dwt`,
come vuole la decisione del 2026-11-28 «File di prova preparati da Claude con
AutoCAD 2021» ([DECISIONI.md](../../DECISIONI.md)). Sono l'elenco di lavoro
della [#921](https://github.com/Matleyx78/tecnigrafo/issues/921) per la scheda
[0.8.2](../0.8.2-curve.md) (sezione «Da preparare prima dell'apertura»).
Stanno nel repository
[Matleyx78/dxf-test-file](https://github.com/Matleyx78/dxf-test-file) (CC0), in
DXF 2018, in millimetri (`$INSUNITS` 4, `$MEASUREMENT` 1), nella radice come gli
altri `autocad-*`. Accanto a ogni disegno la ricetta eseguita (`.scr`) e la
**cronologia dei comandi** (`.txt`), **in inglese**: richieste e messaggi dei
comandi di Tecnigrafo si prendono da lì. Fa eccezione la parte a mano di
`autocad-spline-a-mano`, in italiano (sotto).

Chi scrive i riferimenti legge il risultato di AutoCAD con l'oracolo ezdxf
(ADR 0020; per la `SPLINE` dal pacchetto PT2 della tappa); i valori attesi si
copiano dal log dell'oracolo, non si calcolano a mano e non si ricavano da
Tecnigrafo. I valori geometrici delle costruzioni di solid-space (punti di
controllo di un'interpolazione, intersezioni, curve parallele, raccordi) si
prendono dall'archivio dei casi di solid-space, che li confronta con questi
stessi file (ADR 0030, punto 14). I casi di riferimento li assegna il piano
della tappa. Commit e hash SHA-256 sono in «File pubblicati».

| File | Che cosa contiene |
|---|---|
| `autocad-spline-passaggi.dxf` | otto `SPLINE` per punti di passaggio, con la `SPLINE` da riga di comando: S1 tangenti predefinite; S2 tangente iniziale e finale; S3 solo l'iniziale; S4 solo la finale; S5 tolleranza 0,85 (data dopo il secondo punto); S6 chiusa con *Close*; S7 chiusa con una tangente; S8 chiusa, tolleranza 1,3 e una tangente. Nodi *Chord* (la `SPLINE` da riga di comando non ha *Knots*) |
| `autocad-spline-vertici.dxf` | `SPLINE` per vertici di controllo, da `PLINE` → `PEDIT` *Spline* → `SPLINE` *Object*: V2 grado 2; V3 grado 3; V5 e V10 grado 3 poi *Refine* *Elevate order* 6 e 11; VC da una polilinea chiusa (chiusa e periodica); VE aperta con il primo e l'ultimo vertice nello stesso punto. Il grado 1 da script non si fa (sta in `autocad-spline-a-mano`) |
| `autocad-spline-razionali.dxf` | pesi cambiati con `SPLINEDIT` *Refine* *Weight*: R1 aperta di grado 3 (vertice 2 peso 2,7, vertice 4 peso 0,45); R2 chiusa e periodica (vertice 1 peso 1,85, vertice 3 peso 3,2); R3 aperta di grado 2 (vertice 2 peso 4,1); R4 per punti di passaggio (vertice 3 peso 0,6) |
| `autocad-splinedit.dxf` | `SPLINEDIT` opzione per opzione, ogni opzione su una copia, così prima e dopo stanno nel file. Colonna F (base per 5 punti di passaggio): F1 *Close*, F2 *Close* poi *Open*, F3 *Join* con una linea, F4 e F5 *Polyline* con precisione 4 e 25, F6 *Reverse*, F7–F13 *Fit data* *Add*, *Delete*, *Kink*, *Move*, *Purge*, *Tangents*, *toLerance* 0,65. Colonna V (base per vertici): V1–V5 *Refine* *Add*, *Delete*, *Elevate order* 6, *Move*, *Weight* 1,95; V6 *Move vertex* |
| `autocad-curve-modifica.dxf` | ellissi e spline nei comandi di modifica, prima disegnate e poi modificate: a y 0 `TRIM` (T1 linea con un'ellisse, T2 linea con una spline, T3 ellisse con una linea, T4 spline con una linea); a y 100 `EXTEND` (X1 linea fino a un'ellisse, X2 linea fino a una spline, X3 arco d'ellisse fino a una linea, X4 spline fino a una linea); a y 200 `OFFSET` (O1 ellisse 3,7 fuori, O2 arco d'ellisse 2,9 dentro, O3 spline 4,3 sopra); a y 300 `FILLET` con raggio 3,1 (F1 ellisse intera e linea, F2 arco d'ellisse e arco, F3 due ellissi, che AutoCAD rifiuta, F4 spline e linea); a y 400 `JOIN` (J1 due archi della stessa ellisse, J2 spline con una linea e un arco d'ellisse, J3 due spline, J4 spline e linea); a y 500 `BREAK` con *First point* su linea, arco, cerchio, ellisse intera, arco d'ellisse, spline, polilinea; a y 600, 660 e 720 `LENGTHEN` *DElta* 4,2, *Percent* 117, *Total* 47,3 su linea, arco, polilinea, arco d'ellisse e spline aperta |
| `autocad-spline-blocco.dxf` | blocco `SPLINE_BLK` (base 0,0) con una spline per punti di passaggio e una per vertici; I1 inserito in 60,10 con scala X 2, Y 1, lasciato com'è; I2 lo stesso in 60,50, esploso; I3 in 60,100 con scala X 2, Y 1 e rotazione 30, esploso |
| `autocad-retini-curvi.dxf` | retini da un punto interno: H1 metà superiore di un'ellisse chiusa da una linea, `ANSI31`; H2 una spline chiusa da una polilinea, `ANSI37` scala 0,8; H3 un rettangolo con un'ellisse intera come isola, `ANSI31` scala 1,5 angolo 15; H4 un rettangolo con una spline chiusa come isola, `NET` |
| `autocad-curve-tipi-linea.dxf` | il tipo di linea `TRATTO` (5, −2, da `tratto-simbolo.lin`) su C1 spline per punti di passaggio, C2 ellisse intera, C3 arco d'ellisse; blocco `STIRATO` con P1 polilinea larga 0,8 con due archi, `TRATTO`, `PLINEGEN` spento, e P2 la stessa forma larga 0,6 con *Ltype gen* acceso; I1 inserito con scala X 2, Y 1; I2 lo stesso, esploso (per la [#762](https://github.com/Matleyx78/tecnigrafo/issues/762), che passa alla 0.8.5) |
| `autocad-spline-a-mano.dxf` | fatto **a mano** dal responsabile nella riga di comando di AutoCAD 2021 con interfaccia, perché *Method*, *Knots* e *Degree* esistono solo nella `SPLINE` nuova: K1–K3 i 5 punti di S1 di `autocad-spline-passaggi` (spostati in Y di 0, 40 e 80) con *Knots* *Chord*, *Square root* e *Uniform*; G1 grado 1 per vertici, aperta; G2 grado 1 per vertici, chiusa con *Close*. Poi la ricetta ha riaperto il DWG, l'ha risalvato e ripulito come gli altri |
| `autocad-curve-modifica-2.dxf` | il seguito di `autocad-curve-modifica` (piano, «File di prova che mancano»): a y 0 `TRIM` (T1 spline con una spline, T2 ellisse con una spline, T3 ellisse con un'ellisse, T4 e T5 la stessa ellisse intera fra due linee, scelta dai due lati); a y 100 `EXTEND` (X1 arco d'ellisse fino a un'ellisse, X2 e X3 spline fino a un arco e a un cerchio, dai due estremi); a y 200 `OFFSET` (O1 spline chiusa, O2 razionale, O3 di grado 2, O4 *Through*, O5 ellisse verso l'interno oltre il raggio di curvatura minimo); a y 300 `FILLET` raggio 2,7 (F1 ellisse intera e spline, F2 due spline, F3 spline e arco, F4 e F5 arco d'ellisse e linea dai due lati, F6 raggio 0 fra spline e linea); a y 400 `JOIN` (J1 due archi che chiudono un'ellisse, J2 due archi con un vuoto, J3 arco d'ellisse sorgente con una linea, J4 spline con una polilinea) e J5 `SPLINEDIT` *Join* con un arco d'ellisse |
| `autocad-break-lengthen.dxf` | a y 0 e 40 `BREAK` (B1–B2 senza *First point*; B3–B6 con `@`, **da non usare come riferimento**, sotto; B7 `BREAKATPOINT`; B8 secondo punto oltre l'estremo; B9 e B10 polilinea chiusa antioraria e oraria; B11 spline chiusa; B12 e B13 cerchio nei due ordini; B14 cerchio con lo stesso punto; B15 testo); a y 80–160 `LENGTHEN` (L1–L9 misura, anche di oggetti chiusi; L10–L15 *DElta* *Angle*, *DElta* negativo, *Percent*, *Total* *Angle*, *Total* più lungo di una spline; L16–L19 *DYnamic* con il punto scritto e *Undo*); a y 200–320 `EXPLODE` di una spline, `SCALE` 1,37, `ROTATE` 27,5 e `MIRROR` di SF (per passaggi, con le tangenti) e SV (per vertici), un inserimento a scala 1 esploso |
| `autocad-spline-snap.dxf` | 40 `LINE` che finiscono con uno snap sulle spline: a y 0 `_end`, `_mid`, `_nea`, `_per`, `_tan` su SA–SE (aperte e chiuse, per passaggi, per vertici, razionale); a y 100 e 200 `_int` di SX (per passaggi) e SR (razionale) con linea, arco, cerchio, ellisse, polilinea e spline; a y 300 `_int` di due chiuse. I punti attesi calcolati in una sonda con `vlax-curve-*` coincidono entro 5e-4 |
| `autocad-spline-sqrt.dxf` | K2 e K3 di `autocad-spline-a-mano` con i loro punti di passaggio, aperte e risalvate da AutoCAD: escono rifatte con *Chord* (uguali a K1), con `70` 1064 (decisione D7 corretta il 2026-12-01). Il disegno di partenza non è di AutoCAD e non è pubblicato |
| `autocad-spline-cv-a-mano.dxf` | fatto **a mano** dal responsabile in **AutoCAD LT 2026** con l'interfaccia in inglese (la console di LT ha anche lei la `SPLINE` vecchia): C1–C3 *CV* aperte di grado 2, 3 e 5; C4 e C5 *CV* chiuse di grado 3 e 2; C6 *CV* di grado 5 con 4 punti; C7 gradi 0 e 11 e *Undo*; F1 *Fit* con *toLerance* 0,7; F2 *Fit* chiusa; F3 e F4 *Fit* *Square root* e *Uniform*. Poi la ricetta (console di LT 2026) ha aggiunto BK1–BK4 (`BREAK` con *First point* e lo stesso punto due volte) e BP1–BP4 (`BREAKATPOINT`) e l'ha ripulito. La cronologia ha prima la parte a mano, poi quella della ricetta, tutte e due in inglese |
| `autocad-spline-tolleranza.dxf` | S5 di `autocad-spline-passaggi` scritta con i punti di controllo interni spostati di +0,3 in X (passaggi, `44` 0,85, nodi e `70` invariati), aperta e risalvata da AutoCAD LT 2026: torna con i punti di controllo di S5, cifra per cifra; lo stesso con +0,1, con la curva dentro la tolleranza (decisione D11 del 2026-12-02). Il disegno di partenza non è di AutoCAD e non è pubblicato |
| `autocad-splinedit-2.dxf` | `SPLINEDIT` su spline per vertici (AutoCAD LT 2026, console): *Close* e *Close* poi *Open* di aperte di grado 3 e 2 (A3, A2); *Open*, *Open* poi *Close* e *Move vertex* del primo punto di chiuse da `PEDIT` (K3, K2, `70` 11); *Refine* *Delete* del secondo, quarto e settimo punto di R3 (grado 3, 8 punti) e del terzo di R2 (grado 2); `SPLINEDIT` su una linea |
| `autocad-curve-modifica-3.dxf` | (AutoCAD LT 2026, console) `BREAK` con lo stesso punto due volte su due ellissi intere (B1 sulla giunzione, B2) e su due spline chiuse (B3, B4); `LENGTHEN` su archi d'ellisse: L1 *DElta* *Angle* 23, L2 *Total* *Angle* 131, L3 e L4 *DYnamic* con il punto fuori e sull'ellisse, L5 *Total* oltre il giro intero, L6 *Total* appena sotto |
| `autocad-lengthen-2.dxf` | (AutoCAD LT 2026, console) `LENGTHEN` *DElta* *Angle* su una linea e su un segmento dritto di polilinea; *DElta* *Angle* che porta un arco di 300° a 360° e oltre; *Total* *Angle* 360 e 400 (rifiutati alla domanda, poi 338 e 341) |
| `autocad-splinedit-3.dxf` | (AutoCAD LT 2026, console) `SPLINEDIT` *Fit data* su P (5 punti di passaggio) e Q (F9 di `autocad-splinedit` salvata e riaperta, `70` 1288): *Close* e *Open* del sottomenu, due *Kink* di fila, *Add*, *Close*, *Purge* e *toLerance* dopo un *Kink* e su Q |

## Che cosa si è visto nei disegni

Da sapere per chi scrive le schede e i riferimenti; i valori si leggono
comunque con l'oracolo.

- **Due versioni dei comandi.** Da script si hanno le versioni da riga di
  comando: la `SPLINE` «vecchia» (`Specify first point or [Object]:`, senza
  *Method*, *Knots*, *Degree*; ignora anche `SPLMETHOD`, `SPLKNOTS`,
  `SPLDEGREE`) e la `SPLINEDIT` in cui *Edit vertex* si chiama ***Refine*** e
  *Move vertex* sta nel primo menu. La `SPLINE` vecchia usa i nodi *Chord*:
  K1, fatta con la `SPLINE` nuova e *Chord*, è uguale a S1 codice per codice.
- **Il gruppo 70.** Oltre a 1 (chiusa), 2 (periodica), 4 (razionale) e 8
  (piana), le spline per punti di passaggio hanno 1024 e uno fra 32 (*Chord*),
  64 (*Square root*) e 128 (*Uniform*): K1, K2 e K3 sono 1064, 1096 e 1160. I
  bit restano anche quando i punti di passaggio si perdono.
- **Chiusa e periodica.** Una spline chiusa con *Close* è anche periodica (S6:
  `70` 1067). Una spline chiusa nata in una sessione e salvata **dopo una
  riapertura** perde il bit della periodica: G2 (`70` 2059 nella seduta, 9 nel
  file) e la spline dell'`OFFSET` di un'ellisse (`70` 11 nella seduta, 9 dopo
  la riapertura). Fanno fede i valori dei file pubblicati.
- **Chi perde i punti di passaggio.** Un peso cambiato toglie la periodicità e
  i punti di passaggio; li tolgono anche *Kink*, *Purge*, `TRIM`, `BREAK` (sul
  secondo pezzo), `EXTEND` ed `EXPLODE` di un inserimento. Nel file risalvato
  K2 e K3 (*Square root* e *Uniform*) non hanno più i punti di passaggio, K1
  (*Chord*) sì.
- **Tangenti.** Una tangente data come punto si salva come versore (gruppi
  12/22/32 e 13/23/33), opposto alla direzione dal primo punto al punto dato.
- **Spline per vertici della `SPLINE` nuova.** Nodi uniformi agganciati agli
  estremi (G1: 0, 0, 1, 2, 3, 4, 4); G2, chiusa con *Close*, comincia dal suo
  ultimo vertice e lo ripete in fondo.
- **Ellissi.** `TRIM` di un'ellisse lascia un `ELLIPSE`; l'`OFFSET` di
  un'ellisse dà una `SPLINE` chiusa di grado 3 con 64 punti di controllo,
  quello di un arco d'ellisse una di 12.

### Nei file pubblicati dopo il piano

- **AutoCAD rifà le spline per passaggi.** Rileggendo un DXF, AutoCAD rifà con
  *Chord* ogni spline che ha i punti di passaggio: i nodi di SF dopo `SCALE`
  1,37 risultano moltiplicati per 1,37 (`autocad-break-lengthen`), e K2 e K3
  scritte con i punti tornano uguali a K1 (`autocad-spline-sqrt`). Da qui le
  decisioni D4 e D7 del 2026-12-01.
- **`BREAK` con `@`.** Nella console (2021 e LT 2026) `@` non vale il punto
  scelto e `BREAK` cancella un pezzo, non sempre lo stesso: **B3–B6 di
  `autocad-break-lengthen` non sono riferimenti**. Con l'interfaccia di LT 2026
  `BREAK`, oggetto, `@` divide l'oggetto in due nel punto scelto, come dice la
  regola N1 (prova a mano descritta nella pull request 30 di dxf-test-file; il
  suo disegno non è pubblicato). Per i casi di `@` valgono BK1–BK4 e BP1–BP4 di
  `autocad-spline-cv-a-mano`, che dividono nello stesso modo. Con l'interfaccia
  un arco diviso può avere `50` = 360: il lettore lo porta a 0, come l'oracolo.
- **`BREAK` sugli oggetti chiusi.** Su una polilinea chiusa si toglie il tratto
  antiorario dal primo al secondo punto, qualunque sia il suo verso, e la
  polilinea aperta che resta segue il verso di partenza (B9, B10); su una
  spline chiusa il tratto nel verso della spline (B11). Sul cerchio con lo
  stesso punto: `Arc cannot be full 360 degrees`; su un testo: `Object can't be
  broken`.
- **`LENGTHEN`.** Misura anche gli oggetti chiusi (senza angolo), ma non li
  cambia: `Cannot LENGTHEN this object.`, come per *DElta*, *Percent* e *Total*
  più lungo su una spline; *DYnamic* su una spline: `Cannot LENGTHEN this
  object by dynamic point.`; una lunghezza che arriva a 0: `Results in zero
  length geometry.`. Al primo `LENGTHEN` della sessione AutoCAD propone il modo
  dell'ultima volta, che sta nel registro: i casi scelgono sempre il modo.
- **`EXPLODE`:** di una spline, `Cannot explode SPLINE`; di un inserimento a
  scala 1, la spline esplosa tiene i punti di passaggio.
- **`OFFSET`:** di una spline chiusa, una chiusa non periodica (`70` 9); di una
  razionale, una non razionale; di una di grado 2, una di grado 3; di
  un'ellisse verso l'interno oltre il raggio di curvatura minimo, nessun
  messaggio e due spline aperte senza le code.
- **`FILLET`:** AutoCAD raccorda ellisse e spline (l'ellisse intera resta
  intera), due spline, spline e arco; di un arco d'ellisse resta il tratto dal
  lato scelto; con raggio 0 spline e linea si accorciano fino allo stesso
  punto.
- **`JOIN`:** due archi della stessa ellisse che la chiudono diventano
  un'`ELLIPSE` intera senza domande; con un vuoto, un arco solo che lo riempie;
  un arco d'ellisse come sorgente accetta solo archi d'ellisse (`Select
  elliptical arcs to join to source or [cLose]`); spline e polilinea, o
  `SPLINEDIT` *Join* con un arco d'ellisse, danno una spline razionale con i
  pesi 1.
- **`TRIM` di un'ellisse intera fra due linee** toglie solo la calotta dal lato
  scelto, oltre la linea di quel lato; i tagli e i prolungamenti di una spline
  danno spline senza punti di passaggio (`EXTEND` all'inizio con nodi
  negativi).
- **La `SPLINE` nuova** (LT 2026, `autocad-spline-cv-a-mano`): la *CV* chiusa
  si scrive con punti di controllo nuovi, il primo uguale all'ultimo, e nodi
  agganciati (C4, C5); una *CV* di grado 5 con 4 punti diventa di grado 3 senza
  messaggio (C6); i gradi 0 e 11 ripetono la domanda senza messaggio; un grado
  uguale a quello corrente non viene preso e la domanda si ripete (Tecnigrafo
  non lo copia: DECISIONI.md, 2026-12-01). Una *Fit* chiusa, *Square root* o
  *Uniform* si salva senza punti di passaggio. Le richieste esatte in inglese
  sono nella cronologia.

## Seduta in AutoCAD per l'ADR della `SPLINE`

Risposte del 2026-11-29 (commento «DXF di prova della 0.8.2 e risposte della
seduta» della [#921](https://github.com/Matleyx78/tecnigrafo/issues/921)), da
AutoCAD 2021 completo e non da AutoCAD LT. La conferma in LT è facoltativa.

1. **`EXPLODE` di una spline:** «Cannot explode SPLINE»: la spline resta
   com'è (nella cronologia di `autocad-break-lengthen`, E1).
2. **`JOIN` di due spline che si toccano:** una `SPLINE` sola, per vertici
   (`70` 8, 9 punti di controllo), senza punti di passaggio. **Spline con una
   linea:** una `SPLINE` **razionale** (`70` 12, tutti i pesi 1). Con una linea
   come oggetto di origine `JOIN` chiede solo `Select lines to join to source`:
   archi d'ellisse e spline non si uniscono. Con una spline come origine
   (`Select any open curves to join to source`) unisce anche una linea e un
   arco d'ellisse insieme: `2 objects joined to source`, una spline razionale
   di 14 punti di controllo. `SPLINEDIT` *Join* fa lo stesso con una linea
   (`70` 12).
3. **`SPLINEDIT` su una spline chiusa:** per passaggi il menu è
   `[Fit data/Open/Move vertex/Refine/rEverse/convert to Polyline/Undo/eXit]`
   e *Fit data* è `[Add/Open/Delete/Kink/Move/Purge/Tangents/toLerance/eXit]`:
   in tutti e due *Close* diventa *Open*. Per vertici il menu è
   `[Open/Move vertex/Refine/rEverse/convert to Polyline/Undo/eXit]`, senza
   *Fit data*. *Open* dopo *Close* ridà la spline aperta per passaggi, con i
   suoi punti (copia F2).
4. **`FILLET` fra un'ellisse intera e una linea:** l'ellisse **non si
   taglia**; la linea si accorcia e nasce l'arco di raccordo. Fra due ellissi:
   `Unable to fillet curves.`
5. **`LENGTHEN` *DElta* su una spline aperta:** `Cannot LENGTHEN this object.`,
   la spline non cambia (lo stesso con *Percent*). Con *Total* più corto della
   spline, la spline si **accorcia** e perde i punti di passaggio.
6. **`OFFSET` di un'ellisse:** una `SPLINE` chiusa di grado 3 con **64 punti
   di controllo**; quello di un arco d'ellisse ne ha 12.

## Come sono fatte le ricette

- Ogni ricetta comincia con un commento che dice che cosa disegna, oggetto per
  oggetto, e finisce rimettendo ai valori del modello le variabili che ha
  cambiato (`SPLINETYPE`, `FILLETRAD`, `HPNAME`, …).
- Ogni oggetto ha valori suoi, unici e riconoscibili (mai tutti zero o i
  valori predefiniti), così gli stessi file servono anche al confronto dei bit
  fra DWG e DXF della 0.8.3.
- I punti si danno con `_non`, così nessuno snap li sposta; dove si sceglie un
  oggetto sullo schermo c'è prima uno `ZOOM` *Extents*.
- Le copie di `autocad-splinedit` si scelgono con variabili di AutoLISP: le
  ricette vanno in AutoCAD completo, non in LT.

## File pubblicati

Commit `8541b026b8a33c1f6bacc37b1ee68d914daa1d60` di
[Matleyx78/dxf-test-file](https://github.com/Matleyx78/dxf-test-file/tree/8541b026b8a33c1f6bacc37b1ee68d914daa1d60)
(pull request 5–13, una per file), fine riga CRLF. I DXF sono ripuliti come gli
altri del repository (`$LASTSAVEDBY` vuoto, GUID sostituiti, stampante
`none_device`, codice di prodotto vuoto). Hash ricalcolati sui file del commit
per questo documento: uguali a quelli dell'ultimo commento della #921.

| File | Programma | SHA-256 |
|---|---|---|
| `autocad-spline-passaggi.dxf` | AutoCAD 2021 | `a0010ad0d7262916d8207ecb2d8fc6c622df484ec14be516c214958feb0a3d7b` |
| `autocad-spline-passaggi.scr` | AutoCAD 2021 | `30907e29c09b279aa0165c2a9b2c7c177820a96b47a78040b3344b6e33fd87fb` |
| `autocad-spline-passaggi.txt` | AutoCAD 2021 | `8fdbc5fd8df20b4c0a154876316fdadc0c578ca5f69614e5e8ac94d6a92870d8` |
| `autocad-spline-vertici.dxf` | AutoCAD 2021 | `05a2e7781aca222c76945e7babcfbaabfa1698108811fd8f224078768061ecd4` |
| `autocad-spline-vertici.scr` | AutoCAD 2021 | `e08a6d0027c80aa1acb480edb786a797978847f21402e2249758813d7f94dbab` |
| `autocad-spline-vertici.txt` | AutoCAD 2021 | `f06b8eab10c8f9b6685dcb8707cb0f6da9a6438140a3df42278965baff7f9ac0` |
| `autocad-spline-razionali.dxf` | AutoCAD 2021 | `a62e89cefa84251e02d22b7899f1a611825b1ad12602d9223142904bfd5a0b6e` |
| `autocad-spline-razionali.scr` | AutoCAD 2021 | `01b00c89cffb2a561d03984a98c7977b3df4620ba46b645d5c116e6ca64d8024` |
| `autocad-spline-razionali.txt` | AutoCAD 2021 | `1bbe046288c3cf0c0e9e14688dc9d9daf2061373ce53772ca223a35114751628` |
| `autocad-splinedit.dxf` | AutoCAD 2021 | `fb1fb14131e98ada48da77a73f44c82a73534a7a9388573ef7740510db6424b5` |
| `autocad-splinedit.scr` | AutoCAD 2021 | `14bacc80b72f3e5b2543c69cc487b26fce59f0ccdeabb3cd2e20073e2cea73af` |
| `autocad-splinedit.txt` | AutoCAD 2021 | `9ffc90170f7d8e5227aa8dd528f4cbfeb157c89c8b7e2c65c06598133f3337cd` |
| `autocad-curve-modifica.dxf` | AutoCAD 2021 | `310cd38cc1a207a1c305579600605c9532c7ddff734a33eb7a4f4314ee0b8431` |
| `autocad-curve-modifica.scr` | AutoCAD 2021 | `de3ac122e002c7787172774c7f941438c0c10be1548901b9c26859593c7a3827` |
| `autocad-curve-modifica.txt` | AutoCAD 2021 | `7288ee48e9283fa813588cbb284e20926157f0f8ff54196f91faefdb5ef82779` |
| `autocad-spline-blocco.dxf` | AutoCAD 2021 | `6b13255e3b3e3b782307523c25a6de29e133ece1bdcb09828f819b73bb86f1e9` |
| `autocad-spline-blocco.scr` | AutoCAD 2021 | `050932cecab3e49a31240f04e5ca99d6efbd04e90f2ffc9e56232d6c6e17db9d` |
| `autocad-spline-blocco.txt` | AutoCAD 2021 | `aff45fc3f27f214294897d631d680ed2958c5a756187cf00439080b104b2b7a3` |
| `autocad-retini-curvi.dxf` | AutoCAD 2021 | `d4f6794960f8d5a8dc7ca14f0f870fcc256bf59206edc149fbb158b6d8821b35` |
| `autocad-retini-curvi.scr` | AutoCAD 2021 | `97c2d868579962ab865e0d11b6a9c2c4ee9139156fca0157811dc162a7c186b0` |
| `autocad-retini-curvi.txt` | AutoCAD 2021 | `f2ece8c54ccb0a9d5e1dba1677c3c252e54aebc671c0be00bc5d2803f56d3ec2` |
| `autocad-curve-tipi-linea.dxf` | AutoCAD 2021 | `7bd40270ca9642daf16bce7191b0495750a0cc4dd1b908dfc10d1945071da773` |
| `autocad-curve-tipi-linea.scr` | AutoCAD 2021 | `f3e237e1a3ff5ae1f52a64bb2671721c8a7862b349b59831ed4d771b684eeff5` |
| `autocad-curve-tipi-linea.txt` | AutoCAD 2021 | `ca733d4c908794021d8a643724a1c46148ac9191785ffbc4f60d4edd0b0ac837` |
| `autocad-spline-a-mano.dxf` | AutoCAD 2021 (a mano) | `c51be59c304f393c7a551493541a646964e704c82c9a0303e464c1a7edaf2e18` |
| `autocad-spline-a-mano.scr` | AutoCAD 2021 (a mano) | `823fcce8eb80229d9f27079ca847f6d1e4b98dfe37e7aca8eb25d3ed1cad17b7` |
| `autocad-spline-a-mano.txt` | AutoCAD 2021 (a mano) | `6d1407061db51b54a3eff431c6f021e33f66db18a2693cc44834f48570a3c60f` |

### File pubblicati dopo il piano

Commit `6946ece453729592d618ac836e4af7931ed69b42` di
[Matleyx78/dxf-test-file](https://github.com/Matleyx78/dxf-test-file/tree/6946ece453729592d618ac836e4af7931ed69b42)
(pull request 26–30), fine riga CRLF, ripuliti come gli altri. Hash ricalcolati
sui file del commit: uguali a quelli delle pull request.

| File | Programma | SHA-256 |
|---|---|---|
| `autocad-curve-modifica-2.dxf` | AutoCAD 2021 | `4cb20ebcfeb12dad4671264cb1578858e9afd720a8a939f52955b3edc7d1e820` |
| `autocad-curve-modifica-2.scr` | AutoCAD 2021 | `0d09bb72027c67196e4304592b387f3e15cbde2a8f5485a1257312fdfa6e167d` |
| `autocad-curve-modifica-2.txt` | AutoCAD 2021 | `157bee4ce7865a291af1e53778342126365364941c190d733f3b83a05d7a3ea3` |
| `autocad-break-lengthen.dxf` | AutoCAD 2021 | `e1644da1c9d5b865cc7dceef2fa94ff318f2a4326857181ee67742bb06e20090` |
| `autocad-break-lengthen.scr` | AutoCAD 2021 | `41ed9c335bd0c1906a3921ff679956a0f148a452d5a4dc05e0f3651a7a1a588a` |
| `autocad-break-lengthen.txt` | AutoCAD 2021 | `ac002a0f8395eb3527aaa2afde5b8d938213c39daf580740ac6beb4f71e3f274` |
| `autocad-spline-snap.dxf` | AutoCAD 2021 | `24e668eb9e62bb5825a98fbcf9ef28554f71d266c0a0508dd9f6c3d55eac0957` |
| `autocad-spline-snap.scr` | AutoCAD 2021 | `7f4fab932c435e8a6cc652b12971d35d07b95f75bd7e2eebcb7f83ffbc61464a` |
| `autocad-spline-snap.txt` | AutoCAD 2021 | `20336c1e8978cf673036e43ee46ae1d4b44d1542b6ca2d57ab448f305a8dff38` |
| `autocad-spline-sqrt.dxf` | AutoCAD 2021 | `ad57268ed9dffa5a4393734439317f5e6c8ced2fd6bed8bccfc824c5a4ed4080` |
| `autocad-spline-sqrt.scr` | AutoCAD 2021 | `2420cfe4b28ba57234d98d9fb43b094654a1239d9bb04d238083a1993e545a5c` |
| `autocad-spline-sqrt.txt` | AutoCAD 2021 | `f2b52069d9081ce1d95a1d5d01b012f31d01684d962b3a840d37b3a4deef8153` |
| `autocad-spline-cv-a-mano.dxf` | AutoCAD LT 2026 (a mano) | `8e1d7ba6f26e6c6b87f76140710cc78ab3e08a9af9e493707bcd5509bd7f17ca` |
| `autocad-spline-cv-a-mano.scr` | AutoCAD LT 2026 (a mano) | `123da85001d80528ca6d7c149d840c7c9b12980145da06be736a39fde6711b14` |
| `autocad-spline-cv-a-mano.txt` | AutoCAD LT 2026 (a mano) | `81841f8f0aefd263cadc84e6c23d969f1e4644a1544b8b22df09e1ba45d8b3cc` |

### File pubblicati dopo le schede

[dxf-test-file#31](https://github.com/Matleyx78/dxf-test-file/pull/31), unita
in `main` al commit [`a81f447`](https://github.com/Matleyx78/dxf-test-file/tree/a81f44715b6e2fa475d67a59e4d67ff12e74d0b0),
AutoCAD LT 2026; hash ricalcolati sui file del commit, uguali a quelli della
pull request:

| File | SHA-256 |
|---|---|
| `autocad-spline-tolleranza.dxf` | `4d640c934e9137caa51790d32d1a7b5ad39bad91a9d3406d298a37b0bfc6fd1e` |
| `autocad-spline-tolleranza.scr` | `e68d717a25b3ef29fdbb900e218af9eddcce71b0bea5684341cdb6ca79138a8d` |
| `autocad-spline-tolleranza.txt` | `f2b52069d9081ce1d95a1d5d01b012f31d01684d962b3a840d37b3a4deef8153` |

## Ramo registrato a mano

Il 2026-12-02 il responsabile ha disegnato in AutoCAD LT 2026, con
l'interfaccia in inglese, una `SPLINE` nuova per punti di passaggio con le due
tangenti, per la scheda PT14 (piano, sezione 5, «Rami da registrare»). Nessun
file pubblicato. La cronologia, senza la riga dello `ZOOM`:

```text
Command: SPLINE
Current settings: Method=Fit   Knots=Chord
Specify first point or [Method/Knots/Object]: M
Enter spline creation method [Fit/CV] <Fit>: F
Current settings: Method=Fit   Knots=Chord
Specify first point or [Method/Knots/Object]: 20,20
Enter next point or [start Tangency/toLerance]: T
Specify start tangent: 10,40
Enter next point or [start Tangency/toLerance]: 40,30
Enter next point or [end Tangency/toLerance/Undo]: 60,10
Enter next point or [end Tangency/toLerance/Undo/Close]: T
Specify end tangent: 90,30
```

Il `LIST` della spline: 5 punti di controllo (20,20; −54,5356,169,0712;
94,9847,−47,9834; 52,1554,4,7702; 60,10), 3 punti di passaggio, tolleranza
1E-10, *Start Tangent* (−10, 20) ed *End Tangent* (0,8321, 0,5547).

Che cosa dice:

- dopo *start Tangency* la domanda del secondo punto si ripete; *end Tangency*
  chiude il comando;
- la tangente iniziale va dal primo punto verso il punto dato, quella finale
  dall'ultimo punto verso il punto dato;
- nella sessione AutoCAD usa la tangente iniziale **non normalizzata**: il
  secondo punto di controllo è il primo più `t1 / 3` volte (−10, 20), con `t1`
  la distanza fra i primi due punti di passaggio; la finale invece è un
  versore. Nel file le due tangenti sono versori (S2–S4), e rileggendo il DXF
  AutoCAD rifà la spline dai punti di passaggio: la curva che Tecnigrafo dà
  (`spline_fit.hpp`, versori) è quella di AutoCAD dopo la riapertura.

### Che cosa si è visto in `autocad-splinedit-2` e `autocad-curve-modifica-3`

Dalla descrizione di [dxf-test-file#32](https://github.com/Matleyx78/dxf-test-file/pull/32),
riletta sui file; le schede PT15, PT16 e PT22 lo usano.

- ***Close* di una spline per vertici:** la periodica uniforme sul poligono
  chiuso dei punti di controllo, scritta agganciata come `controlSpline` di
  PT10 (`70` 2059, giunzione sul penultimo punto per il grado 3, a metà del
  lato penultimo–ultimo per il grado 2); i nodi di partenza non contano.
  *Close* poi *Open* torna alla base, cifra per cifra.
- ***Open* di una chiusa:** via l'ultimo punto di controllo e l'ultimo nodo
  interno, `70` 8; i nodi non sono più uniformi. *Open* poi *Close* rifà la
  periodica con nodi uniformi.
- ***Move vertex* del punto 0 di una chiusa:** si muovono 0, l'ultimo, 1 e
  n − 2 dello stesso vettore.
- ***Refine* *Delete*:** via il punto `i` e il nodo `t[min(i + grado, ultimo
  nodo interno)]`.
- **Menu:** su una chiusa niente *Join*; su una linea `Object selected is not a
  spline.`.
- **`BREAK` con lo stesso punto su un'ellisse intera o una spline chiusa:**
  `Cannot break a closed, periodic curve at only one point.`, niente cambia.
- **`LENGTHEN` sugli archi d'ellisse:** la misura senza angolo; *Angle* sul
  parametro (*DElta* e *Total*); *DYnamic* sul punto dell'ellisse lungo la
  retta dal centro al punto dato, non sul più vicino; *Total* oltre la
  lunghezza dell'ellisse intera non cambia niente e non dice niente; un arco
  che passa per 0 si scrive con `42` oltre 2π.

[dxf-test-file#32](https://github.com/Matleyx78/dxf-test-file/pull/32), unita
in `main` al commit [`4f71919`](https://github.com/Matleyx78/dxf-test-file/tree/4f71919),
AutoCAD LT 2026; hash ricalcolati sui file del commit, uguali a quelli della
pull request:

| File | SHA-256 |
|---|---|
| `autocad-splinedit-2.dxf` | `34eb8cb244b100b30e7a52b0d754188c070ad9c24e52ff53c49fbc1c7c287aa9` |
| `autocad-splinedit-2.scr` | `39b0f2bf0792db6c8132f14f17908207ccff9f4728395e52ac9bff8a863abb66` |
| `autocad-splinedit-2.txt` | `fd880ecd9f4d910968c15ccc0f8deb1b707b6082c90089ce206797a1254dfbef` |
| `autocad-curve-modifica-3.dxf` | `ae2453e2401b43045c1c3bdc416a8c4ff2e26f16e797e0010f14715d0aa890df` |
| `autocad-curve-modifica-3.scr` | `66791c67def5703fd612ac854f8f97d60755d33aed0b377c5e94c1d1336d9e5f` |
| `autocad-curve-modifica-3.txt` | `2f4684e803242f1a7c8dca637725d63d7ce5ffd3ad0fb1c3b6a557f8fd0a6f37` |

### Che cosa si è visto in `autocad-lengthen-2` e `autocad-splinedit-3`

Dal commento della pull request delle schede della 0.8.2 e da
[dxf-test-file#33](https://github.com/Matleyx78/dxf-test-file/pull/33); PT4,
PT15 e PT16 lo usano, con la decisione D18.

- ***Angle* di `LENGTHEN`:** su una linea o un segmento dritto `Cannot
  LENGTHEN this object by angle.`; *DElta* *Angle* che porta un arco a 360° o
  oltre `Invalid angle.`, quando si sceglie l'arco; *Total* *Angle* fuori da
  `(0, 360)` rifiutato alla domanda con `Value must be greater than 0 and less
  than 360.`. Gli angoli predefiniti restano nella sessione; una riga vuota
  alla prima domanda prende il modo predefinito.
- ***Fit data* di `SPLINEDIT`:** *Close* e *Open* del sottomenu come quelli
  del menu principale, restando nel sottomenu (*Close* dà `70` 3115, scritta
  senza punti di passaggio, D14); *Kink* fa uno spigolo per punto, e dopo un
  *Kink* nella sessione *Add*, *Close* e *toLerance* perdono lo spigolo; una
  spline `70` 1288 letta da un file ha *Fit data*, perché AutoCAD rifà i punti
  di passaggio dalla curva; *Add* mette il nodo nuovo a metà fra i vicini; sul
  primo punto *Add* chiede *After/Before* (solo in una sonda). Tecnigrafo
  semplifica (D18).
- **Nodi degli spigoli:** rileggendo un DXF, dove quattro nodi interni sono
  uguali entro 1e-9 AutoCAD alza l'ultimo di 1e-8 (anche in F9 di
  `autocad-splinedit`): una lettura dei dati, non una regola; i casi
  confrontano quei nodi con quella tolleranza.

[dxf-test-file#33](https://github.com/Matleyx78/dxf-test-file/pull/33), ramo
`curve/lengthen-2-splinedit-3`, commit `9dc535a` (dopo lo *squash* il commit
su `main` cambia, gli hash no), AutoCAD LT 2026, hash ricalcolati sui file del
ramo:

| File | SHA-256 |
|---|---|
| `autocad-lengthen-2.dxf` | `ef2849f7395d9ec6d3b3dee8a70ea7181a456b78fc8284253526e775ba8c4ed5` |
| `autocad-lengthen-2.scr` | `e7fe8bc0aa0e3e4adbffcf3d866806ec6d0ea8984bd90bb0fdd45f154044f0e1` |
| `autocad-lengthen-2.txt` | `d06c88d5a145296b6d4ed78df8029a30a1a88686e9dceaf1221a72e535f97797` |
| `autocad-splinedit-3.dxf` | `1240f86f377ee75916d834cb79c8c5c91f94cabe8eebc980beb3cceb1310ef43` |
| `autocad-splinedit-3.scr` | `1f2d79a9733939ea4685efff15685a93733b7213cefb43b4a84707de38cf2168` |
| `autocad-splinedit-3.txt` | `5f1998907f4240cdb25fffc60533db37aafdd9a380459aeca738d1fdcdfd5105` |

