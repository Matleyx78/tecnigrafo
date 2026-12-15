# [0.8.3-PT19] `io`: `HATCH`, `WIPEOUT`, `WIPEOUTVARIABLES`

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT19]` (#…), agente claude, fascia leggera
- **Dipende da:** PT13, PT14, PT20 (l'ordine di `OBJECTS`, dove sta
  `WIPEOUTVARIABLES`), RT19
- **Modulo:** `io` (`io/src/dwg/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 2–4, 11 e 17; le schede [PT9](PT9-descrizione-unica.md) (la descrizione e i dati comuni) e [PT10](PT10-read-dwg.md) (il registro, gli ordini, i grezzi); in ACadSharp `DwgObjectReader.cs` (`readHatch`, `readWipeout`, `readWipeoutVariables`); in LibreDWG `dwg.spec`; l'analisi, §§ 2.2 e 2.3 (il secondo colore del gradiente, 63 e 421, che ACadSharp perde; il 63 dello sfondo e un vertice del `WIPEOUT` che LibreDWG sbaglia); i gemelli `dwg-retini`, `dwg-non-gestiti`

## File

- `io/src/dwg/dwg_hatches.hpp`, `io/src/dwg/dwg_hatches.cpp` (nuovi)
- `tests/io/dwg_hatches_test.cpp` (nuovo)
- `io/src/dwg/dwg_types.cpp` e `io/src/dwg/dwg_types.hpp` (file comuni: le righe dei tipi, in ordine alfabetico)
- `io/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)

## Cosa fare

1. Le descrizioni di `HATCH` (contorni di ogni tipo di lato, isole, motivo
   con le righe, gradiente con i due colori, colore di sfondo, associatività
   con gli handle dei contorni, punti seme), `WIPEOUT` (l'immagine e il
   contorno) e dell'oggetto `WIPEOUTVARIABLES`.
2. Da guardare: il gradiente a due colori, il `SOLID` con colore vero e
   trasparenza, il doppio tratteggio, gli stili delle isole, i contorni
   associativi e no.

## Regole della tappa che valgono qui

- Una descrizione per tipo, che legge, scrive ed elenca i gruppi (ADR 0062, punto 3); i campi dal lettore di ACadSharp e da LibreDWG, incrociati e controllati sui gemelli; le letture sbagliate delle due librerie (analisi, §§ 2.2, 2.3, 7, 9.2) non si copiano.
- Il riferimento è il gemello di AutoCAD: dove le due fonti e il gemello non tornano, fa testo il gemello (DECISIONI.md, 2026-12-02).
- Provenienza e avvisi nei file (ADR 0062, punto 17).
- File comuni: `dwg_types.cpp` e `.hpp`, `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- Un retino per famiglia dei gemelli (motivo, `SOLID`, gradiente, contorno
  con archi) e il `WIPEOUT`: andata e ritorno nelle tre versioni e gruppi
  uguali al gemello.

## Fatto quando

- I casi di RT19 passano (`twin` e `recode` con `types=` sui tipi del pacchetto, nelle tre versioni); la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/dwg/retini/domande.tgq
; oracle: ezdxf
D = DWG source=dwg-retini-2018
T = DXF source=dwg-retini-2018-dxf
; cambia con #<issue di PT19>
? twin D T types=HATCH
? recode D types=HATCH
? entity D <handle del retino con gradiente>
D13 = DWG source=dwg-retini-2013
T13 = DXF source=dwg-retini-2013-dxf
? twin D13 T13 types=HATCH
N = DWG source=dwg-non-gestiti-2010
M = DXF source=dwg-non-gestiti-2010-dxf
? twin N M types=WIPEOUT,WIPEOUTVARIABLES
? recode N types=WIPEOUT,WIPEOUTVARIABLES
```

Righe da controllare: `twin` e `recode` `same` nelle tre versioni;
`entity` dall'oracolo (il retino con gradiente resta non gestito nel modello,
ADR 0044: la riga lo dice).

- **Strumenti:** `twin`, `recode` e le definizioni `DWG` annunciate da PT33 (vere con PT4); le domande dell'oracolo su un disegno `DWG` dal gemello (PT5, strada **A**); le fonti da RT10. Tutto in «Dipende da» del RT.
- **Dipendenze:** PT19; l'ordine di `OBJECTS` per `WIPEOUTVARIABLES` (PT20), in «Dipende da» di PT19.
- **Fonte:** i gemelli di AutoCAD di [dxf-di-prova.md](dxf-di-prova.md); i conteggi `not-in-dwg` e `dwg-only`, dove servono, dai risultati di dwg-analisi a `e8a419e` (oggetti `missing` ed `extra` di LibreDWG, che decodifica tutto).
- **Risposte condivise:** nessuna: le domande hanno `types=` sui tipi del pacchetto, e le domande dell'oracolo su un disegno `DWG` le risponde il gemello.
- **Regole già scritte:** ADR 0048 (retini), ADR 0044; ADR 0018, punto 6; rapporto.md.
