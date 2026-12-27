# [0.8.3-PT13] `io`: tabelle e loro oggetti di controllo

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT13]` (#…), agente codex, fascia leggera
- **Dipende da:** PT10 (registro; `dwg_order_tables.cpp`, catena), RT13
- **Modulo:** `io` (`io/src/dwg/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 2–4, 11 e 17; le schede [PT9](PT9-descrizione-unica.md) (la descrizione e i dati comuni) e [PT10](PT10-read-dwg.md) (il registro, gli ordini, i grezzi); in ACadSharp `4ef6c6a` `DwgObjectReader.cs` (`readLayer`, `readLType`, `readTextStyle`, `readUCS`, `readAppId`, `readVPort`, i `readDocumentTable` degli oggetti di controllo); in LibreDWG 0.15 `src/dwg.spec` (`LAYER`, `LTYPE`, `STYLE`, `UCS`, `APPID`, `VPORT`, `*_CONTROL`); l'analisi, § 2.3 (le letture sbagliate di LibreDWG su `LAYER`, `VPORT`, `LTYPE`); i gemelli `dwg-entita-base`, `dwg-testi`, `dwg-solid`, `dwg-xref`; [dxf-di-prova.md](dxf-di-prova.md)

## File

- `io/src/dwg/dwg_tables.hpp`, `io/src/dwg/dwg_tables.cpp` (nuovi)
- `io/src/dwg/dwg_order_tables.cpp` (catena con PT10)
- `tests/io/dwg_tables_test.cpp` (nuovo)
- `io/src/dwg/dwg_types.cpp` e `io/src/dwg/dwg_types.hpp` (file comuni: le righe dei tipi, in ordine alfabetico)
- `io/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)

## Cosa fare

1. Le descrizioni di `VPORT`, `LTYPE`, `LAYER`, `STYLE`, `UCS`, `APPID` e
   degli **oggetti di controllo** delle nove tabelle (nome DXF `TABLE`, con il
   gruppo 2 del nome della tabella e il 70 dei record), compresi quelli di
   `VIEW`, `DIMSTYLE` e `BLOCK_RECORD`; i record `VIEW` restano grezzi (non sono
   nella D4). I dati comuni dei record (nome, segnali, riferimento esterno) da
   PT9.
2. **Ordine** (`dwg_order_tables.cpp`): le tabelle nell'ordine fisso del DXF di
   AutoCAD (`VPORT`, `LTYPE`, `LAYER`, `STYLE`, `VIEW`, `UCS`, `APPID`,
   `DIMSTYLE`, `BLOCK_RECORD`), ognuna con il suo oggetto di controllo e i
   record nell'ordine della sua lista di handle.
3. Da guardare in particolare: il colore vero dei `LAYER` (62 e 420; LibreDWG
   scrive 256); lo stile di stampa e il materiale del `LAYER` (390, 347); il
   63 del `VPORT` (250, non 256); il bit 48 dei tipi di linea dipendenti da un
   riferimento esterno (`dwg-xref`); i tipi di linea con testi o forme; gli
   stili con big font (`dwg-testi`); il record `UCS` di `dwg-solid`; le
   impostazioni di griglia, snap e icona dell'UCS del `*ACTIVE`.
4. **Il 70 degli oggetti di controllo** è il numero letto dal DWG, salvo che
   per `VIEW` ([DECISIONI.md](../../DECISIONI.md), 2026-12-27, «DWG, il 70
   della tabella `VIEW`»):
   - se il numero di `VIEW` è positivo e la sua lista è **tutta nulla**, il
     gruppo 70 è quel numero **meno uno**: 6, 4 e 2 nei bit di
     `dwg-entita-base` 2018, 2013 e 2010 danno 5, 3 e 1;
   - in ogni altro caso (numero 0, o almeno un handle non nullo) il gruppo è il
     numero letto;
   - cambia solo il gruppo: numero, lista e bit restano quelli letti, e
     `recode` risponde `same`.

   La regola viene dai file: nelle 76 coppie della tappa la lista è sempre
   tutta nulla e il gemello scrive uno in meno (6 → 5 in 23 coppie, 4 → 3 in
   21, 2 → 1 in 32; i DWG letti con LibreDWG 0.15). **Limite:** nessuna coppia
   ha una vista vera, quindi per una lista con un handle non nullo non c'è una
   prova.
5. **L'indice di un colore vero che nei bit non c'è** (indice grezzo 0):
   - `LAYER`, gruppo 62: il più vicino al 420 (ADR 0024, punti 2 e 4), anche
     quando AutoCAD ne scrive un altro. Per `173,41,67` (`8F` di
     `dwg-entita-base`) esce 13, il gemello ha 15, e i riferimenti dichiarano
     `different 8F LAYER 62`. Il 420 è quello del gemello, e il colore si legge
     da lì;
   - `VPORT`, gruppo 63: **250** quando il 421 è 3355443 (`51,51,51`), come in
     tutti i gemelli, senza nessuna differenza dichiarata. Il più vicino
     dell'ADR 0024, che riguarda entità e layer, sarebbe 27. Per un altro RGB,
     che nessun gemello ha, il più vicino.
6. **`DIMSTYLE`.** L'oggetto di controllo è di questo pacchetto e i suoi
   gruppi hanno il 70 del gemello (2 in `dwg-entita-base`). Nel DXF **scritto**
   il numero è sbagliato fino a PT14: i record sono ancora grezzi, il modello
   ha solo il suo stile `Standard` e `writeRecordTable`
   (`io/src/dxf_tables.cpp`) lo aggiunge al numero letto (2 + 1 = 3). RT13
   dichiara lo scarto **transitorio** `different A TABLE 70`; lo toglie RT14 al
   secondo giro. Il 2 torna con i record di PT14 **e** con `$DIMSTYLE`, che
   legge PT11: senza, `Standard` nascerebbe ancora
   ([PT14](PT14-blocchi.md), punto 4). La causa è letta nel codice: prima di
   togliere il caso dall'attesa si guarda il valore scritto, e la pull request
   lo riporta. Se la causa è un'altra, ci si ferma.

## Regole della tappa che valgono qui

- Una descrizione per tipo, che legge, scrive ed elenca i gruppi (ADR 0062, punto 3); i campi dal lettore di ACadSharp e da LibreDWG, incrociati e controllati sui gemelli; le letture sbagliate delle due librerie (analisi, §§ 2.2, 2.3, 7, 9.2) non si copiano.
- Il riferimento è il gemello di AutoCAD: dove le due fonti e il gemello non tornano, fa testo il gemello (DECISIONI.md, 2026-12-02).
- Provenienza e avvisi nei file (ADR 0062, punto 17).
- Il `VIEW` resta grezzo (D4, ADR 0062, punto 11).
- File comuni: `dwg_types.cpp` e `.hpp`, `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- Per ogni tipo, un oggetto con i valori di un gemello (per esempio il `LAYER`
  con colore vero di `dwg-entita-base-2018-dxf`): `BitOut` e `BitIn` nelle tre
  versioni, e `GroupsOut` uguale ai gruppi del gemello, salvo il 62 del punto 5
  (13 e non 15, con 420 = 11348291).
