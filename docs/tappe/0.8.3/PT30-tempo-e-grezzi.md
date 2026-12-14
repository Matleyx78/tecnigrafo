# [0.8.3-PT30] Tempo di `dwg-grande` e lista di lavoro dei grezzi

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT30]` (#…), agente codex, fascia media: i
  casi finali con i gemelli interi, scritti a tipi finiti; la misura e il
  documento non hanno casi
- **Dipende da:** PT12, PT15–PT26 (tutti i tipi), RT30
- **Modulo:** documenti (`docs/formati/`), un banco in `tests/bench/` e un
  passo della CI (la scheda permette `.github/workflows/ci.yml`, solo il job
  `linux-release`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti
  11 e 18, e i rischi; la scheda della [1.0](../1.0-stabilita.md) (l'obiettivo
  di tempo: un milione di segmenti aperti in meno di 5 s);
  `tests/bench/selection_bench.cpp` e le sue righe in `tests/CMakeLists.txt`
  (come è fatto un banco: `tg_bench`, fuori da ctest);
  `.github/workflows/ci.yml` (il job `linux-release`, «Linux (GCC,
  Release)», con il preset `ci-release`, che costruisce tutti i bersagli e
  scarica le fonti in `build/verifica-sorgenti`);
  `io/src/dwg/dwg_read.hpp` (`readDwgFull` e `DwgTimes`, PT10, punto 8);
  l'analisi di dwg-analisi, §§ 2.1 e 6.3; [dxf-di-prova.md](dxf-di-prova.md)

## File

- `tests/bench/dwg_bench.cpp` (nuovo) e le sue righe in `tests/CMakeLists.txt`
  (file comune: il bersaglio `tg_dwg_bench`, con `io/src` fra le cartelle
  delle intestazioni, come `tg_tests`)
- `.github/workflows/ci.yml` (solo il passo nuovo nel job `linux-release`)
- `docs/formati/dwg.md` (nuovo)

## Cosa fare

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

- Il banco compila e, senza la fonte, lo dice ed esce con 0.

## Fatto quando

- Il passo della CI scrive i quattro tempi nel log della pull request;
  `docs/formati/dwg.md` ha il tempo, letto da lì, e la lista; i casi di RT30
  sono verdi (lo sono dalla loro pull request); la CI è verde.

## Prova a secco dei riferimenti

I casi di RT30: i **casi finali** dei criteri di chiusura, a tipi finiti. Non
stanno in attesa: si scrivono quando i pacchetti di tipi sono tutti uniti (le
dipendenze di RT30) e nascono verdi, senza file in `in-attesa/` (piano,
«Casi finali»). Se un caso non passa, è un difetto di un pacchetto di tipi:
RT30 lo scrive nella pull request, con il caso e la riga, e si ferma; il
responsabile apre la correzione.

```text
# casi/dwg/gemelli/domande.tgq
; oracle: ezdxf
D18 = DWG source=dwg-acis-2018
T18 = DXF source=dwg-acis-2018-dxf
D13 = DWG source=dwg-acis-2013
T13 = DXF source=dwg-acis-2013-dxf
D10 = DWG source=dwg-acis-2010
T10 = DXF source=dwg-acis-2010-dxf
? twin D18 T18
? twin D13 T13
? twin D10 T10
? versions D18 D13
? versions D18 D10
? raw D18
? raw D13
? raw D10
G = DWG source=dwg-stile-tabella-cella-2018
H = DXF source=dwg-stile-tabella-cella-2018-dxf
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

Righe da controllare: `twin` senza differenze, con i soli conteggi
`not-in-dwg`, `dwg-only` e `raw` (PT4: i conteggi non accompagnano `same`), e
le eccezioni dichiarate delle schede (`A7` di `dwg-spline`, PT24; 280 e 281
di `dwg-stile-tabella-senza-titolo` e `-senza-intestazione`, PT23); `raw` con
i grezzi della D4; `versions` `same`, salvo le differenze che i dati dei due
DWG portano, controllate sui gemelli come dice PT4, punto 5. Ogni riga è già
verificata, tipo per tipo, dai RT dei tipi: qui si controlla che non resti
niente fuori.

- **Strumenti:** `twin`, `versions`, `raw` e le definizioni `DWG` da PT4;
  l'oracolo da PT5 (strada **A**); le fonti da RT10.
- **Dipendenze:** tutti i pacchetti di tipi (PT12, PT15–PT26, e con loro
  PT13, PT14, PT20), in «Dipende da» di RT30.
- **Fonte:** i gemelli di AutoCAD; i conteggi `raw`, `not-in-dwg` e
  `dwg-only` dai risultati di dwg-analisi a `e8a419e` e dagli «Handles DXF …
  vs 2018» dei `.txt`, come in RT10 e RT20; la D4 per i grezzi.
- **Risposte condivise:** nessuna: i casi nascono a tipi finiti, e `raw` e
  `twin` senza `types=` non cambiano più.
- **Regole già scritte:** PT4 (le regole di `twin` e `versions`, gli esiti
  disgiunti); N1 e N2; le eccezioni di PT23 e PT24; ADR 0062, punti 4, 11 e
  16.
