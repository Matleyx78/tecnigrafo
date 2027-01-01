# [F14] `io`: i DXF che AutoCAD apre e i retini che si riaprono

- **Tappa:** fuori tappa; corregge due difetti delle tappe chiuse (decisione del
  responsabile del 2026-12-31, in chat; la voce è in
  [DECISIONI.md](../../DECISIONI.md))
- **Issue:** #1401
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** forte; impegno medio
- **Riferimenti:** non servono prima: i valori attesi vengono da AutoCAD 2021, che
  ha accettato o rifiutato ogni gruppo una prova alla volta (dwg-analisi,
  `risultati/autocad-sonde-0.8.4-2/esiti.md`, parti A e C). Li fissano i test di
  `io`; prima del merge il responsabile apre in AutoCAD i DXF scritti dal ramo
- **Dipende da:** —
- **Modulo:** `io` (più il confronto della domanda `roundtrip` in `script`)
- **Da leggere:** [ADR 0018](../../adr/0018-conservazione-dati-non-gestiti.md),
  punti 4 e 6; in `io/src`: `dxf_skeleton.cpp`, `dxf_tables.cpp` (`layerRecord`,
  `writeRecordTable`, `writeNewTable`), `dxf_hatch.cpp`; in
  `script/src/file_questions.cpp` `firstDifference`

## Perché

1. **AutoCAD scarta i DXF scritti da Tecnigrafo** (`ErrorStatus=53`). In ogni
   disegno nato in Tecnigrafo mancano il 390 dei layer e la classe giusta
   nell'intestazione della tabella `DIMSTYLE`; con un `HATCH` mancano altri tre
   gruppi. Basta un layer nuovo per far scartare anche un disegno di AutoCAD.
   Succede anche con i `.cadx`, che contengono un DXF.
2. **I retini creati in Tecnigrafo non si riaprono.** Lo scrittore non mette il 71
   e il 97, e il lettore pretende tutti e due: salvato il disegno (anche in
   `.cadx`) e riaperto, l'`HATCH` è fra le entità non gestite, quindi non si vede
   e non si seleziona. I suoi dati nel file ci sono ancora. `roundtrip` non se ne
   accorge: confronta i gruppi, che restano uguali.

## File

- `io/src/dxf_skeleton.cpp`
- `io/src/dxf_tables.cpp`
- `io/src/dxf_dimension.cpp` (solo il 280, in scrittura)
- `io/src/dxf_hatch.cpp`, con la nuova intestazione `io/src/dxf_hatch.hpp`, e
  `io/src/dxf_blocks.cpp` (solo `BlockWriter::writeEntity`): le entità non
  modificate di un blocco si riscrivono dai gruppi letti, non dal modello
- `io/src/dxf_entities.cpp` (solo `decodeEntity`: un codec può dare da sé le
  posizioni dei gruppi di posizionamento, come fa quello degli `HATCH`)
- `script/src/file_questions.cpp` (solo `firstDifference`, con le sue funzioni di
  appoggio) e `script/src/dxf_compare.hpp` (solo la sua dichiarazione, per i test)
- `tests/io/dxf_write_test.cpp`, `tests/io/dxf_tables_test.cpp`,
  `tests/io/dxf_hatch_test.cpp`, `tests/io/dxf_blocks_test.cpp`,
  `tests/io/dxf_dimension_test.cpp`, `tests/script/file_test.cpp`
- `docs/adr/0018-conservazione-dati-non-gestiti.md` (solo il punto 6 e una
  riga **Precisazione:** in testa), `docs/verifica/domande.md` (solo la regola di
  `roundtrip`), `docs/DECISIONI.md` (la voce in fondo), questa scheda

## Cosa fare

### 1. In scrittura: aggiungere ciò che manca, togliere ciò che AutoCAD rifiuta

Vale per **ogni** DXF che si scrive, in tutte le versioni (dalla 2000 in su), e
quindi anche per il `drawing.dxf` dei `.cadx`. Un gruppo si aggiunge solo se il
record non ce l'ha; quello che c'è resta com'è.

| Dove | Gruppo | Posizione |
|---|---|---|
| ogni `LAYER`, compreso il layer `0` dello scheletro | `390` = `0` | dopo il 370, o al suo posto nell'ordine se il 370 manca |
| intestazione della `TABLE` `DIMSTYLE` | `100` = `AcDbDimStyleTable` | al posto di `AcDbDimStyleTableRecord`; se manca ogni classe della tabella, dopo il 70 |
| `HATCH` gestito | `210`, `220`, `230` = `0`, `0`, `1` | dopo 10, 20 e l'eventuale 30 |
| `HATCH` gestito | `71` = `0` | dopo il 70 |
| `HATCH` gestito, ogni contorno | `97` = `0` | in fondo al contorno |
| `HATCH` gestito con almeno un contorno che ha il bit 4 nel 92 | `47` = `1.0` | subito prima del 98 |

