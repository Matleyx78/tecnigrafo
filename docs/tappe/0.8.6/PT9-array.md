# [0.8.6-PT9] `cmd`: `ARRAY` rettangolare e polare

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.6-RT9]` (#…), agente claude
- **Dipende da:** PT2, RT9
- **Modulo:** `cmd`
- **Da leggere:** `cmd/src/commands/move_copy_commands.cpp` (`CopyCommand`: `addCopy`, le
  istantanee, l'anteprima); `rotate_scale_commands.cpp`;
  `core/include/tg/core/math.hpp` (`cardinalSinCos`);
  [REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 2; la cronologia di
  `autocad-array`

## File

- `cmd/include/tg/cmd/commands/array_command.hpp`,
  `cmd/src/commands/array_command.cpp`
- `cmd/include/tg/cmd/command.hpp` (file comune: l'ultimo tipo di serie)
- `tests/cmd/array_command_test.cpp`

## Cosa fare

`ARRAY` (alias `AR`, anche `-ARRAY`), con le domande di `-ARRAY` (decisione D2).
Le copie sono entità indipendenti.

1. **Rettangolare:** righe, colonne, distanza fra le righe (o l'angolo opposto
   della cella) e fra le colonne. La copia in riga `r` e colonna `c` è spostata
   di `(c · dx, r · dy)`, calcolato ogni volta dall'originale, mai sommando.
   Distanze negative e una riga o una colonna sola sono permesse; una riga per
   una colonna scrive il messaggio della cronologia.
2. **Polare:** centro, numero di elementi, angolo da riempire (positivo
   antiorario), rotazione degli oggetti. Con 360° il passo è `360 / n`, altrimenti
   `angolo / (n − 1)`. Se il numero di elementi non è dato, la domanda chiede
   l'angolo fra gli elementi, come la cronologia. La copia `k` ruota di `k · passo`
   dall'originale, con `cardinalSinCos`: a 90° il risultato è esatto.
3. **Senza rotazione** le copie si spostano con un punto di riferimento, quello
   della cronologia per ogni tipo (centro, inserimento, primo estremo); l'opzione
   *Base point* lo cambia per tutti.
4. L'ordine delle copie nel disegno: rettangolare per righe, poi colonne; dentro
   una copia, l'ordine della selezione.
5. **Limite:** più di 100.000 oggetti creati si rifiuta prima di cominciare, con
   il messaggio della cronologia (`MAXARRAY`).
6. Un passo di annullamento `Array`; Esc prima della fine non lascia niente.
   Niente *Path* e niente finestra.

## Regole della tappa che valgono qui

- Richieste e messaggi in inglese, dalla cronologia di `autocad-array` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- Le copie tengono proprietà ed extra dell'originale (`addCopy`, ADR 0031, punto 6).
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- 3 × 4 con distanze negative; cella data con due punti; 1 × 1; polare 4 elementi
  su 360° con vertici esatti; polare su 90° con 3 elementi; angolo negativo; testi
  e inserimenti con e senza rotazione; il limite; quote e retini.

## Fatto quando

- I casi di RT9 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/array/polare/script.tgs
CIRCLE
50,0
5
ARRAY
50,5

P
0,0
4
360
Y
!report
```

Righe da controllare: i centri `0,50`, `-50,0`, `0,-50` esatti e l'ordine degli
identificativi.

- **Strumenti:** righe normali su `main`.
- **Dipendenze:** la fonte `autocad-array`.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** REGOLE-NUMERICHE.md, sezione 2, punto 1.
