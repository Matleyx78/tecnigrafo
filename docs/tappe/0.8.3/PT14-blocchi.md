# [0.8.3-PT14] `io`: `DIMSTYLE`, `BLOCK_RECORD`, `BLOCK`, `ENDBLK`, ordine di blocchi ed entità

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT14]` (#…), agente codex, fascia leggera
- **Dipende da:** PT10 (registro; `dwg_order_blocks.cpp`, catena), PT11
  (`$DIMSTYLE`, lo stile corrente: punto 4), PT13 (i nomi dei layer, dei tipi di
  linea e degli stili di testo che `BLOCK` e `DIMSTYLE` portano), RT14
- **Modulo:** `io` (`io/src/dwg/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 2–4, 11 e 17; le schede [PT9](PT9-descrizione-unica.md) (la descrizione e i dati comuni) e [PT10](PT10-read-dwg.md) (il registro, gli ordini, i grezzi); in ACadSharp `DwgObjectReader.cs` (`readDimStyle`, `readBlockHeader`, `readBlock`, `readEndBlock`); in LibreDWG `dwg.spec` (`DIMSTYLE`, `BLOCK_HEADER`, `BLOCK`, `ENDBLK`); l'analisi, §§ 2.2 e 2.3 (`BLOCK` 70 e 4 in ACadSharp; `DIMSTYLE` in LibreDWG); i gemelli `dwg-blocchi`, `dwg-quote`, `dwg-xref`, `dwg-vuoto`

## File

- `io/src/dwg/dwg_blocks.hpp`, `io/src/dwg/dwg_blocks.cpp` (nuovi)
- `io/src/dwg/dwg_order_blocks.cpp` (catena con PT10)
- `io/src/dwg/dwg_common.hpp`, `io/src/dwg/dwg_io.hpp`, `io/src/dwg/dwg_io.cpp`
  e `io/src/dwg/dwg_read.cpp` (solo il punto 5: il materiale `ByLayer`)
- `tests/io/dwg_blocks_test.cpp` (nuovo); `tests/io/dwg_describe_test.cpp` e
  `tests/io/dwg_read_test.cpp` (il punto 5)
