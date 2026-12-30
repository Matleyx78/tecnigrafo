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
  chiuse); `core/include/tg/core/polyline.hpp`; la cronologia e i disegni di
  `autocad-ciambelle-nuvole`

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
   regola è quella letta in `autocad-ciambelle-nuvole` (C1–C6), uguale per le tre
   strade:
   - il contorno, lungo `L`, si percorre dal suo inizio, e i vertici stanno a
     distanza `a`, `2a`, `3a`… **misurata lungo il contorno**, con `a` la lunghezza
     d'arco data. Gli archi sono `n = round(L / a)` (a metà, per eccesso), almeno 1,
     e almeno 2 in un contorno chiuso, dove se `L ≤ a` sono due metà uguali: i primi
     `n − 1` sono lunghi `a`, l'ultimo prende il resto. Gli spigoli non sono vertici: si tagliano;
   - il bulge è `tan(27,5°)` = `0,5205670505`, uguale per tutti gli archi, con la
     gobba verso l'esterno: il verso si legge dall'area con segno. In un contorno
     aperto la gobba sta a destra di chi lo percorre;
   - *Object* accetta cerchi (dall'angolo 0, antiorario), ellissi e polilinee chiuse
     **e aperte**; l'originale si cancella; poi `Reverse direction [Yes/No] <No>:`,
     e con *Yes* il bulge cambia segno. Alla fine `Revision cloud finished.`;
   - *Rectangular* percorre il rettangolo come `RECTANG`, *Polygonal* i punti
     nell'ordine dato, chiusi: la gobba verso l'esterno, senza la domanda del verso.

   | | `L / a` | Archi | Ultimo tratto |
   |---|---|---|---|
   | C1, cerchio di raggio 12,3, arco 7 | 11,04 | 11 | 7,28 |
   | C3, rettangolo 32,6 × 24,2, arco 7 | 16,23 | 16 | 8,6 |
   | C4, polilinea aperta, arco 7 | 7,79 | 8 | 5,5 |
   | C6, rettangolo 56,8 × 39,6, arco 20 | 9,64 | 10 | 12,8 |

   **Domande.** Quelle di *Object* sono nella cronologia. *Rectangular* e
   *Polygonal* nella console non ci sono, e queste le fissa la scheda, sul modello
   di `RECTANG` e `PLINE`:

   ```text
   Specify first corner point or [Arc length/Object/Rectangular/Polygonal] <Object>:
   Specify opposite corner:
   Specify start point or [Arc length/Object/Rectangular/Polygonal] <Object>:
   Specify next point:
   Specify next point or [Undo]:
   ```

   La prima e la terza seguono l'ultimo modo usato, che all'inizio è *Rectangular*;
   Invio passa a *Object*. Invio a `Specify next point` chiude il poligono dal terzo
   punto in poi.

   **Differenza dichiarata da AutoCAD:** una lunghezza d'arco sola, `Specify length
   of arc <15.0000>:`, al posto della minima e della massima. La regola è registrata
   con le due uguali; con due diverse AutoCAD varia gli archi, e noi non lo facciamo.
3. La lunghezza d'arco predefinita dipende in AutoCAD dallo schermo: qui è **15
   unità** del disegno alla prima volta, poi l'ultima data.

## Regole della tappa che valgono qui

- Richieste e messaggi in inglese, dalla cronologia di `autocad-ciambelle-nuvole` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- Le larghezze si disegnano con PT21: fino ad allora una ciambella si vede come
  un cerchio.
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- `DONUT` 0/1, 5/10, 10/5, diametri uguali (larghezza 0), diametro negativo
  rifiutato, tre centri di fila.
- `REVCLOUD` su un rettangolo dato nei due versi, un poligono concavo, un cerchio,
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

Domande: `entity` e `bbox` di ogni polilinea.

- **Strumenti:** righe normali su `main`.
- **Dipendenze:** la fonte `autocad-ciambelle-nuvole`.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** la forma di `LWPOLYLINE` nel rapporto.
