# [0.8.3-PT15] `io`: `LINE`, `ARC`, `CIRCLE`, `POINT`, `SOLID`, `3DFACE`, `XLINE`, `RAY`, `LWPOLYLINE`, `ELLIPSE`

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT15]` (#…), agente claude, fascia leggera
- **Dipende da:** PT13 (tabelle: nomi di layer e tipi di linea), PT14 (blocchi e ordine delle entità), RT15
- **Modulo:** `io` (`io/src/dwg/` e, per il punto 4, lo scrittore DXF comune,
  con un campo in `core`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 2–4, 11 e 17; le schede [PT9](PT9-descrizione-unica.md) (la descrizione e i dati comuni) e [PT10](PT10-read-dwg.md) (il registro, gli ordini, i grezzi); in ACadSharp `DwgObjectReader.cs` (`readLine`, `readArc`, `readCircle`, `readPoint`, `readSolid`, `readFace3D`, `readXLine`, `readRay`, `readLWPolyline`, `readEllipse`); in LibreDWG `dwg.spec`; l'analisi, §§ 2.2 e 9.2 (`ELLIPSE` senza buchi; 440 in più di ACadSharp, 347 in più di LibreDWG nel 2010); i gemelli `dwg-entita-base`, `dwg-specchiati`, `dwg-quote-z`, `dwg-solid`, `dwg-ellissi`, `dwg-non-gestiti`, `dwg-grande`

## File

- `io/src/dwg/dwg_entities_simple.hpp`, `io/src/dwg/dwg_entities_simple.cpp` (nuovi)
- `tests/io/dwg_entities_simple_test.cpp` (nuovo)
- `io/src/dwg/dwg_types.cpp` e `io/src/dwg/dwg_types.hpp` (file comuni: le righe dei tipi, in ordine alfabetico)
- `io/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)
- per il punto 4, lo scrittore DXF comune: `io/src/dxf_entity_common.hpp`,
  `io/src/dxf_entity_common.cpp`, `core/include/tg/core/entity_extras.hpp`
  (solo il campo nuovo), `tests/io/dxf_tables_test.cpp`,
  `tests/core/raw_data_test.cpp`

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
4. **I gruppi comuni tornano al posto letto** (ADR 0062, punti 3 e 4; «Le
   regole di `twin`», punto 3; correzione del 2026-12-27, #1239). Un'entità
   gestita passa dal modello, e `entityCommonGroups()` rimette le sue proprietà
   nell'ordine di `kCommonOrder`: `62 370 48 60 420 430 440`. AutoCAD scrive
   `62 420 440 48 370`, quindi la `LINE` `94` di `dwg-entita-base` darebbe
   `different 94 LINE 420`. Lo scrittore rimette allora ogni proprietà letta
   (8, 6, 62, 420, 48, 370) dove stava fra i gruppi di `AcDbEntity`, come
   `restorePlacement()` fa già per quota ed estrusione:
   - vale finché il modello la scrive, anche con un valore cambiato, e anche
     per il 62 che accompagna un 420 e oggi resta negli `extras`;
   - il **posto** del 62 non decide il suo **valore**. Con un colore RGB il 62
     letto si riscrive com'era solo se il file aveva anche il 420 e l'RGB del
     modello è ancora quello letto (ADR 0024, punto 2); altrimenti, nello stesso
     posto, esce l'indice più vicino al nuovo RGB (ADR 0024, punto 4). Oggi
     `entityCommonGroups()` tiene il 62 letto con qualunque RGB, perché il 420
     letto non resta negli `extras`: è un errore da correggere qui. I layer lo
     fanno già giusto (`io/src/dxf_tables.cpp`);
   - una proprietà che il modello non scrive più esce, e le altre restano dove
     sono;
   - una che nel file non c'era entra con `kCommonOrder`, come oggi, e così
     tutte quelle di un'entità fatta da un comando;
   - il posto sta negli `extras` dell'entità, in un campo accanto a
     `placementAnchors`, **vuoto quando lo scrittore darebbe da solo lo stesso
     ordine e lo stesso 62**: un'entità di un comando, scritta e riletta, lo ha
     vuoto. Quando il 62 letto non è l'indice più vicino al 420 letto, il campo
     porta anche quell'RGB; quando lo è, basta ricalcolarlo. La forma del campo
     la sceglie chi implementa.

   Vale per ogni DXF, di qualunque programma, e per le entità dentro i blocchi,
   che passano dalle stesse due funzioni (`takeEntityProperties` ed
   `entityCommonGroups`). Serve anche all'`INSERT` `DB` di `dwg-blocchi` (PT17)
   e ai blocchi `*D` di `dwg-quote` (RT30).

## Regole della tappa che valgono qui

- Una descrizione per tipo, che legge, scrive ed elenca i gruppi (ADR 0062, punto 3); i campi dal lettore di ACadSharp e da LibreDWG, incrociati e controllati sui gemelli; le letture sbagliate delle due librerie (analisi, §§ 2.2, 2.3, 7, 9.2) non si copiano.
- Il riferimento è il gemello di AutoCAD: dove le due fonti e il gemello non tornano, fa testo il gemello (DECISIONI.md, 2026-12-02).
- Provenienza e avvisi nei file (ADR 0062, punto 17).
- File comuni: `dwg_types.cpp` e `.hpp`, `io/CMakeLists.txt`, `tests/CMakeLists.txt`.
- **Un'ellisse intera si riscrive con 41 = 0 e 42 = 2π**, anche se nel file il
  giro parte da un altro punto (decisione del 2026-11-15, #679). È l'eccezione
  dichiarata di `twin` su `AA` di `dwg-ellissi`, un'ellisse esplosa da un blocco
  scalato (41 = 0.144301110384996, 42 = 6.427486417564582): `different AA
  ELLIPSE 41` nelle tre versioni. La descrizione del DWG dà invece i valori
  letti: `recode` è `same`.
- **Centro e asse di un'ellisse con normale −Z** sono globali e non si
  specchiano ([ADR 0052](../../adr/0052-ellisse.md), punto 1). Il codec DXF lo
  corregge [PT34](PT34-ellisse-normale-negativa.md), non questo pacchetto:
  `twin` e `recode` non cambiano, perché lettura e scrittura sono inverse prima
  e dopo.

## Test richiesti

- Per ogni tipo, un oggetto con i valori di un gemello: andata e ritorno nelle
  tre versioni e gruppi uguali al gemello; una `LWPOLYLINE` con larghezze per
  vertice e bulge; una `LINE` con Z e una con gli estremi a Z diversa.
- L'ordine dei gruppi comuni (punto 4), letti da un DXF e riscritti:
  - `8 6 62 420 440 48 370` (`LINE` `94`) e `8 6 62 440 370` (`LINE` `95`):
    uguali; lo stesso per una `LINE` dentro un blocco;
  - `8 62 370 420`, di un altro programma: uguale;
  - la `94` con un altro spessore di linea: il 370 cambia valore e resta in
    fondo; con il colore 1: `8 6 62 440 48 370`; con il colore `ByLayer`:
    `8 6 440 48 370`;
  - `8 62 370` con una scala del tipo di linea aggiunta: `8 62 370 48`; con un
    colore RGB: `8 62 370 420`;
- Il valore del 62 con un colore RGB (punto 4), insieme all'ordine:
  - la `94` non cambiata: 62 = 142 e 420 = 1544649 (23,145,201), come nel file,
    anche se l'indice più vicino è 132;
  - la `94` con l'RGB 255,0,0: ancora `8 6 62 420 440 48 370`, con 62 = 1 e
    420 = 16711680; rimesso 23,145,201: di nuovo 142 e 1544649;
  - `8 62 420` con 62 = 5 e 420 = 255, dove il campo nuovo è vuoto: con l'RGB
    255,0,0 esce `8 62 420` con 1 e 16711680;
  - `8 62 370` con 62 = 5 e senza 420: con l'RGB 255,0,0 esce `8 62 370 420` con
    62 = 1 e 420 = 16711680;
- Le entità di oggi e quelle dei comandi:
  - la `LINE` `32` di `EntityPropertiesEnterTheModel` esce come nel file,
    `8 62 420 60`: il test di oggi si aspetta `8 62 60 420` e si corregge;
  - un'entità di un comando con colore, spessore e scala, scritta e riletta: il
    campo nuovo è vuoto; `EntityExtras::empty()` ne tiene conto.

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
2018 (gli handle sono quelli dei gemelli; l'ordine in `ENTITIES` compreso, e
quello dei gruppi comuni delle `LINE` `94` e `95`, punto 4), **salvo**
`types=ELLIPSE` su `dwg-ellissi`, che nelle tre versioni risponde
`different AA ELLIPSE 41`; `recode` `same`; `entity` e `count` dall'oracolo (il
gemello). Niente `entity` su `AA` né sulle ellissi con normale −Z: l'oracolo dà
41 e 42 come nel file, e le seconde le prova RT34 sul gemello DXF. `count` si
chiede solo su `dwg-solid`, che ha soltanto `SOLID`: su un disegno con tipi di
altri pacchetti cambierebbe con loro. La `generated` dell'`INSERT` di
`dwg-ellissi` è di RT17.

- **Strumenti:** `twin`, `recode` e le definizioni `DWG` annunciate da PT33 (vere con PT4); le domande dell'oracolo su un disegno `DWG` dal gemello (PT5, strada **A**); le fonti da RT10. Tutto in «Dipende da» del RT.
- **Dipendenze:** PT15, con le tabelle (PT13) e i blocchi (PT14) già uniti.
- **Fonte:** i gemelli di AutoCAD di [dxf-di-prova.md](dxf-di-prova.md); i conteggi `not-in-dwg` e `dwg-only`, dove servono, dai risultati di dwg-analisi a `e8a419e` (oggetti `missing` ed `extra` di LibreDWG, che decodifica tutto).
- **Risposte condivise:** nessuna: le domande hanno `types=` sui tipi del pacchetto, e le domande dell'oracolo su un disegno `DWG` le risponde il gemello.
- **Regole già scritte:** ADR 0018, punti 5 e 6 (estrusione −1, tolleranza); ADR 0052 (ellisse); rapporto.md per `entity`.