- `VPORT` con 421 = 3355443 e indice grezzo 0: 63 = 250; con un altro RGB,
  l'indice più vicino; con un indice grezzo da 1 a 255, quell'indice.
- Il 70 di `VIEW`, con andata e ritorno esatta dei bit: 6, 4 e 2 posti tutti
  nulli danno 5, 3 e 1; un posto nullo dà 0; numero 0, 0; tre posti con un solo
  handle non nullo, 3.
- Il 70 del controllo di `DIMSTYLE` nei gruppi della descrizione: 2 con due
  record, nelle tre versioni.
- L'ordine delle tabelle e dei record su un disegno costruito.

## Fatto quando

- I casi di RT13 passano (`twin` e `recode` con `types=` sui tipi del pacchetto, nelle tre versioni); la CI è verde.
- La descrizione della pull request ha, oltre a `Closes`, la riga
  `Avvia dopo il merge: #1229`: il secondo giro di RT14 parte da lì, e PT14 lo
  aspetta ([PT14](PT14-blocchi.md)).

## Prova a secco dei riferimenti

```text
# casi/dwg/tabelle/domande.tgq
; oracle: ezdxf
D = DWG source=dwg-entita-base-2018
T = DXF source=dwg-entita-base-2018-dxf
; cambia con #<issue di PT13>
? twin D T types=TABLE,VPORT,LTYPE,LAYER,STYLE,UCS,APPID
? recode D types=TABLE,VPORT,LTYPE,LAYER,STYLE,UCS,APPID
? layers D
? linetypes D
D10 = DWG source=dwg-entita-base-2010
T10 = DXF source=dwg-entita-base-2010-dxf
? twin D10 T10 types=TABLE,VPORT,LTYPE,LAYER,STYLE,UCS,APPID
S = DWG source=dwg-testi-2013
U = DXF source=dwg-testi-2013-dxf
? twin S U types=STYLE
X = DWG source=dwg-xref-2018
Y = DXF source=dwg-xref-2018-dxf
? twin X Y types=LTYPE,LAYER
V = DWG source=dwg-solid-2018
W = DXF source=dwg-solid-2018-dxf
? twin V W types=UCS,VPORT
? grid V
```

Righe da controllare: `twin` uguale (`same`) sui tipi del pacchetto in
2010, 2013 e 2018 (con l'ordine delle tabelle e dei record), salvo i tre di
`dwg-entita-base`, che rispondono `different 8F LAYER 62; different A TABLE 70`
(punti 5 e 6; nessuna voce per `6 TABLE 70` né per `57 VPORT 63`); `recode`
`same`;
`layers`, `linetypes` e `grid` dall'oracolo (il gemello), che provano anche il
passaggio nel modello (ADR 0023, ADR 0055). Gli stili di testo nel modello non
hanno una domanda su un disegno letto (le righe `text styles:` sono del
rapporto della sessione): li prova il rapporto di `OPEN` di `dwg-testi`
(RT27); qui `twin` con `STYLE`.

- **Strumenti:** `twin`, `recode` e le definizioni `DWG` annunciate da PT33 (vere con PT4); le domande dell'oracolo su un disegno `DWG` dal gemello (PT5, strada **A**); le fonti da RT10. Tutto in «Dipende da» del RT.
- **Dipendenze:** PT13; i nomi dei tipi di linea e degli stili nei record vengono da qui. Nessun comando.
- **Fonte:** i gemelli di AutoCAD di [dxf-di-prova.md](dxf-di-prova.md); i conteggi `not-in-dwg` e `dwg-only`, dove servono, dai risultati di dwg-analisi a `e8a419e` (oggetti `missing` ed `extra` di LibreDWG, che decodifica tutto).
- **Risposte condivise:** nessuna: le domande hanno `types=` sui tipi del pacchetto, e le domande dell'oracolo su un disegno `DWG` le risponde il gemello.
- **Regole già scritte:** ADR 0018, punto 6; ADR 0024, punti 2 e 4 (il 62 dei `LAYER`); ADR 0062, punto 11 (`VIEW` grezzo); rapporto.md per `layers`, `linetypes`, `styles` e `grid`.