Un solo gruppo invece **si toglie**, perché con quello AutoCAD scarta il disegno:

| Dove | Gruppo | Quando |
|---|---|---|
| `DIMENSION` gestita, sottoclasse `AcDbDimension` | `280` | nelle versioni prima della 2010 (`AC1024`): 2000, 2004 e 2007 |

Le righe del 47 e del 280 vengono dalla prova in AutoCAD 2021 del commit `a143ca3`
(decisione del responsabile del 2026-12-31 nella issue #1401), che dava «in HATCH:
expected group code 47» e «in AcDbRotatedDimension: Unexpected DXF group code: 280».

- Il bit 4 del 92 vuol dire che il contorno è nato da un punto interno. Senza quel
  bit in nessun contorno il 47 non si aggiunge: nei 72 `HATCH` di AutoCAD in
  dxf-test-file è sempre così. Un 47 letto resta com'è.
- Il 280 si toglie da tutti i tipi di quota, nuovi o letti (Tecnigrafo lo scriveva in
  ogni versione), anche dalle quote messe in un blocco. Il 280 di un'altra
  sottoclasse resta. Dalla 2010 in su niente cambia: il 280 letto resta, e una quota
  che non l'ha non lo riceve.
- Una `DIMENSION` **letta** dentro un blocco non è gestita
  ([PT25](../0.8/PT25-quote-dxf.md)), quindi resta grezza, con il suo 280 se ce
  l'ha: un DXF 2000, 2004 o 2007 di Tecnigrafo 0.8.3 con una quota in un blocco si
  riscrive ancora con quel 280.
- `390 0` vale sempre, anche in un disegno che ha il dizionario
  `ACAD_PLOTSTYLENAME`: AutoCAD lo accetta con 0 errori di `AUDIT` e al
  salvataggio ci mette il suo. **Mai** l'handle di un oggetto che il disegno non
  ha: dà errori di `AUDIT`.
- Il 71 in fondo all'intestazione di `DIMSTYLE` resta.
- I record dei layer hanno il 390 in `kLayerOrder`, dopo il 370. Con il 370 va
  subito dopo di lui, anche se segue un 290; senza nessuno dei gruppi che lo
  precedono, dopo l'ultima classe (100) del record.
- «Ogni `LAYER`» comprende i record della tabella che il modello non tiene (un
  doppione, uno non valido): restano grezzi, con il solo 390 in più.
- «`HATCH` gestito» comprende quelli dentro un blocco e nel blocco `*D` di una
  quota gestita: i loro gruppi tornano come letti, con i soli gruppi della tabella
  in più.
- Gli altri gruppi di posizionamento di un `HATCH` (per esempio un 39) tornano
  dov'erano, come nelle altre entità (ADR 0018, punti 4 e 5). Lo scrittore può
  omettere il gruppo che li precede (i 42 di un contorno quando sono tutti 0, il
  motivo di un retino pieno) o aggiungerne uno (un 42 che manca fra altri): allora
  seguono l'ultimo gruppo prima di loro che si riscrive, quindi un 39 fra due
  vertici resta fra quei due.
- I gruppi di un blocco `102 {…}` e dell'XDATA sono di un'applicazione: non contano
  come gruppi del retino, restano interi dove sono, e niente si aggiunge fra loro.
- Una componente della normale che sta fuori posto, anche nella parte comune
  (`AcDbEntity`), c'è: non se ne aggiunge una seconda, che rovescerebbe il retino.
- Un `HATCH` non gestito resta grezzo, carattere per carattere.

### 2. In lettura: accettare i retini già scritti

In `dxf_hatch.cpp`, un `HATCH` senza il 71 o un contorno senza il 97 si legge
come se avessero `0`. Solo se il gruppo **manca**: con un valore non valido, o con
meno 330 di quelli che il 97 annuncia, l'entità resta non gestita come oggi. Così
i `.cadx` e i DXF già fatti mostrano di nuovo i loro retini, e salvandoli si
correggono. Il 71 vale `0` o `1`; ogni altro valore non è valido. Un 71, un 97 o un 47
fuori posto, in qualunque sottoclasse, non manca: l'entità resta non gestita, anche
se ce n'è un altro al suo posto. Lo stesso con un 47 che non è un numero. Dentro un
blocco `102 {…}` in fondo al retino, invece, quei codici sono di un'applicazione e non
contano. Un `HATCH` senza il 47 si legge come prima.

### 3. `roundtrip`

I gruppi della tabella non sono una differenza quando nel file di partenza
mancano e in quello riscritto hanno esattamente quei valori, in quella posizione;
così anche la classe sbagliata di `DIMSTYLE` diventata quella giusta, e il `280` =
`0` subito dopo la classe `AcDbDimension` che manca in un file riscritto in una
versione prima della 2010. Ogni altro gruppo in più o in meno resta una differenza,
anche un 280 tolto che aveva un altro valore o un altro posto, per esempio con un
blocco `102 {…}` fra la classe e lui. I casi già uniti che
oggi rispondono `identical` non cambiano.

La stessa regola entra nell'ADR 0018, punto 6 (la quarta voce dell'elenco), e in
`domande.md`, al punto 3 di `roundtrip`.

