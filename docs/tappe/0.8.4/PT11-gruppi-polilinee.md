# [0.8.4-PT11] `io`: dai gruppi al DWG, polilinee pesanti e reti

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.4-RT9]` (#…), agente codex, fascia leggera: il blocco `RT9b`
- **Dipende da:** PT5, RT9
- **Modulo:** `io`
- **Da leggere:** [PT5](PT5-quarto-adattatore.md), punti 2–6 e l'esempio in fondo; [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 3, 8 e 9; analisi della #1082, § 9.4, condizione 6 (le `PFACE`); `io/src/dxf_entities.cpp`

## File

- `io/src/dwg/dwg_polylines.hpp`
- `tests/io/dwg_rebuild_polylines_test.cpp`

## Cosa fare

1. **`fromGroups`** per `POLYLINE` 2D, 3D, rete e facce, e i loro `VERTEX`.
2. **I gruppi calcolati** (`dxfOnly`) hanno ciascuno la loro inversa, scritta accanto:
   - il 70 della `POLYLINE` sceglie il tipo del DWG, che è diverso per 2D, 3D, rete e
     `PFACE`; lo stesso per i `VERTEX`, con il tipo giusto per ogni faccia;
   - i segnali di chiusura, di curva adattata e di spline stanno in campi diversi secondo
     il tipo;
   - le larghezze dei vertici che ripetono quelle della polilinea non si scrivono nel DXF
     (40 e 41): si riprendono dal padre;
   - i colori delle facce e gli indici negativi dei lati nascosti;
   - gli elenchi dei vertici li dà il chiamante (PT21).
   - quale riga del registro è lo dice `isTypeOf` (PT5, punto 5), dal 70. Il padre di un
     `VERTEX` arriva da `groupsOf` con il 330.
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

- `rebuild` risponde `same` per i suoi tipi in tutti i DWG di prova che li contengono, nelle tre versioni (blocco `RT9b`).
- `recode` e `twin` invariati; CI verde.

## Prova a secco dei riferimenti

```text
# domande.tgq
P = DWG source=dwg-polilinee-2013
R = DWG source=dwg-polilinee-reti-2013
; cambia con #<PT11>
? rebuild P types=POLYLINE,VERTEX -> …
? rebuild R types=POLYLINE,VERTEX -> …
```

- **Strumenti:** `rebuild`, annunciata da PT2 e realizzata da PT5.
- **Confine:** il commento `; cambia con #<PT11>` (ADR 0037, punto 5) sta prima del primo `rebuild`: da PT5 in poi la
  risposta non è più «non ancora» ma `missing <TIPO> <n>`.
- **Copertura:** un caso scrive sempre `types=`, solo con tipi di questa famiglia. `same`
  vuol dire che ogni tipo chiesto ha almeno un oggetto (altrimenti è `none <TIPO>`), e chi
  scrive il caso lo controlla nel DXF gemello, contando i gruppi 0. Ogni tipo della
  famiglia sta in almeno un caso, nelle tre versioni se il file di prova c'è; un tipo che
  nessun file di prova contiene si elenca nella pull request.
- **Dipendenze:** nessun comando.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** la definizione di `rebuild` in `domande.md`.
