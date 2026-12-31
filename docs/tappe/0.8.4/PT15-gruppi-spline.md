# [0.8.4-PT15] `io`: dai gruppi al DWG, `SPLINE`, e la spline chiusa modificata

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.4-RT9]` (#…), agente codex, fascia leggera: il blocco `RT9d`
- **Dipende da:** PT5, RT9
- **Modulo:** `io`
- **Da leggere:** [PT5](PT5-quarto-adattatore.md), punti 2–6 e l'esempio in fondo; [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 3, 8 e 9; [PT24 della 0.8.3](../0.8.3/PT24-spline.md); [DECISIONI.md](../../DECISIONI.md), 2026-12-14; dwg-analisi, `risultati/autocad-sonde-0.8.4/esiti.md` (3b) e `risultati/autocad-sonde-0.8.4-2/esiti.md` (parti B ed E); `core::fittedSpline`

## File

- `io/src/dwg/dwg_spline.hpp`, `io/src/dwg/dwg_spline.cpp`
- `tests/io/dwg_rebuild_spline_test.cpp`

## Cosa fare

1. **`fromGroups`** per `SPLINE`.
2. **I gruppi calcolati** (`dxfOnly`) hanno ciascuno la loro inversa, scritta accanto:
   - **un buco di lettura, prima di tutto.** Nel 2013 e nel 2018 una spline chiusa
     modificata in AutoCAD resta grezza, con l'avviso «SPLINE data that give no curve of
     the DXF»: `clamp()` accetta solo la forma compatta con i nodi 0, 1, 2, … Succede con la
     chiusa per punti di passaggio (`91` in `dwg-spline-modificate`) e con quella per
     vertici. Deve dare i gruppi del gemello, con il 70 che dice il DXF;
   - la forma che AutoCAD scrive dopo una modifica è quella **per vertici di controllo**
     (70: 1064, 1096 e 1160 → 8; 3115 → 2059): si usa per ogni spline modificata i cui
     punti di passaggio non tornano più con la curva;
   - una spline per punti di passaggio non modificata, o spostata, ruotata o scalata tutta
     insieme, tiene la forma per punti, con i punti del documento;
   - i punti di passaggio, le tangenti e il metodo dei nodi quando il documento li ha;
     altrimenti nodi, pesi e vertici;
   - il 70 nei campi del 2013 e nel `ACAD_SPLINE_DATA` del 2010; la chiusa compatta per
     vertici; la spline con tolleranza resta com'è (D3 della 0.8.2).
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
- La chiusa modificata, per punti e per vertici, nelle tre versioni: decodificata, con
  i gruppi del gemello.
- Una spline chiusa con un vertice spostato accanto alla chiusura: i vertici che si
  ripetono non sono più uguali, e il 70 diventa 9 come in AutoCAD.

## Fatto quando

- `rebuild` risponde `same` per i suoi tipi in tutti i DWG di prova che li contengono, nelle tre versioni (blocco `RT9d`).
- `recode` e `twin` invariati; CI verde.
- `raw` di `dwg-spline-modificate` risponde `none` nelle tre versioni.

## Prova a secco dei riferimenti

```text
# domande.tgq
M = DWG source=dwg-spline-modificate-2018
T = DXF source=dwg-spline-modificate-2018-dxf
; cambia con #<PT15>
? raw M types=SPLINE -> …
? twin M T types=SPLINE -> …
? rebuild M types=SPLINE -> …
```

- **Strumenti:** `rebuild`, annunciata da PT2 e realizzata da PT5.
- **Fonti:** RT9 registra nel suo manifest le sei di `dwg-spline-modificate` (tre DWG e
  tre gemelli), pubblicate in dxf-test-file con la pull request 55.
- **Confine:** il commento `; cambia con #<PT15>` (ADR 0037, punto 5) sta prima di `raw` e `twin`, che ci sono già e
  cambiano risposta con questo pacchetto.
- **Copertura:** un caso scrive sempre `types=`, solo con tipi di questa famiglia. `same`
  vuol dire che ogni tipo chiesto ha almeno un oggetto (altrimenti è `none <TIPO>`), e chi
  scrive il caso lo controlla nel DXF gemello, contando i gruppi 0. Ogni tipo della
  famiglia sta in almeno un caso, nelle tre versioni se il file di prova c'è; un tipo che
  nessun file di prova contiene si elenca nella pull request.
- **Dipendenze:** nessun comando.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** la definizione di `rebuild` in `domande.md`.
