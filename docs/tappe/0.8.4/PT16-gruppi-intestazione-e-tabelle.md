# [0.8.4-PT16] `io`: dai gruppi al DWG, intestazione e `TABLESTYLE`

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.4-RT8]` (#…), agente claude, fascia leggera: il blocco `RT8e`
- **Dipende da:** PT5, RT8
- **Modulo:** `io`
- **Da leggere:** [PT5](PT5-quarto-adattatore.md), punti 2–4 e l'esempio in fondo; [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 3, 8 e 9; analisi della #1082, §§ 8.4 e 9.3; `bench/holes/tablestyle.py` di dwg-analisi; [PT11](../0.8.3/PT11-intestazione-1.md) e [PT12](../0.8.3/PT12-intestazione-2.md) della 0.8.3

## File

- `io/src/dwg/dwg_table_style.hpp`, `dwg_table_style.cpp`, `dwg_header_vars.hpp`, `dwg_header_vars_a.cpp`, `dwg_header_vars_b.cpp`, `dwg_header.hpp`, `dwg_header.cpp`
- `tests/io/dwg_rebuild_header_test.cpp`

## Cosa fare

1. **`fromGroups`** per `TABLESTYLE` (con il suo `CELLSTYLEMAP`) e le variabili della sezione `HEADER`.
2. **I gruppi calcolati** (`dxfOnly`) hanno ciascuno la loro inversa, scritta accanto:
   - `TABLESTYLE`: gli stili di cella vengono dal `CELLSTYLEMAP` del DXF; lo stile `Table`
     dai codici 40, 41 e 70; i vecchi codici per riga non si usano se il `CELLSTYLEMAP`
     c'è. Il 280 e il 281 nel DWG non esistono;
   - senza `CELLSTYLEMAP` (un DXF di altri programmi) gli stili di cella si ricavano dai
     codici vecchi, che ne sono la forma ridotta;
   - intestazione: le variabili del DXF vanno nei campi, i nomi diventano handle, gli
     handle dei controlli e dei dizionari li dà il chiamante;
   - una variabile solo-DWG senza originale prende il valore di `dwg-vuoto` nella stessa
     versione, mai 0 dove AutoCAD lo segnala (`UXAREA` e simili, ADR 0062, punto 9). La
     funzione è `headerFromGroups(const core::RawGroups&, Version, names)`.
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
- `headerFromGroups` dell'intestazione di ogni DWG di prova ridà le variabili lette, tranne
  quelle solo-DWG; di un DXF senza variabili dà un'intestazione valida.

## Fatto quando

- `rebuild` risponde `same` per i suoi tipi in tutti i DWG di prova che li contengono, nelle tre versioni (blocco `RT8e`).
- `recode` e `twin` invariati; CI verde.

## Prova a secco dei riferimenti

```text
# domande.tgq
S = DWG source=dwg-stile-tabella-base-2018
B = DWG source=dwg-stile-tabella-bordi-esterni-2018
? rebuild S types=TABLESTYLE -> …
? rebuild B types=TABLESTYLE -> …
```

- **Strumenti:** `rebuild`, annunciata da PT2 e realizzata da PT5.
- **Dipendenze:** nessun comando.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** la risposta giusta è `same`, per la definizione di `rebuild`
  in `domande.md`; un tipo che il file non ha si controlla con `count`.
