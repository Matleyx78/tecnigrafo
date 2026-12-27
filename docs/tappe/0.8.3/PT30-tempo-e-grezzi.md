# [0.8.3-PT30] `script`: il confronto intero; il tempo di `dwg-grande` e la lista di lavoro dei grezzi

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT30]` (#…), agente codex, fascia media: i
  casi finali con i gemelli interi, in attesa di questo pacchetto; la misura e
  il documento non hanno casi
- **Dipende da:** PT4 (il confronto, `dxf_compare.cpp`), PT12, PT15–PT26
  (tutti i tipi), RT30
- **Modulo:** `script` (la forma intera di `twin` e `raw`), con un banco in
  `tests/bench/`, un passo della CI (la scheda permette
  `.github/workflows/ci.yml`, solo il job `linux-release`) e un documento in
  `docs/formati/`: è la chiusura della lettura a tipi finiti (piano,
  «Motivi»)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti
  11 e 18, e i rischi; la scheda della [1.0](../1.0-stabilita.md) (l'obiettivo
  di tempo: un milione di segmenti aperti in meno di 5 s);
  `tests/bench/selection_bench.cpp` e le sue righe in `tests/CMakeLists.txt`
  (come è fatto un banco: `tg_bench`, fuori da ctest);
  `.github/workflows/ci.yml` (il job `linux-release`, «Linux (GCC,
  Release)», con il preset `ci-release`, che costruisce tutti i bersagli e
  scarica le fonti in `build/verifica-sorgenti`);
  `io/src/dwg/dwg_read.hpp` (`readDwgFull` e `DwgTimes`, PT10, punto 8);
  la scheda [PT4](PT4-domande-dwg.md), punti 4 e 7 (`twin` e `raw` senza
  `types=`, annunciate fino a qui), e `script/src/dxf_compare.cpp`;
  l'analisi di dwg-analisi, §§ 2.1 e 6.3; [dxf-di-prova.md](dxf-di-prova.md)

## File

- `script/src/dxf_compare.cpp`, `script/src/dwg_questions.cpp` (la forma
  senza `types=`), `docs/verifica/domande.md` (la riga degli annunci si
  toglie), `tests/script/dxf_compare_test.cpp` e
  `tests/script/dwg_questions_test.cpp` (i casi nuovi)
- `tests/bench/dwg_bench.cpp` (nuovo) e le sue righe in `tests/CMakeLists.txt`
  (file comune: il bersaglio `tg_dwg_bench`, con `io/src` fra le cartelle
  delle intestazioni, come `tg_tests`)
- `.github/workflows/ci.yml` (solo il passo nuovo nel job `linux-release`)
- `docs/formati/dwg.md` (nuovo)

## Cosa fare

0. **Il confronto intero** (PT4, punti 4 e 7): `twin <D> <T>` e `raw <D>`
   senza `types=` rispondono, con tutti gli oggetti e i due pseudo-tipi
   `HEADER` e `CLASSES`, l'ordine di ogni sezione su tutti gli oggetti, e
   `raw` con ogni tipo grezzo. Le regole sono quelle di PT4, che non cambiano:
   qui si toglie l'annuncio. Fino a qui le due forme restano annunciate
   perché i casi finali (RT30) passerebbero all'unione dell'ultimo pacchetto
   di tipi, che non si sa quale sia, e un caso in attesa che passa ferma la
   CI; con l'annuncio passano con questo pacchetto, che li toglie da
   `in-attesa/` come ogni lavoro.
1. **Tempo** (rischio dell'ADR 0062): il banco `tg_dwg_bench <cartella delle
   fonti>` legge `dwg-grande-2018` con `readDwgFull` (PT10) cinque volte e
   scrive, per la mediana, i quattro tempi di `DwgTimes` (contenitore,
   decodifica, gruppi, assemblatore) e il totale, con il tipo di build
   (`TG_BENCH_BUILD_TYPE`) e il numero di entità; senza la fonte scrive che
   manca ed esce con 0. Come gli altri banchi non è un test di ctest e non
   ferma niente.
2. **Il passo della CI:** nel job `linux-release`, dopo `Verifica`, un passo
   `DWG read time (measure)` che esegue
   `build/ci-release/tests/tg_dwg_bench build/verifica-sorgenti` (il percorso
   esatto del bersaglio lo dà il build): è la build Release con le opzioni
   della CI, e le fonti ci sono già perché la verifica le ha scaricate. Il
   passo esce sempre con 0 (una misura, non un controllo) e resta nel
   workflow: ogni CI ridà il tempo.
3. **Il documento:** `docs/formati/dwg.md` con il tempo letto nel log del passo
   della pull request (con il numero dell'esecuzione), la macchina
   (`ubuntu-24.04` di GitHub, i processori che il log dice) e il confronto
   con l'obiettivo della 1.0 riportato a 100.000 linee (0,5 s). Se l'obiettivo
   non torna, lo scrive con la parte che pesa di più: è materiale per la 1.0,
   non un arresto.
4. **Lista di lavoro dei grezzi** (ADR 0062, punto 11): in
   `docs/formati/dwg.md` ogni tipo che resta grezzo, con il motivo (formato
   chiuso, nessuna fonte giusta, tipo raro) e la fonte che c'è per
   decodificarlo un giorno (ACadSharp, LibreDWG, nessuna), e dove compare nei
   file di prova; `VIEW`, `ACAD_TABLE`, `TABLECONTENT`, `TABLEGEOMETRY`,
   `3DSOLID`, `REGION`, `BODY`, `ACSH_*`, `ACAD_EVALUATION_GRAPH`,
   `ACDBASSOCPERSSUBENTMANAGER`, `ACDBPERSSUBENTMANAGER`, immagini, OLE,
   proxy, oggetti delle applicazioni verticali. Più la sezione «come si
   seguono le fonti» con la riga della prima pausa (ADR 0062, punto 18).

## Regole della tappa che valgono qui

- Il tempo è una misura, non un obiettivo della 0.8.3 (la 1.0 lo chiede).
- File comuni: `tests/CMakeLists.txt`, `.github/workflows/ci.yml` (PT2 ha il
  suo passo nel job `verifica`; qui solo il passo nuovo nel job
  `linux-release`).

## Test richiesti

- `twin` senza `types=` su due DXF a mano: `same`; un oggetto di un tipo che
  con `types=` non si chiedeva, diverso; `HEADER` e `CLASSES` confrontati;
  un oggetto fuori posto in `OBJECTS`. `raw` senza `types=`: ogni tipo.
- Il banco compila e, senza la fonte, lo dice ed esce con 0.

## Fatto quando

- I casi di RT30 passano e il loro file è tolto da `in-attesa/`; il passo
  della CI scrive i quattro tempi nel log della pull request;
  `docs/formati/dwg.md` ha il tempo, letto da lì, e la lista; la CI è verde.

## Prova a secco dei riferimenti

I casi di RT30: i **casi finali** dei criteri di chiusura. Si scrivono come gli
altri RT, con le domande annunciate da PT33 e le fonti di RT10, e stanno in
`tests/verifica/in-attesa/0.8.3-RT30.txt` con il numero di PT30 (ADR 0011,
punto 7). `twin` e `raw` senza `types=` restano annunciate fino a PT30 (punto
0), quindi i casi non passano prima del loro lavoro anche quando tutti i tipi
sono uniti; il confine `; cambia con #<issue di PT30>` prima della prima
domanda ferma anche il controllo anticipato di `versions`, che risponde già
prima (piano, «Casi che cambiano»).

