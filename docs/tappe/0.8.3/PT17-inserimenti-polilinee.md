# [0.8.3-PT17] `io`: `INSERT`, `MINSERT`, `POLYLINE`, `VERTEX`, `SEQEND`

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT17]` (#…), agente claude, fascia leggera
- **Dipende da:** PT13, PT14, PT15 e PT16 (gli `ATTRIB` che seguono gli
  `INSERT`, e le entità dei blocchi inseriti), RT17
- **Modulo:** `io` (`io/src/dwg/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 2–4, 11 e 17; le schede [PT9](PT9-descrizione-unica.md) (la descrizione e i dati comuni) e [PT10](PT10-read-dwg.md) (il registro, gli ordini, i grezzi); in ACadSharp `DwgObjectReader.cs` (`readInsert`, `readMInsert`, `readPolyline2D`, `readPolyline3D`, `readPolyfaceMesh`, `readPolygonMesh`, i `readVertex*`, `readSeqend`); in LibreDWG `dwg.spec`; l'analisi, §§ 4.4, 7 e 9.2 (il `MINSERT` che ACadSharp scrive male; la Z dei vertici della 2D chiusa e il colore delle facce che ACadSharp perde scrivendo; il 66 delle `3DMESH` e la sottoclasse dei vertici che LibreDWG sbaglia; il segnale della spline delle 3D); i gemelli `dwg-blocchi`, `dwg-polilinee`, `dwg-polilinee-reti`, `dwg-xref`, `dwg-simbolo`

## File

- `io/src/dwg/dwg_inserts.hpp`, `io/src/dwg/dwg_inserts.cpp` (nuovi)
- `io/src/dwg/dwg_polylines.hpp`, `io/src/dwg/dwg_polylines.cpp` (nuovi)
- `io/src/dwg/dwg_io.hpp`, `io/src/dwg/dwg_io.cpp`, `io/src/dwg/dwg_read.cpp` e,
  se serve, l'interfaccia di `io/src/dwg/dwg_types.hpp` (solo il punto 4: le
  larghezze della `POLYLINE`)
- `tests/io/dwg_inserts_test.cpp`, `tests/io/dwg_polylines_test.cpp` (nuovi);
  `tests/io/dwg_read_test.cpp` (sequenze di inserimento, punto 4 e
  proprietari delle polilinee lette da DWG)
- `io/src/dwg/dwg_types.cpp` e `io/src/dwg/dwg_types.hpp` (file comuni: le righe dei tipi, in ordine alfabetico)
- `io/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)
- `io/src/dxf_write.cpp`, `tests/io/dxf_write_test.cpp` (gruppo 330 dei
  membri della `POLYLINE`, anche nelle copie di EXPLODE)
- `tests/verifica/oracolo/ezdxf_attesi.py` e
  `tests/verifica/oracolo/controlla_casi.py` (proprietario di `ATTRIB` in
  decimale nel rapporto dell'oracolo e nella sua autoprova)

## Cosa fare

1. Le descrizioni di `INSERT` e `MINSERT` (nel DXF un `INSERT` con righe e
   colonne), con gli attributi che li seguono e il `SEQEND`; di `POLYLINE` 2D,
   3D, polifaccia (`PFACE`) e poligonale (`3DMESH`), con tutti i `VERTEX` (2D,
   3D, della mesh, della polifaccia e le facce) e il `SEQEND`.
2. Gli oggetti posseduti (attributi, vertici) nell'ordine del DWG, subito dopo
   il loro padre nella sezione (ordine di PT14). Dare a PT10 anche i legami
   di possesso con gli attributi e il termine: se un membro dell'inserimento
   resta solo nei bit, vale per tutta la sequenza (PT10, punti 1.3 e 1.5).
3. Da guardare: la Z dei vertici della 2D chiusa con elevazione, il colore
   della faccia di una `PFACE` (`recode` li controlla: analisi, §§ 7.3 e 9.4);
   il `MINSERT` `DE` di `dwg-blocchi`; i 70 e 75 delle polilinee a spline 3D; le
   sottoclassi dei vertici delle `3DMESH` (`AcDbPolygonMeshVertex`). La Z dei
   vertici della 2D chiusa è già nei loro bit: non serve l'elevazione del padre.
4. **Il 40 e il 41 di un `VERTEX` 2D dipendono dalla sua `POLYLINE`.** Nei bit
   ogni vertice 2D ha le sue due larghezze. AutoCAD scrive nel DXF il 40 solo se
   è diverso dal 40 della `POLYLINE`, e il 41 solo se è diverso dal suo 41,
   ognuno per conto suo: in `dwg-polilinee` il vertice `A8` ha il 40 e non il 41.
   Mancano il 40 in 101 vertici su 109 e il 41 in 102, sempre con valori non
   nulli. È una regola dei soli gruppi: `recode` riscrive sempre le due
   larghezze lette.
   - `GroupsContext` oggi dà i nomi e gli spazi, non i campi di un altro oggetto:
     gli si aggiunge il modo di chiedere le due larghezze di una `POLYLINE` 2D
     per handle, con un valore iniziale vuoto, così chi lo costruisce oggi non
     cambia. Le dà `DrawingReader` dall'oggetto decodificato, qualunque sia
     l'ordine dei due oggetti nel file.
   - Il confronto è fra i due valori letti, uguali o no, senza tolleranza. Uno 0
     diverso dal padre si scrive.
   - Se la `POLYLINE` è rimasta grezza o non c'è, il vertice dà tutti e due i
     gruppi, così nessuna larghezza si perde. Nessun gemello mostra questo caso
     né lo 0: sono scelte, non misure, e la pull request le scrive fra le cose
     non verificate.

## Regole della tappa che valgono qui

- Una descrizione per tipo, che legge, scrive ed elenca i gruppi (ADR 0062, punto 3); i campi dal lettore di ACadSharp e da LibreDWG, incrociati e controllati sui gemelli; le letture sbagliate delle due librerie (analisi, §§ 2.2, 2.3, 7, 9.2) non si copiano.
- Il riferimento è il gemello di AutoCAD: dove le due fonti e il gemello non tornano, fa testo il gemello (DECISIONI.md, 2026-12-02).
- Provenienza e avvisi nei file (ADR 0062, punto 17).
- File comuni: `dwg_types.cpp` e `.hpp`, `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- `INSERT DF` di `dwg-blocchi-2013` costruito con il solo `ATTRIB E2`
  illeggibile: nessun gruppo da `DF` al `SEQEND` incluso, una sola entità
  grezza `INSERT`, tutti gli handle conservati. Ripetere con il primo e
  l'ultimo attributo, il termine, il padre e con un `MINSERT`. Con i membri
  tutti leggibili resta l'ordine del gemello.
