# [0.8.3-PT12] `io`: variabili d'intestazione, seconda parte

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT12]` (#…), agente claude, fascia leggera
- **Dipende da:** PT11 (catena); PT13, PT14 e PT22 (i nomi dei record e
  degli stili che l'intestazione nomina); RT12
- **Modulo:** `io`
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti
  2–4; la scheda sorella [PT11](PT11-intestazione-1.md) (il confine fra le
  due parti e l'ordine del DXF) e [PT9](PT9-descrizione-unica.md); in
  ACadSharp `DwgHeaderReader.cs`, in LibreDWG `header_variables.spec`; i
  gemelli (sezione `HEADER`); [dxf-di-prova.md](dxf-di-prova.md), «Da sapere»

## File

- `io/src/dwg/dwg_header_vars_b.cpp` (nuovo)
- `io/src/dwg/dwg_header.cpp` e `io/src/dwg/dwg_header_vars.hpp` (catena)
- `io/CMakeLists.txt` (file comune)
- `tests/io/dwg_header_test.cpp` (i casi della seconda parte),
  `tests/CMakeLists.txt` (file comune)

## Cosa fare

1. Le variabili **dal blocco delle quote** (`$DIMPOST`, `$DIMSCALE`…) alla
   fine della sezione: gli handle degli oggetti di controllo delle tabelle e
   dei dizionari, le variabili aggiunte dal 2004, 2007, 2010 e 2013
   (`$INTERFEREOBJVS`, `$CMATERIAL`, `$REQUIREDVERSIONS`…), il CRC della
   sezione e i bit che restano.
2. Ogni variabile con codifica, versioni, nome e codice DXF, nella lista
   dell'ordine del DXF di PT11. Per le variabili che richiedono un nome
   al risolutore di PT9 (`$DIMTXSTY`, i blocchi delle frecce…),
   applicare PT11, punto 3: a nome illeggibile si omette la sola variabile
   e si dà il suo avviso. `$DIMSTYLE` e `$CMLSTYLE` li ha già letti PT11
   (punto 1), perché i loro bit sono nella prima parte.
3. Nessun bit della sezione resta non letto (il test lo controlla).

## Regole della tappa che valgono qui

- Come PT11. `$HANDSEED` non si confronta (ADR 0018, punto 6) e
  `$LASTSAVEDBY` vuoto nel gemello neanche (PT4): i DXF di prova sono
  ripuliti.
- File comuni: `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- L'intestazione intera scritta e riletta, nelle tre versioni; i bit che
  restano a fine sezione sono 0.

## Fatto quando

- I casi di RT12 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/dwg/intestazione/domande.tgq
; oracle: ezdxf
D = DWG source=dwg-vuoto-2018
T = DXF source=dwg-vuoto-2018-dxf
; cambia con #<issue di PT12>
? twin D T types=HEADER
? units D
D10 = DWG source=dwg-vuoto-2010
T10 = DXF source=dwg-vuoto-2010-dxf
? twin D10 T10 types=HEADER
P = DWG source=dwg-polilinee-2013
Q = DXF source=dwg-polilinee-2013-dxf
? twin P Q types=HEADER
```

Righe da controllare: `twin … types=HEADER` in 2010, 2013 e 2018, su un
disegno fatto con AutoCAD 2021 (`dwg-vuoto`, `$LASTSAVEDBY` vuoto nel gemello)
e su uno fatto con AutoCAD LT 2026 (`dwg-polilinee`). La risposta non è `same`:
elenca le sole differenze che i dati dei file portano. `$TDCREATE` e
`$TDUPDATE` sono `different` ovunque, perché il DWG tiene solo l'ora
universale e AutoCAD scrive nel DXF quella del fuso del PC; in `dwg-polilinee`
lo sono anche `$VERSIONGUID` e, nel 2018, `$TDUUPDATE`, `$TDINDWG` e
`$TDUSRTIMER`, perché il DWG è stato salvato di nuovo dopo il gemello. `units`
dall'oracolo. La ricodifica dell'intestazione la provano i test di unità:
`recode` è sugli oggetti.

- **Strumenti:** `twin` con `HEADER` annunciata da PT33 (vera con PT4); l'oracolo da PT5
  (strada **A**); le fonti da RT10, in «Dipende da».
- **Dipendenze:** PT11 e PT12 per le variabili; i nomi che l'intestazione
  porta al posto degli handle (`$CLAYER`, `$CELTYPE`, `$TEXTSTYLE`,
  `$DIMTXSTY` da PT13; `$DIMSTYLE` e i blocchi delle frecce da PT14;
  `$CMLSTYLE` da PT22), che PT12 ha in «Dipende da»: da lì viene il nome,
  anche per le variabili che legge PT11. Nessun comando.
- **Fonte:** i gemelli di AutoCAD.
- **Risposte condivise:** `units` di un disegno `DWG` la risponde il gemello
  e non cambia.
- **Regole già scritte:** ADR 0018, punto 6 (`$HANDSEED`); PT4 (`$LASTSAVEDBY`,
  N2 per le date).
