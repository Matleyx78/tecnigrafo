# [0.8.4-PT14] `io`: dai gruppi al DWG, oggetti e stili

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.4-RT8]` (#…), agente claude, fascia leggera: il blocco `RT8d`
- **Dipende da:** PT5, RT8
- **Modulo:** `io`
- **Da leggere:** [PT5](PT5-quarto-adattatore.md), punti 2–6 e l'esempio in fondo; [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 3, 8 e 9; `docs/tappe/0.8.3/` (PT20–PT23 e PT26, i tipi in lettura); analisi della #1082, § 8.4 (i `VISUALSTYLE` del 2010)

## File

- `io/src/dwg/dwg_objects.hpp`, `dwg_objects.cpp`, `dwg_styles.hpp`, `dwg_styles.cpp`, `dwg_visual_styles.hpp`, `dwg_visual_styles.cpp`, `dwg_annotations.hpp`
- `tests/io/dwg_rebuild_objects_test.cpp`

## Cosa fare

1. **`fromGroups`** per `DICTIONARY`, `ACDBDICTIONARYWDFLT`, `DICTIONARYVAR`, `ACDBPLACEHOLDER`, `XRECORD`, `LAYOUT`, `SCALE`, `GROUP`, `SORTENTSTABLE`, `MLINESTYLE`, `MLEADERSTYLE`, `ACDBDETAILVIEWSTYLE`, `ACDBSECTIONVIEWSTYLE`, `VISUALSTYLE`, `MATERIAL`, `VIEWPORT`, `FIELD`, `FIELDLIST`, `DIMASSOC` e il contesto dei testi annotativi.
2. **I gruppi calcolati** (`dxfOnly`) hanno ciascuno la loro inversa, scritta accanto:
   - `XRECORD`: ogni gruppo ha la sua codifica secondo il codice; il 280 e il 281;
   - `DICTIONARY`: le voci in ordine, con proprietà forte o debole (350, 360);
   - `LAYOUT`: le impostazioni di stampa e i loro bit, la finestra attiva, gli elenchi;
   - `VISUALSTYLE`: la forma del 2010 e quella dal 2013, con le proprietà e i loro segnali;
   - `VIEWPORT`: 68 e 69 si calcolano dal `LAYOUT` e non si scrivono nei bit;
   - per gli altri tipi le differenze sono poche: la scheda non le elenca, `rebuild` le
     mostra.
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

- `rebuild` risponde `same` per i suoi tipi in tutti i DWG di prova che li contengono, nelle tre versioni (blocco `RT8d`).
- `recode` e `twin` invariati; CI verde.

## Prova a secco dei riferimenti

```text
# domande.tgq
V = DWG source=dwg-vuoto-2018
L = DWG source=dwg-layout-2010
; cambia con #<PT14>
? rebuild V types=DICTIONARY,VISUALSTYLE,MATERIAL,SCALE,MLINESTYLE,MLEADERSTYLE -> …
? rebuild L types=LAYOUT,VIEWPORT,DICTIONARY,XRECORD -> …
```

- **Strumenti:** `rebuild`, annunciata da PT2 e realizzata da PT5.
- **Confine:** il commento `; cambia con #<PT14>` (ADR 0037, punto 5) sta prima del primo `rebuild`: da PT5 in poi la
  risposta non è più «non ancora» ma `missing <TIPO> <n>`.
- **Copertura:** un caso scrive sempre `types=`, solo con tipi di questa famiglia. `same`
  vuol dire che ogni tipo chiesto ha almeno un oggetto (altrimenti è `none <TIPO>`), e chi
  scrive il caso lo controlla nel DXF gemello, contando i gruppi 0. Ogni tipo della
  famiglia sta in almeno un caso, nelle tre versioni se il file di prova c'è; un tipo che
  nessun file di prova contiene si elenca nella pull request.
- **Dipendenze:** nessun comando.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** la definizione di `rebuild` in `domande.md`.
