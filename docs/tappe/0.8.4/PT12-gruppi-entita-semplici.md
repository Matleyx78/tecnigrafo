# [0.8.4-PT12] `io`: dai gruppi al DWG, entità semplici e retini

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.4-RT8]` (#…), agente claude, fascia leggera: il blocco `RT8c`
- **Dipende da:** PT5, RT8
- **Modulo:** `io`
- **Da leggere:** [PT5](PT5-quarto-adattatore.md), punti 2–4 e l'esempio in fondo; [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 3, 8 e 9; [ADR 0064](../../adr/0064-punti-e-rette-illimitate.md); `io/src/dxf_hatch.cpp`

## File

- `io/src/dwg/dwg_entities_simple.hpp`, `io/src/dwg/dwg_hatches.hpp`, `io/src/dwg/dwg_hatches.cpp`
- `tests/io/dwg_rebuild_simple_test.cpp`

## Cosa fare

1. **`fromGroups`** per `POINT`, `XLINE`, `RAY`, `SOLID`, `3DFACE`, `ELLIPSE`, `LWPOLYLINE`, `HATCH`, `WIPEOUT` e `WIPEOUTVARIABLES`.
2. **I gruppi calcolati** (`dxfOnly`) hanno ciascuno la loro inversa, scritta accanto:
   - `POINT`: il 50 è in gradi e con segno opposto all'angolo dei bit; lo spessore. Vale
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
N = DWG source=dwg-non-gestiti-2018
H = DWG source=dwg-retini-2018
? rebuild S types=POINT,XLINE,RAY,LWPOLYLINE,ELLIPSE -> …
? rebuild N -> …
? rebuild H types=HATCH -> …
```

- **Strumenti:** `rebuild`, annunciata da PT2 e realizzata da PT5.
- **Dipendenze:** nessun comando.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** la risposta giusta è `same`, per la definizione di `rebuild`
  in `domande.md`; un tipo che il file non ha si controlla con `count`.
