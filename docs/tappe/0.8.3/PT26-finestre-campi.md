# [0.8.3-PT26] `io`: `VIEWPORT`, `FIELD`, `FIELDLIST`, `DIMASSOC`, testo annotativo

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT26]` (#…), agente claude, fascia leggera
- **Dipende da:** PT13, PT14 (anche i blocchi e l'ordine dei layout), PT20
  (l'ordine di `OBJECTS`, dove stanno `FIELD`, `FIELDLIST` e `DIMASSOC`),
  RT26
- **Modulo:** `io` (`io/src/dwg/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 2–4, 11 e 17; le schede [PT9](PT9-descrizione-unica.md) (la descrizione e i dati comuni) e [PT10](PT10-read-dwg.md) (il registro, gli ordini, i grezzi); in ACadSharp `DwgObjectReader.cs` (`readViewport`, `readField`, `readFieldList`, `readDimensionAssociation`; ACadSharp non conosce il testo annotativo, `ACDB_TEXTOBJECTCONTEXTDATA_CLASS`); in LibreDWG `dwg.spec` e `dwg2.spec` (la sola fonte del testo annotativo, D5); l'analisi, §§ 2.2, 2.3 e 4.4 (`VIEWPORT` 63 in LibreDWG; le `DIMASSOC` che ACadSharp scarta); i gemelli `dwg-layout`, `dwg-non-gestiti`, `dwg-quote`

## File

- `io/src/dwg/dwg_annotations.hpp`, `io/src/dwg/dwg_annotations.cpp` (nuovi)
- `tests/io/dwg_annotations_test.cpp` (nuovo)
- `io/src/dwg/dwg_types.cpp` e `io/src/dwg/dwg_types.hpp` (file comuni: le righe dei tipi, in ordine alfabetico)
- `io/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)

## Cosa fare

1. Le descrizioni di `VIEWPORT` (le cinque finestre di `dwg-layout`, con i
   layer congelati, la finestra poligonale e quella da un cerchio),
   `FIELD` e `FIELDLIST` (i campi in `MTEXT` e `TEXT`), `DIMASSOC` (le quote
   associative di `dwg-quote`) e gli oggetti del testo annotativo
   (`ACDB_TEXTOBJECTCONTEXTDATA_CLASS`, con la seconda scala).
2. Da guardare: il 63 dei `VIEWPORT`, 250 con 421 = 3355443 in tutte quelle di
   `dwg-layout` (se l'indice non è nei bit vale la regola del `VPORT`,
   [PT13](PT13-tabelle.md), punto 5); i riferimenti delle `DIMASSOC` alle quote
   e alle geometrie.

## Regole della tappa che valgono qui

- Una descrizione per tipo, che legge, scrive ed elenca i gruppi (ADR 0062, punto 3); i campi dal lettore di ACadSharp e da LibreDWG, incrociati e controllati sui gemelli; le letture sbagliate delle due librerie (analisi, §§ 2.2, 2.3, 7, 9.2) non si copiano.
- Il riferimento è il gemello di AutoCAD: dove le due fonti e il gemello non tornano, fa testo il gemello (DECISIONI.md, 2026-12-02).
- Provenienza e avvisi nei file (ADR 0062, punto 17).
- File comuni: `dwg_types.cpp` e `.hpp`, `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- Una finestra per forma, un campo, una `DIMASSOC` e un oggetto del testo
  annotativo dei gemelli: andata e ritorno nelle tre versioni e gruppi uguali
  al gemello.

## Fatto quando

- I casi di RT26 passano (`twin` e `recode` con `types=` sui tipi del pacchetto, nelle tre versioni); la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/dwg/finestre-campi/domande.tgq
L = DWG source=dwg-layout-2018
M = DXF source=dwg-layout-2018-dxf
; cambia con #<issue di PT26>
? twin L M types=VIEWPORT
? recode L types=VIEWPORT
N = DWG source=dwg-non-gestiti-2013
O = DXF source=dwg-non-gestiti-2013-dxf
? twin N O types=FIELD,FIELDLIST,ACDB_TEXTOBJECTCONTEXTDATA_CLASS
? recode N types=FIELD,FIELDLIST,ACDB_TEXTOBJECTCONTEXTDATA_CLASS
Q = DWG source=dwg-quote-2010
R = DXF source=dwg-quote-2010-dxf
? twin Q R types=DIMASSOC
? recode Q types=DIMASSOC
```

Righe da controllare: `twin` e `recode` `same` nelle tre versioni (le
`VIEWPORT` stanno nello spazio carta, quindi restano non gestite nel modello,
ma decodificate nel DWG). Le `VIEWPORT` nei **due posti** del DXF: `A4` e `AF`
(con le altre dello spazio carta attivo) in `ENTITIES`, con il 67 a 1, dopo le
entità dello spazio modello; `D0` e `D8` nel blocco del secondo layout in
`BLOCKS`. `twin … types=VIEWPORT` le confronta tutte, con l'ordine (PT4): una
che manca o che cambia posto è una differenza. Niente oracolo.

- **Strumenti:** `twin`, `recode` e le definizioni `DWG` annunciate da PT33 (vere con PT4); le domande dell'oracolo su un disegno `DWG` dal gemello (PT5, strada **A**); le fonti da RT10. Tutto in «Dipende da» del RT.
- **Dipendenze:** PT26; l'ordine dei layout e dello spazio carta (PT14) e di `OBJECTS` (PT20), in «Dipende da» di PT26.
- **Fonte:** i gemelli di AutoCAD di [dxf-di-prova.md](dxf-di-prova.md); i conteggi `not-in-dwg` e `dwg-only`, dove servono, dai risultati di dwg-analisi a `e8a419e` (oggetti `missing` ed `extra` di LibreDWG, che decodifica tutto).
- **Risposte condivise:** nessuna: le domande hanno `types=` sui tipi del pacchetto, e le domande dell'oracolo su un disegno `DWG` le risponde il gemello.
- **Regole già scritte:** ADR 0062, punto 11; ADR 0018, punti 3 e 6; PT4.
