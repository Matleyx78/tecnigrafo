# [0.8.3-PT25] `io`: `LEADER`, `MULTILEADER`, `MLINE`

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT25]` (#…), agente claude, fascia leggera
- **Dipende da:** PT13, PT14, PT16 (le estensioni dell'`MTEXT`, per il 40 e il 41
  del `LEADER`: punto 3), PT17 (`dwg_io.*` e `dwg_read.cpp`, file condivisi: il
  suo punto 4 cambia lo stesso `GroupsContext`), PT22 (`MLEADERSTYLE`,
  `MLINESTYLE`: il nome dello stile di `MLINE`), RT25
- **Modulo:** `io` (`io/src/dwg/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 2–4, 11 e 17; le schede [PT9](PT9-descrizione-unica.md) (la descrizione e i dati comuni) e [PT10](PT10-read-dwg.md) (il registro, gli ordini, i grezzi); in ACadSharp `DwgObjectReader.cs` (`readLeader`, `readMultiLeader`, `readMLine`); in LibreDWG `dwg.spec` e `dwg2.spec`; l'analisi, §§ 2.2, 4.4 e 8.5 (il `LEADER` con altezza e larghezza del testo a 0 e senza il riferimento all'annotazione in ACadSharp; i bit avanzati di `MULTILEADER` in LibreDWG; la grafica proxy di `MULTILEADER`); i gemelli `dwg-non-gestiti`

## File

- `io/src/dwg/dwg_leaders.hpp`, `io/src/dwg/dwg_leaders.cpp` (nuovi)
- `io/src/dwg/dwg_io.hpp`, `io/src/dwg/dwg_io.cpp`, `io/src/dwg/dwg_read.cpp` e,
  se serve, l'interfaccia di `io/src/dwg/dwg_types.hpp` (solo il punto 3: le
  estensioni dell'annotazione)
- `tests/io/dwg_leaders_test.cpp` (nuovo); `tests/io/dwg_read_test.cpp` (il
  punto 3)
- `io/src/dwg/dwg_types.cpp` e `io/src/dwg/dwg_types.hpp` (file comuni: le righe dei tipi, in ordine alfabetico)
- `io/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)

## Cosa fare

1. Le descrizioni di `LEADER` (con 40 e 41, l'altezza e la larghezza del
   testo, e il 340 dell'annotazione `MTEXT`), `MULTILEADER` (contesto, linee,
   contenuto, grafica proxy) e `MLINE` (stile per nome, vertici, elementi).
2. Da guardare: il riferimento del `LEADER` alla sua annotazione (senza,
   `AUDIT` di AutoCAD dà `Bad mtext id`: analisi, § 8.5); i campi di
   `MULTILEADER` che dipendono dalla versione (l'ultimo 295, dopo
   il 273, c'è solo dal 2013; quello del contesto c'è sempre).
3. **Il 40 e il 41 del `LEADER` non sono nei suoi bit**: dal 2010 il DWG non li
   ha più. Sono l'altezza e la larghezza delle estensioni dell'`MTEXT` indicato
   dal 340, che stanno nei bit di quell'`MTEXT` (in `dwg-non-gestiti` l'`MTEXT`
   `94`: 6.666666666666667 e 46.25 nelle tre versioni). È un valore calcolato per
   il DXF (ADR 0062, punto 4).
   - `GroupsContext` dà i nomi, gli spazi e, da PT17, le larghezze di una
     `POLYLINE`: gli si aggiunge, nello stesso modo, quello di chiedere le
     estensioni di un `MTEXT` per handle.
     Le dà `DrawingReader` dall'oggetto decodificato con la descrizione di PT16,
     che questo pacchetto legge e non cambia.
   - Se l'`MTEXT` è rimasto grezzo o non c'è, anche il `LEADER` resta grezzo, con
     un avviso, come per un nome illeggibile (PT10, punto 1.3), qualunque sia
     l'ordine dei due oggetti nel file.
   - Con un'altra annotazione, o senza (il 73 diverso da 0), 40 e 41 si omettono.
     Nessun gemello mostra questo caso: è una scelta, non una misura, e la pull
     request lo scrive fra le cose non verificate.

## Regole della tappa che valgono qui

- Una descrizione per tipo, che legge, scrive ed elenca i gruppi (ADR 0062, punto 3); i campi dal lettore di ACadSharp e da LibreDWG, incrociati e controllati sui gemelli; le letture sbagliate delle due librerie (analisi, §§ 2.2, 2.3, 7, 9.2) non si copiano.
- Il riferimento è il gemello di AutoCAD: dove le due fonti e il gemello non tornano, fa testo il gemello (DECISIONI.md, 2026-12-02).
- Provenienza e avvisi nei file (ADR 0062, punto 17).
- File comuni: `dwg_types.cpp` e `.hpp`, `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- Il `LEADER`, il `MULTILEADER` e la `MLINE` di `dwg-non-gestiti`: andata e
  ritorno nelle tre versioni e gruppi uguali al gemello, salvo i tre byte del 310
  qui sotto.