- Un `MINSERT`, una 2D chiusa con elevazione, una `PFACE` con il colore di una
  faccia, una `3DMESH` levigata: andata e ritorno nelle tre versioni e gruppi
  uguali al gemello.
- Una `POLYLINE` 2D su un disegno costruito, prima e dopo i suoi vertici nel
  file: larghezze uguali al padre (né 40 né 41), solo il 40 diverso, solo il 41
  diverso, tutti e due, uno 0 con il padre diverso da 0; con la `POLYLINE`
  illeggibile il vertice ha il 40 e il 41. In ogni caso i bit riscritti sono
  uguali.

## Fatto quando

- I casi di RT17 passano (`twin` e `recode` con `types=` sui tipi del pacchetto, nelle tre versioni); la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/dwg/inserimenti-polilinee/domande.tgq
; oracle: ezdxf
B = DWG source=dwg-blocchi-2018
C = DXF source=dwg-blocchi-2018-dxf
; cambia con #<issue di PT17>
? twin B C types=INSERT,ATTRIB,SEQEND
? recode B types=INSERT,SEQEND
? entity B DE
? entity B <handle di un INSERT con attributi>
P = DWG source=dwg-polilinee-2010
Q = DXF source=dwg-polilinee-2010-dxf
? twin P Q types=POLYLINE,VERTEX,SEQEND
? recode P types=POLYLINE,VERTEX,SEQEND
R = DWG source=dwg-polilinee-reti-2013
S = DXF source=dwg-polilinee-reti-2013-dxf
? twin R S types=POLYLINE,VERTEX,SEQEND
? recode R types=POLYLINE,VERTEX,SEQEND
```

Righe da controllare: `twin` e `recode` `same` sui tipi del pacchetto in
2010, 2013 e 2018 (`recode` trova i due errori di ACadSharp se il pacchetto li
ripete), salvo `twin` di `dwg-blocchi` con `ATTRIB` nel 2013 e nel 2010:
`not-in-dwg ATTRIB 2; dwg-only ATTRIB 2`, perché lì AutoCAD divide in due
l'attributo su più righe di `DF` e di `E7`, e la seconda parte ha handle diversi
nel DWG e nel gemello; `entity` del `MINSERT` e di un `INSERT` con attributi
dall'oracolo. `twin` con `ATTRIB` confronta anche il posto degli attributi, dopo
il loro `INSERT` e prima del `SEQEND` (in RT16 gli `ATTRIB` sono solo in
`recode`).
**Niente `generated`**: su un disegno letto la domanda prende un'entità sola,
senza la definizione del suo blocco (`questions.cpp`), quindi su un `INSERT`
non dà la geometria del blocco. La geometria degli inserimenti la prova il
rapporto di `OPEN` di `dwg-blocchi` e `dwg-ellissi` (le righe `blocks:` con le
entità dei blocchi e gli `INSERT` di `entities:`), a tipi finiti (RT27).

- **Strumenti:** `twin`, `recode` e le definizioni `DWG` annunciate da PT33 (vere con PT4); le domande dell'oracolo su un disegno `DWG` dal gemello (PT5, strada **A**); le fonti da RT10. Tutto in «Dipende da» del RT.
- **Dipendenze:** PT17, con le entità dei blocchi e gli attributi già decodificati (PT15, PT16), in «Dipende da» di PT17.
- **Fonte:** i gemelli di AutoCAD di [dxf-di-prova.md](dxf-di-prova.md); i conteggi `not-in-dwg` e `dwg-only`, dove servono, dai risultati di dwg-analisi a `e8a419e` (oggetti `missing` ed `extra` di LibreDWG, che decodifica tutto).
- **Risposte condivise:** nessuna: le domande hanno `types=` sui tipi del pacchetto, e le domande dell'oracolo su un disegno `DWG` le risponde il gemello.
- **Regole già scritte:** ADR 0044 (geometria generata), ADR 0045 (inserimenti); ADR 0018, punto 6; rapporto.md.
