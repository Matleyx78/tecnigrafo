# [0.8.3-PT18] `io`: quote di ogni tipo, `ARC_DIMENSION`, `LARGE_RADIAL_DIMENSION`

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT18]` (#…), agente codex, fascia leggera
- **Dipende da:** PT13, PT14 (stili di quota e blocchi `*D`), RT18
- **Modulo:** `io` (`io/src/dwg/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 2–4, 11 e 17; le schede [PT9](PT9-descrizione-unica.md) (la descrizione e i dati comuni) e [PT10](PT10-read-dwg.md) (il registro, gli ordini, i grezzi); in ACadSharp `DwgObjectReader.cs` (`readCommonDimensionData` e i lettori dei sottotipi; ACadSharp non conosce `LARGE_RADIAL_DIMENSION`); in LibreDWG `dwg.spec` (`DIMENSION_*`, `ARC_DIMENSION`, `LARGE_RADIAL_DIMENSION`); l'analisi, §§ 2.2, 4.4 e 5.1 (il 70 delle quote che ACadSharp cambia scrivendo; l'`ARC_DIMENSION` del 2010 che LibreDWG legge storto); i gemelli `dwg-quote`

## File

- `io/src/dwg/dwg_dimensions.hpp`, `io/src/dwg/dwg_dimensions.cpp` (nuovi)
- `tests/io/dwg_dimensions_test.cpp` (nuovo)
- `io/src/dwg/dwg_types.cpp` e `io/src/dwg/dwg_types.hpp` (file comuni: le righe dei tipi, in ordine alfabetico)
- `io/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)

## Cosa fare

1. Le descrizioni dei sottotipi del DWG (lineare, allineata, angolare a due
   linee e a tre punti, raggio, diametro, coordinata), tutti `DIMENSION` nel
   DXF con il loro 70, e di `ARC_DIMENSION` e `LARGE_RADIAL_DIMENSION`, con il
   blocco `*D` (nome dal risolutore), lo stile, il testo sostituito,
   l'angolo del testo, la sostituzione con XDATA e la grafica proxy (92 e 310)
   dove il gemello la porta.
2. Da guardare: il 70 (tipo e bit 32 e 128), il 2010 di `ARC_DIMENSION`, le
   catene continuate e di base.

## Regole della tappa che valgono qui

- Una descrizione per tipo, che legge, scrive ed elenca i gruppi (ADR 0062, punto 3); i campi dal lettore di ACadSharp e da LibreDWG, incrociati e controllati sui gemelli; le letture sbagliate delle due librerie (analisi, §§ 2.2, 2.3, 7, 9.2) non si copiano.
- Il riferimento è il gemello di AutoCAD: dove le due fonti e il gemello non tornano, fa testo il gemello (DECISIONI.md, 2026-12-02).
- Provenienza e avvisi nei file (ADR 0062, punto 17).
- File comuni: `dwg_types.cpp` e `.hpp`, `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- Una quota per sottotipo dei gemelli: andata e ritorno nelle tre versioni e
  gruppi uguali al gemello.

## Fatto quando

- I casi di RT18 passano (`twin` e `recode` con `types=` sui tipi del pacchetto, nelle tre versioni); la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/dwg/quote/domande.tgq
; oracle: ezdxf
D = DWG source=dwg-quote-2018
T = DXF source=dwg-quote-2018-dxf
; cambia con #<issue di PT18>
? twin D T types=DIMENSION,ARC_DIMENSION,LARGE_RADIAL_DIMENSION
? recode D types=DIMENSION,ARC_DIMENSION,LARGE_RADIAL_DIMENSION
? entity D <handle di una lineare>
? entity D <handle di una radiale>
D10 = DWG source=dwg-quote-2010
T10 = DXF source=dwg-quote-2010-dxf
? twin D10 T10 types=DIMENSION,ARC_DIMENSION,LARGE_RADIAL_DIMENSION
```

Righe da controllare: `twin` e `recode` `same` nelle tre versioni (il 2010
per `ARC_DIMENSION`); `entity` di due quote gestite dall'oracolo (lineari,
raggio e diametro sono gestite, ADR 0047; le altre restano non gestite nel
modello ma decodificate nel DWG). **Niente `generated`**: su un disegno letto
la domanda prende la quota sola, senza il suo blocco `*D`, e il blocco della
radiale `FD` di `dwg-quote-2018` ha anche `MTEXT` e `POINT`, fuori dalle forme
di `generated` dell'oracolo. Nemmeno il rapporto lo mostra: la lettura sposta
la grafica del blocco `*D` nella quota (`attachDimensionBlock` di
`dxf_blocks.cpp`), le righe `blocks:` elencano le definizioni della tabella e
la riga della quota non elenca la grafica. Il contenuto dei blocchi `*D` lo
prova `twin` **senza** `types=` su `dwg-quote` e `dwg-quote-z` nelle tre
versioni, a tipi finiti (RT30): il nostro DXF riscrive i `*D` dalla grafica
delle quote, e li confronta per handle con quelli di AutoCAD, `*D5` della
radiale `FD` compreso.

- **Strumenti:** `twin`, `recode` e le definizioni `DWG` annunciate da PT33 (vere con PT4); le domande dell'oracolo su un disegno `DWG` dal gemello (PT5, strada **A**); le fonti da RT10. Tutto in «Dipende da» del RT.
- **Dipendenze:** PT18, con stili di quota e blocchi `*D` (PT13, PT14); le entità dei blocchi `*D` non servono a queste domande.
- **Fonte:** i gemelli di AutoCAD di [dxf-di-prova.md](dxf-di-prova.md); i conteggi `not-in-dwg` e `dwg-only`, dove servono, dai risultati di dwg-analisi a `e8a419e` (oggetti `missing` ed `extra` di LibreDWG, che decodifica tutto).
- **Risposte condivise:** nessuna: le domande hanno `types=` sui tipi del pacchetto, e le domande dell'oracolo su un disegno `DWG` le risponde il gemello.
- **Regole già scritte:** ADR 0047 (quote), ADR 0044; ADR 0018, punto 6; rapporto.md.
