# [0.8.4-PT13] `io`: dai gruppi al DWG, quote e direttrici

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.4-RT9]` (#…), agente codex, fascia leggera: il blocco `RT9c`
- **Dipende da:** PT5, RT9
- **Modulo:** `io`
- **Da leggere:** [PT5](PT5-quarto-adattatore.md), punti 2–6 e l'esempio in fondo; [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 3, 8 e 9; `io/src/dxf_dimension.cpp`; analisi della #1082, § 8.6, condizione 5 (il `LEADER`)

## File

- `io/src/dwg/dwg_dimensions.hpp`, `io/src/dwg/dwg_leaders.hpp`, `io/src/dwg/dwg_leaders.cpp`
- `tests/io/dwg_rebuild_dimensions_test.cpp`

## Cosa fare

1. **`fromGroups`** per le quote (`DIMENSION` in ogni tipo, `ARC_DIMENSION`, `LARGE_RADIAL_DIMENSION`), `LEADER`, `MULTILEADER` e `MLINE`.
2. **I gruppi calcolati** (`dxfOnly`) hanno ciascuno la loro inversa, scritta accanto:
   - il 70 della quota contiene il tipo e tre segnali che nei bit sono separati; il tipo del
     DWG cambia con lui;
   - il blocco della grafica (2), la misura (42), il testo sovrascritto (1), le modifiche di
     stile nei dati estesi `DSTYLE`;
   - `LEADER`: l'annotazione con il suo handle, la direzione, le misure del testo (40, 41)
     calcolate dall'`MTEXT` annotato;
   - `MULTILEADER`: i rami e i loro vertici, il contenuto, i campi che cambiano fra 2010 e
     2013;
   - `MLINE`: gli stili per nome e gli indici degli elementi.
   - quale riga del registro è lo dice `isTypeOf` (PT5, punto 5), dal 70 e dalle
     sottoclassi. L'`MTEXT` di un `LEADER` arriva da `groupsOf` con il 340.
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

- `rebuild` risponde `same` per i suoi tipi in tutti i DWG di prova che li contengono, nelle tre versioni (blocco `RT9c`).
- `recode` e `twin` invariati; CI verde.

## Prova a secco dei riferimenti

```text
# domande.tgq
Q = DWG source=dwg-quote-2018
N = DWG source=dwg-non-gestiti-2018
; cambia con #<PT13>
? rebuild Q types=DIMENSION,ARC_DIMENSION,LARGE_RADIAL_DIMENSION -> …
? rebuild N types=LEADER,MULTILEADER,MLINE -> …
```

- **Strumenti:** `rebuild`, annunciata da PT2 e realizzata da PT5.
- **Confine:** il commento `; cambia con #<PT13>` (ADR 0037, punto 5) sta prima del primo `rebuild`: da PT5 in poi la
  risposta non è più «non ancora» ma `missing <TIPO> <n>`.
- **Copertura:** un caso scrive sempre `types=`, solo con tipi di questa famiglia. `same`
  vuol dire che ogni tipo chiesto ha almeno un oggetto (altrimenti è `none <TIPO>`), e chi
  scrive il caso lo controlla nel DXF gemello, contando i gruppi 0. Ogni tipo della
  famiglia sta in almeno un caso, nelle tre versioni se il file di prova c'è; un tipo che
  nessun file di prova contiene si elenca nella pull request.
- **Dipendenze:** nessun comando.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** la definizione di `rebuild` in `domande.md`.
