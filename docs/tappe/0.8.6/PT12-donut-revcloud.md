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
   l'ordine e la posizione dei vertici come nel disegno di prova. Diametro interno
   0: un disco pieno. Interno più grande dell'esterno: si scambiano. I due valori
   restano per la sessione. Un passo di annullamento `Donut`.
2. **`REVCLOUD`** (decisione D3): la domanda della cronologia senza *Freehand*,
   *Style* e *Modify*. Opzioni *Arc length*, *Object*, *Rectangular*,
   *Polygonal*. Il risultato è una `LWPOLYLINE` chiusa di soli archi:
   - ogni lato si divide in `max(1, round(lato / lunghezza))` corde uguali;
   - il bulge è quello del disegno di prova, uguale per tutti gli archi, con la
     gobba verso l'esterno: il verso si legge dall'area con segno;
   - *Object* accetta cerchi, ellissi e polilinee chiuse; la curva si divide per
     lunghezza d'arco; l'originale si cancella; *Reverse direction* gira le gobbe.

   **Differenza dichiarata da AutoCAD:** AutoCAD varia le corde con una regola che
   non pubblica. Le nostre sono uguali: i riferimenti controllano i vertici del
   contorno, il numero e il bulge degli archi secondo la regola qui sopra, non i
   punti intermedi di AutoCAD.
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
  una polilinea con archi; lato più corto della lunghezza; gobbe girate.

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
