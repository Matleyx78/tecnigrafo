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
   Distanze negative e una riga o una colonna sola sono permesse: con una riga
   sola si chiede solo la distanza fra le colonne, e con una colonna sola solo
   quella fra le righe (questo non è registrato). Una riga per una colonna: `One-element
   array, nothing to do.`, e il comando finisce.
2. **Polare:** centro, numero di elementi, angolo da riempire (positivo
   antiorario), rotazione degli oggetti. Con 360° il passo è `360 / n`, altrimenti
   `angolo / (n − 1)`. Con Invio al numero di elementi si chiedono l'angolo da
   riempire e poi `Angle between items:`: gli elementi sono quelli che ci stanno,
   il primo compreso (150° ogni 37,5° ne danno 5); su 360° l'ultimo non si
   sovrappone al primo. La copia `k` ruota di `k · passo`
   dall'originale, con `cardinalSinCos`: a 90° il risultato è esatto.

   **L'angolo da riempire arriva con il suo segno e con il giro intero.** Le due domande
   (`Specify the angle to fill` e `Angle between items`) sono `PromptKind::Number`, in
   gradi, e non `PromptKind::Angle`, che ridurrebbe a [0°, 360°) prima del comando: −90
   diventerebbe 270, e 360 diventerebbe 0. Il giro intero è 360 o −360. La rotazione
   della copia `k` si calcola in gradi, `k · angolo / n` su un giro intero e
   `k · angolo / (n − 1)` altrimenti, e **solo quel risultato** passa da
   `reducedDegreesToRadians` ([REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 2,
   punto 2). Un clic dà l'angolo dal centro al punto, in gradi. Non registrati: 0 (le
   copie restano sull'originale) e più di un giro (vale il numero scritto); RT9 non li usa.
3. **Senza rotazione** le copie si spostano con un punto di riferimento, che gira
   intorno al centro; l'opzione *Base* lo cambia per tutti. Registrati: l'inizio di
   una linea, l'inserimento di testi e blocchi, l'origine della **prima linea
   d'estensione** (gruppo 13) di una quota lineare. Per gli altri tipi la regola è
   nostra: il centro di cerchi, archi, ellissi e quote radiali; il primo punto di
   definizione di tutto il resto (primo vertice, primo punto di una spline, primo
   punto del contorno di un retino).
4. L'ordine delle copie nel disegno: **una colonna dopo l'altra**, e in ogni
   colonna le righe, a partire dall'originale (`autocad-array`, R1); dentro una copia, l'ordine
   della selezione.
5. **Limite:** al massimo 100.000 copie, **contate senza l'originale**: righe per colonne
   meno 1, o elementi della serie polare meno 1. Oltre, il messaggio è quello di AutoCAD
   con l'interfaccia, in due righe, e il comando finisce senza creare niente:

   ```text
   Request rejected.
   This would create approximately 100488 objects, exceeding the limit of 100000 objects imposed by the MaxArray setting.
   ```

   È il caso di 317 righe per 317 colonne: 317 × 317 − 1 = 100488. Si scrive **appena il
   numero si conosce**: nella serie rettangolare dopo il numero delle colonne, prima delle
   distanze. `MaxArray` da noi non si può cambiare. Non registrati, e la regola è nostra:
   la serie polare (dopo il numero di elementi, o dopo `Angle between items` se si ricava
   da lì), che usa lo stesso messaggio; più oggetti scelti insieme, dove il numero resta
   quello delle copie. RT9 non li usa.
6. Un passo di annullamento `Array`; Esc prima della fine non lascia niente.
   Niente *Path* e niente finestra.

## Regole della tappa che valgono qui

- Richieste e messaggi in inglese, dalla cronologia di `autocad-array` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- Le copie tengono proprietà ed extra dell'originale (`addCopy`, ADR 0031, punto 6).
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- 3 × 4 con distanze negative; cella data con due punti; 1 × 1; polare 4 elementi
  su 360° con vertici esatti; polare su 90° con 3 elementi; −90 e 270, che danno due serie
  diverse; 360 e −360; testi
  e inserimenti con e senza rotazione; una quota senza rotazione; l'ordine di due
  oggetti in 2 × 3; il numero ricavato dall'angolo fra gli elementi, anche su 360°;
  retini.
- Il limite: 317 × 317 rifiutato con 100488, prima delle distanze e senza passi di
  annullamento; 1 × 100001 accettato (100.000 copie: basta che chieda la distanza) e
  1 × 100002 no; la serie polare con gli stessi numeri.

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

```text
# casi/array/oltre-il-limite/script.tgs
CIRCLE
50,0
5
ARRAY
50,5

R
317
317
!report
```

Righe da controllare: le due righe del rifiuto in `messages:`, con 100488;
`prompt: Command:`; un solo cerchio in `entities:`; in `undo:` niente `Array`.

- **Strumenti:** righe normali su `main`.
- **Dipendenze:** la fonte `autocad-array`; per il messaggio del limite la prova a mano
  ([dxf-di-prova.md](dxf-di-prova.md), «Prove a mano»), perché la console non lo scrive.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** REGOLE-NUMERICHE.md, sezione 2, punti 1 e 2.