- `io/src/dwg/dwg_types.cpp` e `io/src/dwg/dwg_types.hpp` (file comuni: le righe dei tipi, in ordine alfabetico)
- `io/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)

## Cosa fare

1. Le descrizioni di `DIMSTYLE` (tutte le variabili di quota del record, con i
   nomi dove il DWG ha handle: blocchi delle frecce, tipi di linea, stile di
   testo), `BLOCK_RECORD` (nome, segnali, riferimento esterno, unità,
   esplodibile, scala, la lista delle entità, il layout), `BLOCK` ed `ENDBLK`.
2. **Ordine** (`dwg_order_blocks.cpp`): in `BLOCKS` i blocchi nell'ordine dei
   record della tabella, ognuno `BLOCK`, le sue entità nell'ordine della lista
   del suo record, `ENDBLK` (anche i blocchi dei layout non attivi,
   `*Paper_Space0`…, con le loro entità, come le `VIEWPORT` `D0` e `D8` di
   `dwg-layout-2018`); in `ENTITIES` le entità dello spazio modello
   nell'ordine della lista di `*Model_Space`, **poi** quelle dello spazio carta
   attivo nell'ordine della lista di `*Paper_Space` (con il 67 a 1, come le
   `VIEWPORT` `A4` e `AF` e la `LWPOLYLINE` `B2` di `dwg-layout-2018`), come
   nel gemello. Le entità grezze dei blocchi non hanno gruppi (PT10); quelle
   di `ENTITIES` hanno il loro posto (PT10, punto 1.5), che l'ordine dà: una
   grezza fra due entità lette resta fra loro.
3. Da guardare: il 70 dei `BLOCK` (ACadSharp lo legge 0 in 21 blocchi su 99),
   la descrizione 4 vuota; i blocchi anonimi delle quote (`*D…`), i blocchi dei
   riferimenti esterni (`dwg-xref`, con il percorso); i `DIMSTYLE` (LibreDWG ne
   sbaglia la forma) con i colori 176–178.
4. **Nessuno stile sintetico.** Se `$DIMSTYLE` manca o nomina uno stile che non
   c'è, `finishDimStyles` (`io/src/dxf_dimstyle.cpp`, regola B06 di
   [PT22 della 0.8](../0.8/PT22-stili-di-quota.md), punto 3) rende corrente
   `Standard`, e lo **crea solo se nella tabella manca**: una tabella con il solo
   `Standard` resta di un record. In un DWG la variabile la legge PT11, che la
   omette finché il suo record è grezzo: con i `DIMSTYLE` di questo pacchetto il
   nome si trova, la variabile esce e B06 non si applica più. In
   `dwg-entita-base` gli stili sono `ISO-25` (corrente) e `Annotative`, senza
   `Standard`: il DXF scritto ha quei due record e il 70 vale 2 + 2 − 2 = **2**
   (letti, più stili nel modello, meno record al loro posto); senza `$DIMSTYLE`
   B06 creerebbe anche `Standard`, e sarebbe 3. Non si cambiano né
   `finishDimStyles` né `writeRecordTable`. Se il record dello stile corrente è
   illeggibile resta la regola di [PT11](PT11-intestazione-1.md), punto 3:
   variabile omessa, avviso e B06.
5. **Il materiale `ByLayer` non va nel DXF.** Nei dati comuni di un'entità il
   DWG può dire che il materiale è quello del layer in due modi: con i segnali a
   0, oppure con i segnali a 3 e l'handle del `MATERIAL` che si chiama
   `ByLayer`. AutoCAD non scrive il 347 in nessuno dei due, mentre
   `describe(Io&, CommonEntity&)` di PT9 lo scrive nel secondo. Nelle fonti di
   RT10 il secondo modo c'è in 750 entità del 2010, `BLOCK` ed `ENDBLK`
   compresi, e nel 2018 in 66 fra `BLOCK` ed `ENDBLK` (i
   `dwg-stile-tabella-*`): sempre il `MATERIAL` `11`, `ByLayer`, e mai un 347 nel
   gemello. Senza la correzione i `BLOCK` e gli `ENDBLK` del 2010 avrebbero un
   347 in più, e i `twin` di RT14 non risponderebbero `same`.
   - La regola vale per i dati comuni di ogni entità, quindi anche per i
     pacchetti che seguono (PT15–PT19 e PT24–PT26), che non la ripetono. Un altro
     materiale con l'handle si scrive come adesso. Non cambiano il 347 del
     `LAYER` (`Global` in tutte le fonti, e nel gemello c'è) né `$CMATERIAL`.
   - Il materiale si riconosce dal **nome**, senza distinguere maiuscole e
     minuscole, non dal numero dell'handle. `MATERIAL` lo decodifica PT21, che
     viene dopo: qui si legge solo l'inizio dell'oggetto, i dati comuni e il nome
     (1), come `findSpaces` legge il nome dei record di blocco. Non entra nel
     registro e resta grezzo fino a PT21. Se il `MATERIAL` non si legge, il 347
     si scrive.
   - È solo una regola dei gruppi: segnali e handle restano nei campi e nei bit,
     e `recode` non cambia.

## Regole della tappa che valgono qui

- Una descrizione per tipo, che legge, scrive ed elenca i gruppi (ADR 0062, punto 3); i campi dal lettore di ACadSharp e da LibreDWG, incrociati e controllati sui gemelli; le letture sbagliate delle due librerie (analisi, §§ 2.2, 2.3, 7, 9.2) non si copiano.
- Il riferimento è il gemello di AutoCAD: dove le due fonti e il gemello non tornano, fa testo il gemello (DECISIONI.md, 2026-12-02).
- Provenienza e avvisi nei file (ADR 0062, punto 17).
- File comuni: `dwg_types.cpp` e `.hpp`, `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- `DIMSTYLE` `ISO-25` e uno stile con le sostituzioni di `dwg-quote`; un
  `BLOCK_RECORD` di un riferimento esterno; andata e ritorno nelle tre versioni
  e gruppi uguali al gemello.
- Lo stile corrente, su un disegno costruito, nelle tre versioni: due `DIMSTYLE`
  (`ISO-25` e `Annotative`) e `$DIMSTYLE` che punta a `ISO-25`. Il documento ha
  quei due soli stili, con `ISO-25` corrente; il DXF scritto ha il 70 della
  tabella a 2, due record e nessuno `Standard`.
- L'ordine di `BLOCKS` ed `ENTITIES` su un disegno costruito, anche con
  un'entità grezza in un blocco, una grezza fra due entità lette dello spazio
  modello, entità dello spazio carta attivo e di un altro layout.
- Il materiale, su un disegno costruito: un'entità con i segnali a 3 verso il
  `MATERIAL` `ByLayer` non ha il 347, una verso un altro materiale sì, e tutte e
  due tornano bit per bit. Il `MATERIAL` `ByLayer` ha un handle diverso da `11`.

## Fatto quando

- I casi di RT14 passano (`twin` e `recode` con `types=` sui tipi del pacchetto, nelle tre versioni); la CI è verde.
- Passa anche `dwg/tabelle` senza lo scarto transitorio `different A TABLE 70`
  (il secondo giro di RT14, qui sotto): con i `DIMSTYLE` letti e `$DIMSTYLE` di
  PT11, il DXF scritto ha il 70 del gemello.
- Lo stile sintetico è scomparso: i `twin` con `DIMSTYLE` di `dwg/stili-quota` e
  `dwg/blocchi` rispondono `same`, senza nessun `extra … DIMSTYLE`. Se resta, ci
  si ferma: non si dichiara.