```text
# casi/dwg/gemelli-dwg-acis/domande.tgq
; oracle: ezdxf
D18 = DWG source=dwg-acis-2018
T18 = DXF source=dwg-acis-2018-dxf
D13 = DWG source=dwg-acis-2013
T13 = DXF source=dwg-acis-2013-dxf
D10 = DWG source=dwg-acis-2010
T10 = DXF source=dwg-acis-2010-dxf
; cambia con #<issue di PT30>
? twin D18 T18
? twin D13 T13
? twin D10 T10
? versions D18 D13
? versions D18 D10
? raw D18
? raw D13
? raw D10
# casi/dwg/gemelli-dwg-stile-tabella-cella/domande.tgq
G = DWG source=dwg-stile-tabella-cella-2018
H = DXF source=dwg-stile-tabella-cella-2018-dxf
; cambia con #<issue di PT30>
? twin G H
? raw G
```

La **matrice**, sulle fonti di RT10:

- **21 gruppi in tre versioni** (`dwg-acis`, `dwg-blocchi`, `dwg-ellissi`,
  `dwg-entita-base`, `dwg-layout`, `dwg-non-gestiti`, `dwg-polilinee`,
  `dwg-polilinee-reti`, `dwg-quote`, `dwg-quote-z`, `dwg-retini`,
  `dwg-simbolo`, `dwg-simbolo-contatto`, `dwg-solid`, `dwg-specchiati`,
  `dwg-spline`, `dwg-stile-tabella-base`, `dwg-testi`, `dwg-vuoto`,
  `dwg-xref`, `dwg-xref-parte`): per ognuno `twin` **senza** `types=` e `raw`
  senza `types=` in 2010, 2013 e 2018, e `versions` 2018–2013 e 2018–2010;
