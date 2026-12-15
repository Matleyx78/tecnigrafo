# [0.8.3-PT15] `io`: `LINE`, `ARC`, `CIRCLE`, `POINT`, `SOLID`, `3DFACE`, `XLINE`, `RAY`, `LWPOLYLINE`, `ELLIPSE`

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT15]` (#…), agente claude, fascia leggera
- **Dipende da:** PT13 (tabelle: nomi di layer e tipi di linea), PT14 (blocchi e ordine delle entità), RT15
- **Modulo:** `io` (`io/src/dwg/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 2–4, 11 e 17; le schede [PT9](PT9-descrizione-unica.md) (la descrizione e i dati comuni) e [PT10](PT10-read-dwg.md) (il registro, gli ordini, i grezzi); in ACadSharp `DwgObjectReader.cs` (`readLine`, `readArc`, `readCircle`, `readPoint`, `readSolid`, `readFace3D`, `readXLine`, `readRay`, `readLWPolyline`, `readEllipse`); in LibreDWG `dwg.spec`; l'analisi, §§ 2.2 e 9.2 (`ELLIPSE` senza buchi; 440 in più di ACadSharp, 347 in più di LibreDWG nel 2010); i gemelli `dwg-entita-base`, `dwg-specchiati`, `dwg-quote-z`, `dwg-solid`, `dwg-ellissi`, `dwg-non-gestiti`, `dwg-grande`

## File

- `io/src/dwg/dwg_entities_simple.hpp`, `io/src/dwg/dwg_entities_simple.cpp` (nuovi)
- `tests/io/dwg_entities_simple_test.cpp` (nuovo)
- `io/src/dwg/dwg_types.cpp` e `io/src/dwg/dwg_types.hpp` (file comuni: le righe dei tipi, in ordine alfabetico)
- `io/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)

## Cosa fare

1. Le descrizioni delle dieci entità, con i dati comuni di PT9: punti con il Z
   e le forme compatte del DWG (`DD` sugli estremi della `LINE`, il segnale del
   Z nullo), spessore (`BT`), estrusione (`BE`), la `LWPOLYLINE` compatta
   (segnali, larghezza costante, elevazione, vertici, bulge, identificativi e
   larghezze per vertice), i lati invisibili della `3DFACE`, il punto e la
   direzione di `XLINE` e `RAY`, l'`ELLIPSE` con la normale −Z delle
   specchiate.
2. I gruppi nell'ordine dei gemelli (per esempio `10/20/30` poi `11/21/31`,
   anche se nei bit X e Y vengono a coppie).
3. Da guardare: le entità con estrusione −1 (`dwg-specchiati`), con quota Z,
   spessore e normali inclinate (`dwg-quote-z`); la trasparenza (440) e il
   colore vero; le 100.000 linee di `dwg-grande`.

## Regole della tappa che valgono qui

- Una descrizione per tipo, che legge, scrive ed elenca i gruppi (ADR 0062, punto 3); i campi dal lettore di ACadSharp e da LibreDWG, incrociati e controllati sui gemelli; le letture sbagliate delle due librerie (analisi, §§ 2.2, 2.3, 7, 9.2) non si copiano.
- Il riferimento è il gemello di AutoCAD: dove le due fonti e il gemello non tornano, fa testo il gemello (DECISIONI.md, 2026-12-02).
- Provenienza e avvisi nei file (ADR 0062, punto 17).
- File comuni: `dwg_types.cpp` e `.hpp`, `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- Per ogni tipo, un oggetto con i valori di un gemello: andata e ritorno nelle
  tre versioni e gruppi uguali al gemello; una `LWPOLYLINE` con larghezze per
  vertice e bulge; una `LINE` con Z e una con gli estremi a Z diversa.

## Fatto quando

- I casi di RT15 passano (`twin` e `recode` con `types=` sui tipi del pacchetto, nelle tre versioni); la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/dwg/entita-semplici/domande.tgq
; oracle: ezdxf
D = DWG source=dwg-entita-base-2018
T = DXF source=dwg-entita-base-2018-dxf
; cambia con #<issue di PT15>
? twin D T types=LINE,ARC,CIRCLE,LWPOLYLINE
? recode D types=LINE,ARC,CIRCLE,LWPOLYLINE
? entity D 9A
S = DWG source=dwg-specchiati-2010
U = DXF source=dwg-specchiati-2010-dxf
? twin S U types=ARC,CIRCLE,LWPOLYLINE
Z = DWG source=dwg-quote-z-2013
Y = DXF source=dwg-quote-z-2013-dxf
? twin Z Y types=LINE,ARC,CIRCLE,LWPOLYLINE
E = DWG source=dwg-ellissi-2018
F = DXF source=dwg-ellissi-2018-dxf
? twin E F types=ELLIPSE
? recode E types=ELLIPSE
N = DWG source=dwg-non-gestiti-2018
M = DXF source=dwg-non-gestiti-2018-dxf
? twin N M types=POINT,3DFACE,XLINE,RAY
O = DWG source=dwg-solid-2010
P = DXF source=dwg-solid-2010-dxf
? twin O P types=SOLID
? count O
G = DWG source=dwg-grande-2018
H = DXF source=dwg-grande-2018-dxf
? twin G H types=LINE
```

Righe da controllare: `twin` `same` sui tipi del pacchetto in 2010, 2013 e
2018 (gli handle sono quelli dei gemelli; l'ordine in `ENTITIES` compreso);
`recode` `same`; `entity` e `count` dall'oracolo (il gemello). `count` si
chiede solo su `dwg-solid`, che ha soltanto `SOLID`: su un disegno con tipi di
altri pacchetti cambierebbe con loro. La `generated` dell'`INSERT` di
`dwg-ellissi` è di RT17.

- **Strumenti:** `twin`, `recode` e le definizioni `DWG` annunciate da PT33 (vere con PT4); le domande dell'oracolo su un disegno `DWG` dal gemello (PT5, strada **A**); le fonti da RT10. Tutto in «Dipende da» del RT.
- **Dipendenze:** PT15, con le tabelle (PT13) e i blocchi (PT14) già uniti.
- **Fonte:** i gemelli di AutoCAD di [dxf-di-prova.md](dxf-di-prova.md); i conteggi `not-in-dwg` e `dwg-only`, dove servono, dai risultati di dwg-analisi a `e8a419e` (oggetti `missing` ed `extra` di LibreDWG, che decodifica tutto).
- **Risposte condivise:** nessuna: le domande hanno `types=` sui tipi del pacchetto, e le domande dell'oracolo su un disegno `DWG` le risponde il gemello.
- **Regole già scritte:** ADR 0018, punti 5 e 6 (estrusione −1, tolleranza); ADR 0052 (ellisse); rapporto.md per `entity`.