## Prova a secco dei riferimenti

```text
# casi/dwg/blocchi/domande.tgq
; oracle: ezdxf
D = DWG source=dwg-blocchi-2018
T = DXF source=dwg-blocchi-2018-dxf
; cambia con #<issue di PT14>
? twin D T types=BLOCK_RECORD,BLOCK,ENDBLK,DIMSTYLE
? recode D types=BLOCK_RECORD,BLOCK,ENDBLK,DIMSTYLE
D13 = DWG source=dwg-blocchi-2013
T13 = DXF source=dwg-blocchi-2013-dxf
? twin D13 T13 types=BLOCK_RECORD,BLOCK,ENDBLK
Q = DWG source=dwg-quote-2010
R = DXF source=dwg-quote-2010-dxf
? twin Q R types=DIMSTYLE,BLOCK_RECORD,BLOCK,ENDBLK
X = DWG source=dwg-xref-2018
Y = DXF source=dwg-xref-2018-dxf
? twin X Y types=BLOCK_RECORD,BLOCK,ENDBLK
L = DWG source=dwg-layout-2018
M = DXF source=dwg-layout-2018-dxf
? twin L M types=BLOCK_RECORD,BLOCK,ENDBLK
```

Righe da controllare: `twin` `same` sui tipi del pacchetto in 2010, 2013 e
2018, anche con i blocchi dei layout di `dwg-layout`. L'ordine delle entità in
`ENTITIES` e nei blocchi lo provano i RT delle entità (`twin` con i loro tipi
controlla anche l'ordine, PT4), le `VIEWPORT` nei due posti RT26. Blocchi e
stili di quota nel modello non hanno una domanda su un disegno letto (le righe
`blocks:` e `dimension styles:` sono del rapporto della sessione, e `blocks D`
non c'è): il contenuto dei blocchi dipende anche dai tipi delle loro entità,
quindi lo prova il rapporto di `OPEN` di `dwg-blocchi` e `dwg-quote`, a tipi
finiti (RT27).

**Il secondo giro di RT14, fra PT13 e PT14.** Dopo PT13 `dwg/tabelle` dichiara
`different A TABLE 70` nei tre `twin` di `dwg-entita-base`
([PT13](PT13-tabelle.md), punto 6). Con PT14, che ha già PT11, lo scarto
scompare (punto 4) e il caso, già unito, sarebbe rosso. Per questo RT14 (#1229)
si riapre e, **dopo il merge di PT13**, una pull request di soli riferimenti:

- toglie `different A TABLE 70` dai tre `twin`, che restano con
  `different 8F LAYER 62`;
- li sposta in fondo al file, dopo un `; cambia con #1230`, e toglie il vecchio
  `; cambia con #1226`: ogni commento è un confine (ADR 0037, punto 4), e così
  tutti gli altri confronti restano controllati anche durante l'attesa;
- aggiunge `dwg/tabelle #1230` a `in-attesa/0.8.3-RT14.txt`;
- porta `Closes #1229` e `Avvia dopo il merge: #1230`.

```text
# casi/dwg/tabelle/domande.tgq, in fondo
; cambia con #1230
? twin D18 T18 types=TABLE,VPORT,LTYPE,LAYER,STYLE,UCS,APPID
? twin D13 T13 types=TABLE,VPORT,LTYPE,LAYER,STYLE,UCS,APPID
? twin D10 T10 types=TABLE,VPORT,LTYPE,LAYER,STYLE,UCS,APPID
```

- **Strumenti:** `twin`, `recode` e le definizioni `DWG` annunciate da PT33 (vere con PT4); le domande dell'oracolo su un disegno `DWG` dal gemello (PT5, strada **A**); le fonti da RT10. Tutto in «Dipende da» del RT.
- **Dipendenze:** PT14; `$DIMSTYLE`, senza cui i `twin` con `DIMSTYLE` avrebbero uno `Standard` in più, da PT11; i nomi dei layer di `BLOCK` ed `ENDBLK` e dei tipi di linea e degli stili di testo dei `DIMSTYLE` vengono dalle tabelle (PT13). Tutti e due in «Dipende da» di PT14.
- **Fonte:** i gemelli di AutoCAD di [dxf-di-prova.md](dxf-di-prova.md); i conteggi `not-in-dwg` e `dwg-only`, dove servono, dai risultati di dwg-analisi a `e8a419e` (oggetti `missing` ed `extra` di LibreDWG, che decodifica tutto).
- **Risposte condivise:** `dwg/tabelle` (RT13) **cambia**, come dice il secondo giro qui sopra. Per il resto nessuna: le domande hanno `types=` sui tipi del pacchetto, e le domande dell'oracolo su un disegno `DWG` le risponde il gemello.
- **Regole già scritte:** ADR 0018, punto 6; ADR 0045 (blocchi); ADR 0047 (stili di quota); rapporto.md per `blocks` e `dimstyles`.
