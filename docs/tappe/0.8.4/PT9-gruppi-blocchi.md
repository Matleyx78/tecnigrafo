# [0.8.4-PT9] `io`: dai gruppi al DWG, blocchi, inserimenti e stili di quota

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.4-RT9]` (#…), agente codex, fascia leggera: il blocco `RT9a`
- **Dipende da:** PT5, RT9
- **Modulo:** `io`
- **Da leggere:** [PT5](PT5-quarto-adattatore.md), punti 2–6 e l'esempio in fondo; [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 3, 8 e 9; `io/src/dxf_blocks.cpp`, `io/src/dxf_dimstyle.cpp`; [ADR 0045](../../adr/0045-blocchi-e-attributi.md)

## File

- `io/src/dwg/dwg_blocks.hpp`, `io/src/dwg/dwg_blocks.cpp`, `io/src/dwg/dwg_inserts.hpp`
- `tests/io/dwg_rebuild_blocks_test.cpp`

## Cosa fare

1. **`fromGroups`** per `BLOCK_RECORD`, `BLOCK`, `ENDBLK`, `DIMSTYLE`, `INSERT`, `MINSERT` e `SEQEND`.
2. **I gruppi calcolati** (`dxfOnly`) hanno ciascuno la loro inversa, scritta accanto:
   - `BLOCK` prende nome, punto base, descrizione e percorso dal suo `BLOCK_RECORD`: nel
     DXF sono in `BLOCK`, nei bit nel record;
   - i bit di 70 del blocco (anonimo, con attributi, riferimento esterno, sovrapposto);
   - `INSERT`: la scala ha quattro codifiche (1, uguali, diverse da 1): si sceglie quella
     di AutoCAD; il segnale «ha attributi» e il loro elenco;
   - `DIMSTYLE`: i gruppi che il DXF omette al valore predefinito, le frecce e i tipi di
     linea per nome, i bit di `DIMZIN`, `DIMTIH`, `DIMTOH` e simili;
   - gli elenchi di entità di un `BLOCK_RECORD` li dà il chiamante (PT21).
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

- `rebuild` risponde `same` per i suoi tipi in tutti i DWG di prova che li contengono, nelle tre versioni (blocco `RT9a`).
- `recode` e `twin` invariati; CI verde.

## Prova a secco dei riferimenti

```text
# domande.tgq
B = DWG source=dwg-blocchi-2018
; cambia con #<PT9>
? rebuild B types=BLOCK_RECORD,BLOCK,ENDBLK,INSERT,DIMSTYLE -> …
```

- **Strumenti:** `rebuild`, annunciata da PT2 e realizzata da PT5.
- **Confine:** il commento `; cambia con #<PT9>` (ADR 0037, punto 5) sta prima del primo `rebuild`: da PT5 in poi la
  risposta non è più «non ancora» ma `missing <TIPO> <n>`.
- **Copertura:** un caso scrive sempre `types=`, solo con tipi di questa famiglia. `same`
  vuol dire che ogni tipo chiesto ha almeno un oggetto (altrimenti è `none <TIPO>`), e chi
  scrive il caso lo controlla nel DXF gemello, contando i gruppi 0. Ogni tipo della
  famiglia sta in almeno un caso, nelle tre versioni se il file di prova c'è; un tipo che
  nessun file di prova contiene si elenca nella pull request.
- **Dipendenze:** nessun comando.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** la definizione di `rebuild` in `domande.md`.
