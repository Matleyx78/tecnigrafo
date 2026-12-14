# [0.8.3-PT21] `io`: `VISUALSTYLE` e `MATERIAL`

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT21]` (#…), agente claude, fascia leggera
- **Dipende da:** PT20 (l'ordine di `OBJECTS`: in `dwg-vuoto-2018` i
  `MATERIAL` sono `19`, `11`, `21`, non nell'ordine degli handle), RT21
- **Modulo:** `io` (`io/src/dwg/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 2–4, 11 e 17; le schede [PT9](PT9-descrizione-unica.md) (la descrizione e i dati comuni) e [PT10](PT10-read-dwg.md) (il registro, gli ordini, i grezzi); in ACadSharp `DwgObjectReader.cs` (`readVisualStyle`, `readMaterial`); in LibreDWG `dwg.spec` e `dwg2.spec`; l'analisi, §§ 2.3, 4.2 e 8.2 (il 177 che LibreDWG legge 2 invece di 3; lo `VISUALSTYLE` `Dim` del 2010 scritto male da ACadSharp dal DXF); i gemelli `dwg-vuoto`

## File

- `io/src/dwg/dwg_visual_styles.hpp`, `io/src/dwg/dwg_visual_styles.cpp` (nuovi)
- `tests/io/dwg_visual_styles_test.cpp` (nuovo)
- `io/src/dwg/dwg_types.cpp` e `io/src/dwg/dwg_types.hpp` (file comuni: le righe dei tipi, in ordine alfabetico)
- `io/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)

## Cosa fare

1. Le descrizioni di `VISUALSTYLE` (24 per disegno, con i campi che cambiano
   fra il 2010 e il 2013) e `MATERIAL` (3 per disegno, con le mappe).
2. Da guardare: il 177 di ogni `VISUALSTYLE`; lo stile `Dim` del 2010; le
   differenze di versione.

## Regole della tappa che valgono qui

- Una descrizione per tipo, che legge, scrive ed elenca i gruppi (ADR 0062, punto 3); i campi dal lettore di ACadSharp e da LibreDWG, incrociati e controllati sui gemelli; le letture sbagliate delle due librerie (analisi, §§ 2.2, 2.3, 7, 9.2) non si copiano.
- Il riferimento è il gemello di AutoCAD: dove le due fonti e il gemello non tornano, fa testo il gemello (DECISIONI.md, 2026-12-02).
- Provenienza e avvisi nei file (ADR 0062, punto 17).
- File comuni: `dwg_types.cpp` e `.hpp`, `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- Tre `VISUALSTYLE` (uno del 2010) e un `MATERIAL` dei gemelli: andata e
  ritorno e gruppi uguali al gemello.

## Fatto quando

- I casi di RT21 passano (`twin` e `recode` con `types=` sui tipi del pacchetto, nelle tre versioni); la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/dwg/stili-di-visualizzazione/domande.tgq
D = DWG source=dwg-vuoto-2018
T = DXF source=dwg-vuoto-2018-dxf
; cambia con #<issue di PT21>
? twin D T types=VISUALSTYLE,MATERIAL
? recode D types=VISUALSTYLE,MATERIAL
D10 = DWG source=dwg-vuoto-2010
T10 = DXF source=dwg-vuoto-2010-dxf
? twin D10 T10 types=VISUALSTYLE,MATERIAL
? recode D10 types=VISUALSTYLE,MATERIAL
D13 = DWG source=dwg-vuoto-2013
T13 = DXF source=dwg-vuoto-2013-dxf
? twin D13 T13 types=VISUALSTYLE,MATERIAL
```

Righe da controllare: `twin` e `recode` `same` nelle tre versioni. Niente
oracolo.

- **Strumenti:** `twin`, `recode` e le definizioni `DWG` annunciate da PT33 (vere con PT4); le domande dell'oracolo su un disegno `DWG` dal gemello (PT5, strada **A**); le fonti da RT10. Tutto in «Dipende da» del RT.
- **Dipendenze:** PT21; l'ordine di `OBJECTS`, che `twin` controlla anche con `types=` (PT20), in «Dipende da» di PT21.
- **Fonte:** i gemelli di AutoCAD di [dxf-di-prova.md](dxf-di-prova.md); i conteggi `not-in-dwg` e `dwg-only`, dove servono, dai risultati di dwg-analisi a `e8a419e` (oggetti `missing` ed `extra` di LibreDWG, che decodifica tutto).
- **Risposte condivise:** nessuna: le domande hanno `types=` sui tipi del pacchetto, e le domande dell'oracolo su un disegno `DWG` le risponde il gemello.
- **Regole già scritte:** ADR 0062, punti 9 e 11; ADR 0018, punto 6.
