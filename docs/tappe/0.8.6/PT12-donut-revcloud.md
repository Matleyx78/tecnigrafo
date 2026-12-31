# [0.8.6-PT12] `cmd`: `DONUT` e `REVCLOUD`

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.6-RT12]` (#…), agente claude
- **Dipende da:** PT2, PT5, RT12
- **Modulo:** `cmd`
- **Da leggere:** `cmd/src/commands/rectang_command.cpp` e `polygon_command.cpp` (polilinee
  chiuse); `core/include/tg/core/polyline.hpp`, `tolerance.hpp` (`ToleranceRule`) e
  `measure.hpp` (`signedAreaOf`, di [PT5](PT5-misure.md));
  [REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 1, punto 10; le cronologie e i
  disegni di `autocad-ciambelle-nuvole`, `autocad-revcloud-a-mano` e
  `autocad-086-integrazioni`

## File

- `cmd/include/tg/cmd/commands/donut_revcloud_commands.hpp`,
  `cmd/src/commands/donut_revcloud_commands.cpp`
- `cmd/include/tg/cmd/command.hpp` (file comune: i diametri e la lunghezza degli
  archi)
- `tests/cmd/donut_revcloud_commands_test.cpp`

## Cosa fare

1. **`DONUT`** (alias `DO`): diametro interno, diametro esterno, poi un centro
   dopo l'altro finché Invio. Ogni ciambella è una `LWPOLYLINE` chiusa di due
   vertici con bulge 1, raggio `(D + d) / 4` e larghezza costante `(D − d) / 2`;
   il primo vertice è a sinistra del centro, il secondo a destra. Diametro interno
   0: un disco pieno. Diametri uguali: larghezza 0. Interno più grande dell'esterno:
   si scambiano, anche nei valori proposti dopo. I due valori restano per la
   sessione; i primi sono 0,5 e 1. Un interno negativo: `Value must be positive.`;
   un esterno negativo o nullo: `Value must be positive and nonzero.`; la domanda si
   ripete. Un passo di annullamento `Donut`.
2. **`REVCLOUD`** (decisioni D3, D12 e D14): opzioni *Arc length*, *Object*,
   *Rectangular* e *Polygonal*, senza *Freehand*, *Style* e *Modify*. Il risultato è
   una `LWPOLYLINE` di soli archi, larghezza 0, chiusa se lo è il contorno. La
   regola è quella letta in `autocad-ciambelle-nuvole` (C1–C6) per *Object* e in
   `autocad-revcloud-a-mano` (R2–R4, P1) per le altre due, uguale per le tre strade:
   - il contorno, lungo `L`, si percorre dal suo inizio, e i vertici stanno a
     distanza `a`, `2a`, `3a`… **misurata lungo il contorno**, con `a` la lunghezza
     d'arco data. Gli archi sono `n = round(L / a)` (a metà, per eccesso), almeno 1,
     e almeno 2 in un contorno chiuso, dove se `L ≤ a` sono due metà uguali: i primi
     `n − 1` sono lunghi `a`, l'ultimo prende il resto. Gli spigoli
     non sono vertici: si tagliano;
   - il bulge è `tan(27,5°)` = `0,5205670505`, uguale per tutti gli archi, con la
     gobba verso l'esterno: il segno è quello del punto **Il segno del bulge**, qui
     sotto. In un contorno aperto la gobba sta a destra di chi lo percorre (bulge
     positivo);
   - *Object* accetta cerchi (dall'angolo 0, antiorario), ellissi e polilinee chiuse
     **e aperte**; l'originale si cancella; poi `Reverse direction [Yes/No] <No>:`,
     e con *Yes* il bulge cambia segno. Alla fine `Revision cloud finished.`;
   - *Rectangular* parte dal primo spigolo `(x1, y1)` e percorre **prima il lato
     verticale**: `(x1, y2)`, `(x2, y2)`, `(x2, y1)`. **Non è l'ordine di `RECTANG`.** Il
     verso dipende quindi da quale spigolo si dà per primo, e il segno del bulge lo
     segue: negativo se il giro è orario, positivo se è antiorario;
   - *Polygonal* percorre i punti nell'ordine dato, chiusi. Con i punti in senso orario
     non è provato: vale la stessa regola del segno;
   - *Rectangular* e *Polygonal* non chiedono il verso e finiscono senza messaggi.

   **Il segno del bulge di un contorno chiuso** (decisione D14). È **uno solo per tutta la
   nuvola**, anche quando il contorno si incrocia: allora le gobbe stanno all'esterno in un
   lobo e all'interno nell'altro, come in AutoCAD. Nessun messaggio e nessun rifiuto. Si
   prende dalla prima di queste aree che non è zero:
   1. l'area con segno del **contorno**, archi compresi;
   2. l'area con segno del poligono dei **vertici della nuvola**, che per gli spigoli
      tagliati di solito non è zero anche quando la prima lo è;
   3. se sono zero tutte e due, bulge **positivo**: è una differenza dichiarata, perché
      AutoCAD non dice che cosa fa.

   Un'area positiva dà bulge positivo; *Reverse direction* cambia il segno finale. «Zero»
   è la regola di [REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 1, punto 10. La
   seconda area da sola non basta: una nuvola di due archi ha due vertici, e l'area è
   sempre zero.

   Controllata su tutti i disegni: dà il bulge del DXF in ognuno, e in X1–X4, C3, C4 e C6
   anche i vertici.

   | | Contorno | Area del contorno | Area dei vertici della nuvola | *Reverse* | Bulge |
   |---|---|---|---|---|---|
   | X1 | `0,0` `40,30` `0,30` `40,0` | 0 | −3,6 | No | negativo |
   | X2 | lo stesso, al contrario | 0 | 2,4 | No | positivo |
   | X3 | come X1, cominciato da `0,30` | 0 | 3,6 | No | positivo |
   | X4 | `10,0` `40,30` `0,30` `30,0` | 300 | — | No | positivo |
   | C1, C5 | cerchi | positiva | — | No | positivo |
   | C2 | cerchio | positiva | — | Yes | negativo |
   | C3 | rettangolo | 788,92 | — | No | positivo |
   | C6 | rettangolo | 2249,28 | — | Yes | negativo |

   C4 è aperta e non passa di qui: positivo, e con *Yes* negativo. La regola vale anche per
   *Polygonal*, che in AutoCAD non è provato su un contorno che si incrocia.

   | | `L / a` | Archi | Ultimo tratto |
   |---|---|---|---|
   | C1, cerchio di raggio 12,3, arco 7 | 11,04 | 11 | 7,28 |
   | C3, rettangolo 32,6 × 24,2, arco 7 | 16,23 | 16 | 8,6 |
   | C4, polilinea aperta, arco 7 | 7,79 | 8 | 5,5 |
   | C6, rettangolo 56,8 × 39,6, arco 20 | 9,64 | 10 | 12,8 |
   | R2–R4, *Rectangular* 32,6 × 24,2, arco 7 | 16,23 | 16 | 8,6 |
   | P1, *Polygonal* di cinque punti, arco 7 | 21,97 | 22 | 6,81 |
   | X1–X3, contorno che si incrocia, arco 7 | 25,71 | 26 | 5 |
   | X4, due lobi disuguali, arco 7 | 20,69 | 21 | 4,85 |

   **Domande**, quelle dell'interfaccia di AutoCAD 2021 senza le opzioni che non ci
   sono:

   ```text
   Minimum arc length: 7.0000   Maximum arc length: 7.0000   Style: Normal   Type: Rectangular
   Specify approximate length of arc <7.0000>:
   Specify first corner point or [Arc length/Object/Rectangular/Polygonal] <Object>:
   Specify opposite corner:
   Specify start point or [Arc length/Object/Rectangular/Polygonal] <Object>:
   Specify next point:
   Specify next point or [Undo]:
   ```

   La riga `Minimum arc length` si scrive all'avvio e quando cambia il tipo, con la
   lunghezza corrente in tutti e due i posti. `Specify first corner point` o `Specify
   start point` segue l'ultimo tipo usato, che all'inizio è *Rectangular*; dopo la
   lunghezza si torna lì. Invio passa a *Object*. Invio a `Specify next point` chiude il poligono dal terzo
   punto in poi.

   **Differenza dichiarata da AutoCAD:** i nostri archi sono sempre regolari, come con
   `REVCLOUDARCVARIANCE` a 0. In AutoCAD la variabile vale 1 di fabbrica e gli archi
   sono irregolari, con una regola che non pubblica: lo stesso rettangolo ne ha 18 da
   4,81 a 8,73 invece di 16 (R1, che **non è un riferimento**). La variabile non c'è. La
   lunghezza sola invece è di AutoCAD: minima e massima le chiede solo la console.
3. La lunghezza d'arco predefinita dipende in AutoCAD dallo schermo: qui è **15
   unità** del disegno alla prima volta, poi l'ultima data.

## Regole della tappa che valgono qui

- Richieste e messaggi in inglese, dalle cronologie di `autocad-ciambelle-nuvole`, `autocad-revcloud-a-mano` e `autocad-086-integrazioni` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- Le larghezze si disegnano con PT21: fino ad allora una ciambella si vede come
  un cerchio.
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- `DONUT` 0/1, 5/10, 10/5, diametri uguali (larghezza 0), diametro negativo
  rifiutato, tre centri di fila.
- `REVCLOUD` su un rettangolo dato da ognuno dei quattro spigoli, un poligono concavo
  nei due versi, un cerchio,
  una polilinea con archi, una aperta, una chiusa oraria; un contorno più corto della
  lunghezza, aperto e chiuso; `L / a` esatto e a metà fra due interi; gobbe girate.
- Il segno: un contorno che si incrocia con due lobi uguali nei due versi e con due lobi
  disuguali; un cerchio con due soli archi (decide la prima area); un contorno a otto con
  due soli archi (tutte e due le aree zero: positivo); lo stesso contorno a otto lontano
  dall'origine e con coordinate non intere, dove l'area calcolata non è uno zero esatto.

## Fatto quando

- I casi di RT12 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/donut/tre-centri/script.tgs
DONUT
5
10
0,0
20,0

!report
```

