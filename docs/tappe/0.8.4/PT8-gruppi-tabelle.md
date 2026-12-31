# [0.8.4-PT8] `io`: dai gruppi al DWG, le tabelle

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.4-RT8]` (#…), agente claude, fascia leggera: il blocco `RT8a`
- **Dipende da:** PT5, RT8
- **Modulo:** `io`
- **Da leggere:** [PT5](PT5-quarto-adattatore.md), punti 2–6 e l'esempio in fondo; [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 3, 8 e 9; `io/src/dxf_tables.cpp` (che cosa scrive il documento); F14 (#1401) per il 390

## File

- `io/src/dwg/dwg_tables.hpp`, `io/src/dwg/dwg_tables.cpp`
- `tests/io/dwg_rebuild_tables_test.cpp`

## Cosa fare

1. **`fromGroups`** per `VPORT`, `LTYPE`, `LAYER`, `STYLE`, `UCS`, `APPID` e gli oggetti di controllo delle tabelle.
2. **I gruppi calcolati** (`dxfOnly`) hanno ciascuno la loro inversa, scritta accanto:
   - `LAYER`: spessore (370), stampa (290), congelato, bloccato e spento (70 e il segno
     del 62) stanno in un solo campo di bit; i bit senza gruppo restano;
   - `LTYPE`: numero e lunghezza degli elementi, gli elementi con forma o testo (74, 75,
     340, 46, 50, 44, 45, 9) con il loro blocco di stringhe;
   - `STYLE`: i bit di 70 e 71, l'altezza ultima usata, il font TrueType nei dati estesi;
   - `VPORT`: i bit di 65, 71, 75–78 e la griglia;
   - controlli delle tabelle: l'elenco dei record lo dà il chiamante (PT21).
   - quale tabella è un `TABLE` lo dice il suo 2: `isTypeOf` (PT5, punto 5).
3. **Senza originale** (oggetto nuovo o venuto da un DXF): ogni campo solo-DWG ha un
   valore predefinito che AutoCAD scrive in un oggetto uguale. Si prende dai DWG di
   prova, e il commento dice da quale.

## Regole della tappa che valgono qui

- Tocca solo l'intestazione della famiglia: non `dwg_types.cpp`, non `dwg_common.hpp`,
  non i `CMakeLists.txt`. Se serve un cambiamento in `GroupsIn`, dirlo prima nella
  issue, con il motivo: le altre famiglie lavorano in parallelo.
- `describe` non cambia: `recode` e `twin` dei casi uniti restano uguali.

## Test richiesti

- Per ogni tipo, nelle tre versioni: un valore cambiato per ogni gruppo calcolato, e
  i gruppi riletti dai bit scritti.
- Le liste con un elemento in più, uno in meno e vuote.
- Un oggetto costruito dai soli gruppi, senza originale: i campi solo-DWG hanno
  valori validi, mai 0 dove AutoCAD lo rifiuta (ADR 0062, punto 9).

## Fatto quando

- `rebuild` risponde `same` per i suoi tipi in tutti i DWG di prova che li contengono, nelle tre versioni (blocco `RT8a`).
- `recode` e `twin` invariati; CI verde.

## Prova a secco dei riferimenti

```text
# domande.tgq
T = DWG source=dwg-layout-2018
; cambia con #<PT8>
? rebuild T types=LAYER,LTYPE,STYLE,VPORT,TABLE -> …
```

- **Strumenti:** `rebuild`, annunciata da PT2 e realizzata da PT5.
- **Confine:** il commento `; cambia con #<PT8>` (ADR 0037, punto 5) sta prima del primo `rebuild`: da PT5 in poi la
  risposta non è più «non ancora» ma `missing <TIPO> <n>`.
- **Copertura:** un caso scrive sempre `types=`, solo con tipi di questa famiglia. `same`
  vuol dire che ogni tipo chiesto ha almeno un oggetto (altrimenti è `none <TIPO>`), e chi
  scrive il caso lo controlla nel DXF gemello, contando i gruppi 0. Ogni tipo della
  famiglia sta in almeno un caso, nelle tre versioni se il file di prova c'è; un tipo che
  nessun file di prova contiene si elenca nella pull request.
- **Dipendenze:** nessun comando.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** la definizione di `rebuild` in `domande.md`.
