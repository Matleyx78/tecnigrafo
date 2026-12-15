# [0.8.3-PT22] `io`: `MLEADERSTYLE`, `MLINESTYLE`, `ACDBDETAILVIEWSTYLE`, `ACDBSECTIONVIEWSTYLE`

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT22]` (#…), agente claude, fascia leggera
- **Dipende da:** PT20 (l'ordine di `OBJECTS`), RT22
- **Modulo:** `io` (`io/src/dwg/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 2–4, 11 e 17; le schede [PT9](PT9-descrizione-unica.md) (la descrizione e i dati comuni) e [PT10](PT10-read-dwg.md) (il registro, gli ordini, i grezzi); in ACadSharp `DwgObjectReader.cs` (`readMLeaderStyle`, `readMLineStyle`; ACadSharp non conosce i due stili di vista); in LibreDWG `dwg.spec` e `dwg2.spec` (`MLEADERSTYLE`, `MLINESTYLE`, `DETAILVIEWSTYLE`, `SECTIONVIEWSTYLE`: la sola fonte libera dei due stili di vista, D5); l'analisi, §§ 2.4 e 6.3 (gli stili di vista nel 2010 e 2013; 91, 93 e 94 di `MLEADERSTYLE` riscritti diversi); i gemelli `dwg-vuoto`, `dwg-non-gestiti`

## File

- `io/src/dwg/dwg_styles.hpp`, `io/src/dwg/dwg_styles.cpp` (nuovi)
- `tests/io/dwg_styles_test.cpp` (nuovo)
- `io/src/dwg/dwg_types.cpp` e `io/src/dwg/dwg_types.hpp` (file comuni: le righe dei tipi, in ordine alfabetico)
- `io/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)

## Cosa fare

1. Le descrizioni di `MLEADERSTYLE`, `MLINESTYLE` (con gli elementi),
   `ACDBDETAILVIEWSTYLE` e `ACDBSECTIONVIEWSTYLE`, i due stili che stanno in
   ogni disegno fatto dal modello e che ACadSharp perde.
2. Da guardare: `MLEADERSTYLE` 67 del 2010 (analisi, § 9.2); i 91, 93 e 94.

## Regole della tappa che valgono qui

- Una descrizione per tipo, che legge, scrive ed elenca i gruppi (ADR 0062, punto 3); i campi dal lettore di ACadSharp e da LibreDWG, incrociati e controllati sui gemelli; le letture sbagliate delle due librerie (analisi, §§ 2.2, 2.3, 7, 9.2) non si copiano.
- Il riferimento è il gemello di AutoCAD: dove le due fonti e il gemello non tornano, fa testo il gemello (DECISIONI.md, 2026-12-02).
- Provenienza e avvisi nei file (ADR 0062, punto 17).
- File comuni: `dwg_types.cpp` e `.hpp`, `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- Uno per tipo dai gemelli: andata e ritorno nelle tre versioni e gruppi
  uguali al gemello.

## Fatto quando

- I casi di RT22 passano (`twin` e `recode` con `types=` sui tipi del pacchetto, nelle tre versioni); la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/dwg/stili/domande.tgq
D = DWG source=dwg-vuoto-2018
T = DXF source=dwg-vuoto-2018-dxf
; cambia con #<issue di PT22>
? twin D T types=MLEADERSTYLE,MLINESTYLE,ACDBDETAILVIEWSTYLE,ACDBSECTIONVIEWSTYLE
? recode D types=MLEADERSTYLE,MLINESTYLE,ACDBDETAILVIEWSTYLE,ACDBSECTIONVIEWSTYLE
D10 = DWG source=dwg-vuoto-2010
T10 = DXF source=dwg-vuoto-2010-dxf
? twin D10 T10 types=MLEADERSTYLE,MLINESTYLE,ACDBDETAILVIEWSTYLE,ACDBSECTIONVIEWSTYLE
D13 = DWG source=dwg-vuoto-2013
T13 = DXF source=dwg-vuoto-2013-dxf
? twin D13 T13 types=MLEADERSTYLE,MLINESTYLE,ACDBDETAILVIEWSTYLE,ACDBSECTIONVIEWSTYLE
```

Righe da controllare: `twin` e `recode` `same` nelle tre versioni (nel 2010 e
2013 i riferimenti degli stili di vista ai dizionari di round-trip li toglie
la regola dei riferimenti esclusi di PT4). Niente oracolo.

- **Strumenti:** `twin`, `recode` e le definizioni `DWG` annunciate da PT33 (vere con PT4); le domande dell'oracolo su un disegno `DWG` dal gemello (PT5, strada **A**); le fonti da RT10. Tutto in «Dipende da» del RT.
- **Dipendenze:** PT22; l'ordine di `OBJECTS` (PT20), in «Dipende da» di PT22.
- **Fonte:** i gemelli di AutoCAD di [dxf-di-prova.md](dxf-di-prova.md); i conteggi `not-in-dwg` e `dwg-only`, dove servono, dai risultati di dwg-analisi a `e8a419e` (oggetti `missing` ed `extra` di LibreDWG, che decodifica tutto).
- **Risposte condivise:** nessuna: le domande hanno `types=` sui tipi del pacchetto, e le domande dell'oracolo su un disegno `DWG` le risponde il gemello.
- **Regole già scritte:** ADR 0062, punto 11; PT4 (riferimenti esclusi); ADR 0018, punto 6.