Righe da controllare, in `entities:` del rapporto: due `LWPOLYLINE closed=yes
width=2.5`, la prima con `vertex=-3.75,0 bulge=1 vertex=3.75,0 bulge=1`, la seconda
spostata di 20; `undo:` con il solo passo `Donut`. Un secondo caso disegna su un layer
con un colore corrente diverso, e controlla `layer=` e `color=`.

```text
# casi/revcloud/rettangolo/script.tgs
REVCLOUD
A
7
R
10,70
42.6,94.2
!report
```

Dal rapporto, nella riga `LWPOLYLINE`: `closed=yes`, 16 vertici, il primo `10,70`, il
secondo `10,77`, il quinto `13.8,94.2` (lo spigolo `10,94.2` è tagliato), e
`bulge` −0,5205670505 dopo ognuno; sono i valori di R2. Le domande non vedono un disegno
cambiato da uno script.

```text
# casi/revcloud/contorno-incrociato/script.tgs
PLINE
0,0
40,30
0,30
40,0
C
REVCLOUD
A
7
O
20,30
N
!report
```

Dal rapporto: la polilinea di partenza non c'è più; la nuvola ha `closed=yes`, 26 vertici
e `bulge` −0,5205670505 dopo ognuno (X1). Lo stesso caso al contrario dà il bulge positivo
(X2), e X4 prova l'area del contorno.

Domande `.tgq` sulle fonti, lette con `DXF source=` (`entity` e `bbox` di ogni
polilinea): N1–N6, C1–C6, R2–R4, P1 e X1–X4.

- **Strumenti:** righe normali su `main`.
- **Dipendenze:** le fonti `autocad-ciambelle-nuvole`, `autocad-revcloud-a-mano` e
  `autocad-086-integrazioni`, tutte pubblicate: RT12 non aspetta altre prove.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** la forma di `LWPOLYLINE` nel rapporto.