- I gruppi del `MULTILEADER` `95` **dopo il 310** nel 2018 e nel 2013, con
  l'ultimo 295: `twin` si ferma al primo gruppo diverso, il 310, e non li guarda.
- Il `LEADER` su un disegno costruito: 40 e 41 dall'`MTEXT`, prima e dopo di lui
  nel file; con l'`MTEXT` illeggibile resta grezzo; senza annotazione non ha né 40
  né 41.

## Fatto quando

- I casi di RT25 passano (`twin` e `recode` con `types=` sui tipi del pacchetto, nelle tre versioni); la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/dwg/direttrici/domande.tgq
N = DWG source=dwg-non-gestiti-2018
M = DXF source=dwg-non-gestiti-2018-dxf
; cambia con #<issue di PT25>
? twin N M types=LEADER,MULTILEADER,MLINE
? recode N types=LEADER,MULTILEADER,MLINE
N10 = DWG source=dwg-non-gestiti-2010
M10 = DXF source=dwg-non-gestiti-2010-dxf
? twin N10 M10 types=LEADER,MULTILEADER,MLINE
N13 = DWG source=dwg-non-gestiti-2013
M13 = DXF source=dwg-non-gestiti-2013-dxf
? twin N13 M13 types=LEADER,MULTILEADER,MLINE
```

Righe da controllare: `recode` `same` nelle tre versioni; `twin` `same` nel 2010
e `different 95 MULTILEADER 310` nel 2018 e nel 2013. La grafica proxy del
`MULTILEADER` `95` ha lì 3 byte su 676 diversi fra il DWG e il gemello, resti
della memoria di AutoCAD dopo la fine di una stringa: li portano i file, non la
lettura. Niente oracolo (le tre entità restano non gestite nel modello).

- **Strumenti:** `twin`, `recode` e le definizioni `DWG` annunciate da PT33 (vere con PT4); le domande dell'oracolo su un disegno `DWG` dal gemello (PT5, strada **A**); le fonti da RT10. Tutto in «Dipende da» del RT.
- **Dipendenze:** PT25 (con `MLINESTYLE` di PT22 per il nome dello stile e l'`MTEXT` di PT16 per il 40 e il 41 del `LEADER`).
- **Fonte:** i gemelli di AutoCAD di [dxf-di-prova.md](dxf-di-prova.md); i conteggi `not-in-dwg` e `dwg-only`, dove servono, dai risultati di dwg-analisi a `e8a419e` (oggetti `missing` ed `extra` di LibreDWG, che decodifica tutto).
- **Risposte condivise:** nessuna: le domande hanno `types=` sui tipi del pacchetto, e le domande dell'oracolo su un disegno `DWG` le risponde il gemello.
- **Regole già scritte:** ADR 0062, punto 11; ADR 0018, punto 6; PT4.
