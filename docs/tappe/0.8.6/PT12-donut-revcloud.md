# [0.8.6-PT12] `cmd`: `DONUT` e `REVCLOUD`

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.6-RT12]` (#…), agente claude
- **Dipende da:** PT2, RT12
- **Modulo:** `cmd`
- **Da leggere:** `cmd/src/commands/rectang_command.cpp` e `polygon_command.cpp` (polilinee
  chiuse); `core/include/tg/core/polyline.hpp`; le cronologie e i disegni di
  `autocad-ciambelle-nuvole` e di `autocad-revcloud-a-mano`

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
2. **`REVCLOUD`** (decisioni D3 e D12): opzioni *Arc length*, *Object*,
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
     gobba verso l'esterno: il verso si legge dall'area con segno. In un contorno
     aperto la gobba sta a destra di chi lo percorre;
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

   **Aperta — [decisione] del responsabile: un contorno che si incrocia.** *Object*
   accetta polilinee chiuse qualunque e *Polygonal* non esclude gli incroci. Per
   `(0,0) → (40,30) → (0,30) → (40,0) → chiudi` i due lobi hanno aree uguali e opposte:
   l'area con segno è 0 e non dice da che parte sta la gobba. Si può rifiutare il
   contorno, usare un verso dichiarato per tutto il giro, o distinguere gli anelli. La
   decide una prova in AutoCAD, `autocad-086-integrazioni`
   ([dxf-di-prova.md](dxf-di-prova.md), «Prove a mano»). Fino ad allora nessun
   riferimento e nessun test la usano, e la tappa non si apre: RT12 è nell'onda 0.

   | | `L / a` | Archi | Ultimo tratto |
   |---|---|---|---|
   | C1, cerchio di raggio 12,3, arco 7 | 11,04 | 11 | 7,28 |
   | C3, rettangolo 32,6 × 24,2, arco 7 | 16,23 | 16 | 8,6 |
   | C4, polilinea aperta, arco 7 | 7,79 | 8 | 5,5 |
   | C6, rettangolo 56,8 × 39,6, arco 20 | 9,64 | 10 | 12,8 |
   | R2–R4, *Rectangular* 32,6 × 24,2, arco 7 | 16,23 | 16 | 8,6 |
   | P1, *Polygonal* di cinque punti, arco 7 | 21,97 | 22 | 6,81 |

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

- Richieste e messaggi in inglese, dalle cronologie di `autocad-ciambelle-nuvole` e `autocad-revcloud-a-mano` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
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

Domande `.tgq` sulle fonti, lette con `DXF source=` (`entity` e `bbox` di ogni polilinea): N1–N6, C1–C6, R2–R4 e P1.

- **Strumenti:** righe normali su `main`.
- **Dipendenze:** le fonti `autocad-ciambelle-nuvole` e `autocad-revcloud-a-mano`,
  tutte e due pubblicate: RT12 non aspetta altre prove.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** la forma di `LWPOLYLINE` nel rapporto.