### 4. Che cosa non cambia

`$LWDEFAULT` resta: AutoCAD la ignora con un avviso, e a Tecnigrafo serve per
rileggere lo spessore predefinito.

## Regole che valgono qui

- Non si modificano i casi di `tests/verifica/`. Se uno fallisce, si segue
  [pacchetto.md](../../agenti/pacchetto.md), «In un pacchetto di lavoro».
- Nessun file in comune con le schede della 0.8.6, tranne `docs/verifica/domande.md`
  e `docs/DECISIONI.md`: si toccano solo le righe dette sopra.

## Test richiesti

- **Disegno nuovo:** il layer `0` ha `390 0`; l'intestazione di `DIMSTYLE` ha
  `AcDbDimStyleTable` e i record hanno ancora `AcDbDimStyleTableRecord`.
- **Layer:** creato in un disegno vuoto e in un disegno di AutoCAD, esce con
  `390 0`; un layer letto con il suo 390 lo conserva uguale, e dopo il 390 restano
  al loro posto 347 e 348. Con il 290 dopo il 370, il 390 va fra i due; in un record
  senza nome e con le sole classi, in fondo.
- **File vecchio:** un DXF con i difetti di oggi (scritto a mano nel test) si legge,
  si riscrive con i gruppi della tabella e un secondo salvataggio dà gli stessi byte.
- **`HATCH` creato dal modello:** ha 210/220/230, 71 e un 97 per contorno; riletto
  da DXF e da `.cadx` è gestito, con gli stessi contorni, motivo e punti interni.
  Con un contorno a polilinea, uno ad archi e uno con isole.
- **`HATCH` senza 71 o senza 97:** gestito. Con `97` = `2` e un solo 330: non
  gestito. Con `71` = `2`, o con un secondo 71 o 97 in fondo: non gestito. Con la
  normale verso il basso: il suo 210 non cambia. Con `39` = `7.5`: il 39 resta, anche
  fra vertici con i 42 tutti nulli o solo in parte presenti.
- **Gruppi comuni e di applicazioni:** un 71, un 97 o un 47 prima della classe
  `AcDbHatch`: non gestito. Gli stessi codici e quelli della normale in un blocco
  `102 {…}`: gestito, il blocco torna intero e la normale si aggiunge al suo posto,
  anche in un blocco del disegno e dopo una modifica dei contorni.
- **`HATCH` in un blocco:** senza quei gruppi, il file riscritto li ha, e gli altri
  gruppi sono quelli letti, carattere per carattere.
- **47:** un retino da un punto interno ce l'ha, uno da oggetti no, nel modello e in un
  blocco; senza 47 si legge e si riscrive con `1.0`; con `0.25` resta `0.25`; con due
  47, o uno fuori posto, non è gestito.
- **280:** in ogni versione dalla 2000 alla 2018, quote lette e quote nuove dei cinque
  tipi, nel modello e in un blocco: il 280 c'è solo dalla 2010 in su. Una quota letta
  da un DXF 2000 e salvata in 2018 conserva il suo.
- **`roundtrip`:** `identical` per un file senza quei gruppi, anche in un blocco, nel
  blocco di una quota e nei layer grezzi, e per un file 2000, 2004 o 2007 con il 280;
  `different` se il gruppo aggiunto o tolto ha un altro valore o un altro posto, o se
  ne compare uno non previsto.

## Fatto quando

- I test sopra ci sono e la CI è verde, con tutti i casi già uniti.
- **Prova in AutoCAD del responsabile, prima del merge**, sui DXF scritti dal ramo
  della pull request: si aprono tutti con 0 errori di `AUDIT`.
  1. Un disegno nuovo con ogni tipo che Tecnigrafo crea: `LINE`, `CIRCLE`, `ARC`,
     `LWPOLYLINE`, `ELLIPSE`, `SPLINE` per punti e per vertici, `TEXT`, `MTEXT`,
     `ATTDEF`, `INSERT` con attributi, le quote (lineare, allineata, radiale,
     diametrale, angolare), `HATCH` a motivo e pieno, con contorno a polilinea, ad
     archi e con isole; e un layer, un tipo di linea, uno stile di testo, uno
     stile di quota e un blocco nuovi.
  2. Un disegno di AutoCAD con un layer nuovo.
  3. Un `.cadx` scritto da Tecnigrafo 0.8.3, aperto e salvato in DXF.
- Se AutoCAD chiede altro, si corregge in questa pull request e la tabella si
  aggiorna.
