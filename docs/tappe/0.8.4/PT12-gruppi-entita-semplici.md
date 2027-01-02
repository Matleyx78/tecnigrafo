# [0.8.4-PT12] `io`: dai gruppi al DWG, entità semplici e retini

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.4-RT8]` (#…), agente claude, fascia leggera: il blocco `RT8c`
- **Dipende da:** PT5, RT8
- **Modulo:** `io`
- **Da leggere:** [PT5](PT5-quarto-adattatore.md), punti 2–6 e l'esempio in fondo; [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 3, 8 e 9; [ADR 0064](../../adr/0064-punti-e-rette-illimitate.md); `io/src/dxf_hatch.cpp`

## File

- `io/src/dwg/dwg_entities_simple.hpp`, `io/src/dwg/dwg_hatches.hpp`, `io/src/dwg/dwg_hatches.cpp`
- `tests/io/dwg_rebuild_simple_test.cpp`

## Cosa fare

1. **`fromGroups`** per `POINT`, `XLINE`, `RAY`, `SOLID`, `3DFACE`, `ELLIPSE`, `LWPOLYLINE`, `HATCH`, `WIPEOUT` e `WIPEOUTVARIABLES`.
2. **I gruppi calcolati** (`dxfOnly`) hanno ciascuno la loro inversa, scritta accanto:
   - `POINT`: il 50 è in gradi, con lo stesso segno dell'angolo dei bit (ADR 0062, punto 2); lo spessore. Vale
     sia quando il documento lo tiene non gestito sia dopo 0.8.6-PT13 (#1387): i gruppi
     sono gli stessi, e questa scheda non dipende da quel pacchetto;
   - `XLINE` e `RAY`: punto e direzione;
   - `LWPOLYLINE`: i bit di 70 e i segnali di quali campi ci sono (larghezza costante,
     elevazione, spessore, normale, bulge, larghezze); una lista si scrive solo se serve;
   - `HATCH`: contorni a polilinea e a lati, il conteggio degli oggetti associati, le linee
     del motivo già ruotate e scalate, il gradiente, la dimensione del pixel (47);
   - `3DFACE`: i lati nascosti; `ELLIPSE`: i parametri; `WIPEOUT`: il contorno.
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
- Per `POINT`, il gruppo 50 riletto conserva 30°, 330°, −30° e 150° con normale −Z.
  Senza il 50 l'angolo nei bit è 0 e il gruppo resta assente.
- Le liste con un elemento in più, uno in meno e vuote.
- Un oggetto costruito dai soli gruppi, senza originale: i campi solo-DWG hanno
  valori validi, mai 0 dove AutoCAD lo rifiuta (ADR 0062, punto 9).

## Fatto quando

- `rebuild` risponde `same` per i suoi tipi in tutti i DWG di prova che li contengono, nelle tre versioni (blocco `RT8c`).
- `recode` e `twin` invariati; CI verde.

## Prova a secco dei riferimenti

```text
# domande.tgq
S = DWG source=dwg-entita-base-2018
E = DWG source=dwg-ellissi-2018
N = DWG source=dwg-non-gestiti-2018
H = DWG source=dwg-retini-2018
; cambia con #<PT12>
? rebuild S types=LWPOLYLINE -> …
? rebuild E types=ELLIPSE -> …
? rebuild N types=POINT,XLINE,RAY,3DFACE,WIPEOUT -> …
? rebuild H types=HATCH -> …
```

- **Strumenti:** `rebuild`, annunciata da PT2 e realizzata da PT5.
- **Confine:** il commento `; cambia con #<PT12>` (ADR 0037, punto 5) sta prima del primo `rebuild`: da PT5 in poi la
  risposta non è più «non ancora» ma `missing <TIPO> <n>`.
- **Copertura:** un caso scrive sempre `types=`, solo con tipi di questa famiglia. `same`
  vuol dire che ogni tipo chiesto ha almeno un oggetto (altrimenti è `none <TIPO>`), e chi
  scrive il caso lo controlla nel DXF gemello, contando i gruppi 0. Ogni tipo della
  famiglia sta in almeno un caso, nelle tre versioni se il file di prova c'è; un tipo che
  nessun file di prova contiene si elenca nella pull request.
- **Dipendenze:** nessun comando.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** la definizione di `rebuild` in `domande.md`.