- **13 gruppi con il solo 2018 leggibile** (`dwg-grande`, che nelle fonti c'è
  solo in 2018; `dwg-versioni-rifiutate`, di cui 2000, 2004 e 2007 sono
  rifiutate, RT10; le 11 varianti di `dwg-stile-tabella`): `twin` e `raw` in
  2018, niente `versions`;
- in tutto 76 `twin`, 76 `raw` e 42 `versions`, un file di domande per gruppo
  (`casi/dwg/gemelli-<gruppo>/domande.tgq`), così un caso che non passa dice
  il gruppo.

Righe da controllare: `twin` con i conteggi `not-in-dwg`, `dwg-only` e `raw`
(PT4: i conteggi non accompagnano `same`) e con le sole differenze che i dati
portano: le eccezioni dichiarate delle schede (`AA` di `dwg-ellissi`, PT15:
`different AA ELLIPSE 41` nelle tre versioni; il 62 dei `LAYER` con un colore
vero, PT13, punto 5, nella tabella qui sotto; `A7` di `dwg-spline`, PT24; 280
e 281 di `dwg-stile-tabella-senza-titolo` e `-senza-intestazione`, PT23); in
`HEADER`, `$TDCREATE` e `$TDUPDATE` in ogni coppia e, dove il DWG e il gemello
vengono da due salvataggi, `$TDUUPDATE`, `$TDINDWG`, `$TDUSRTIMER` e
`$VERSIONGUID` (PT12); in `CLASSES`, `TABLECONTENT` e `TABLEGEOMETRY` di
`dwg-non-gestiti`, che nel DWG hanno un'istanza in più (gruppo 91); `raw` con
i grezzi della D4; `versions` `same`, salvo le differenze che i dati dei due
DWG portano, controllate sui gemelli come dice PT4, punto 5 (quelle note:
`8C`, `8D` e `91` di `dwg-spline` fra 2018 e 2010, PT24). Le quote di
`dwg-quote` e `dwg-quote-z`: `twin` confronta anche i loro blocchi `*D`, che
il nostro DXF riscrive dalla grafica delle quote (PT18). Ogni riga è già
verificata, tipo per tipo, dai RT dei tipi: qui si controlla che non resti
niente fuori.

Questi sono i `LAYER` con un colore vero il cui 62 nel gemello non è l'indice
più vicino al 420. La voce viene dopo quelle di `HEADER` e prima di quelle dei
blocchi e delle entità. Per `6 TABLE 70` (`VIEW`) e `57 VPORT 63` non c'è
nessuna voce.

| Gruppo | Voce | RGB del 420 | 62 nel gemello | 62 nostro |
|---|---|---|---|---|
| `dwg-acis` | `different 8D LAYER 62` | 92,121,188 | 163 | 153 |
| `dwg-ellissi` | `different 8F LAYER 62` | 64,128,201 | 163 | 153 |
| `dwg-entita-base` | `different 8F LAYER 62` | 173,41,67 | 15 | 13 |
| `dwg-retini` | `different 8E LAYER 62` | 118,96,51 | 37 | 35 |
| `dwg-solid` | `different 8C LAYER 62` | 171,64,129 | 225 | 233 |
| `dwg-testi` | `different 8D LAYER 62` | 62,118,209 | 163 | 153 |
| `dwg-versioni-rifiutate` | `different 8F LAYER 62` | 173,41,67 | 15 | 13 |

Vale per ogni `twin` del gruppo: nelle tre versioni, e nel solo 2018 per
`dwg-versioni-rifiutate`; in tutto 19 righe.

- **Strumenti:** `twin`, `versions`, `raw` e le definizioni `DWG` annunciate
  da PT33 (vere con PT4; `twin` e `raw` senza `types=` con PT30); l'oracolo
  da PT5 (strada **A**); le fonti da RT10. Tutto in «Dipende da» di RT30.
- **Dipendenze:** tutti i pacchetti di tipi (PT12, PT15–PT26, e con loro
  PT13, PT14, PT20), in «Dipende da» di PT30.
- **Fonte:** i gemelli di AutoCAD; i conteggi `raw`, `not-in-dwg` e
  `dwg-only` dai risultati di dwg-analisi a `e8a419e` e dagli «Handles DXF …
  vs 2018» dei `.txt`, come in RT10 e RT20; la D4 per i grezzi.
- **Risposte condivise:** nessuna: `twin` e `raw` senza `types=` rispondono
  solo da PT30, quando i tipi sono finiti, e non cambiano più.
- **Regole già scritte:** PT4 (le regole di `twin` e `versions`, gli esiti
  disgiunti); N1 e N2; le eccezioni di PT13, PT15, PT23 e PT24; ADR 0062, punti 4,
  11 e 16.
