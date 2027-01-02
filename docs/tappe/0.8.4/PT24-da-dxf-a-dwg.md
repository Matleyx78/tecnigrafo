# [0.8.4-PT24] `io`: da DXF, `.cadx` o un'altra versione a DWG

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** impegnativa
- **Agente:** claude
- **Modello e impegno:** forte; impegno alto
- **Riferimenti:** issue `[0.8.4-RT24]` (#…), agente codex, fascia forte
- **Dipende da:** PT6, PT7, PT21, RT24
- **Modulo:** `io` (più le domande `losses` e `roundtrip` in `script` e
  l'avviso di perdita in `cmd`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 4, 9, 10, 12 e 14; analisi della #1082, §§ 8 e 9.4; le schede [PT6](PT6-oggetti-del-disegno-nuovo.md), [PT16](PT16-gruppi-intestazione-e-tabelle.md) e [PT21](PT21-nuovi-e-cancellati.md); dwg-analisi, `risultati/autocad-sonde-0.8.4-2/esiti.md`, parte B

## File

- `io/src/dwg/dwg_write_convert.cpp`, `io/src/dwg/dwg_write.hpp`,
  `io/src/dwg/dwg_write.cpp`
- `io/src/dwg/dwg_losses.cpp`, `io/include/tg/io/dwg.hpp`
- `script/src/file_questions.cpp`, `cmd/src/commands/file_commands.cpp`
- `tests/io/dwg_write_convert_test.cpp`, `tests/io/dwg_losses_test.cpp`,
  `tests/script/file_test.cpp`, `tests/cmd/file_commands_test.cpp`
- `tests/verifica/sigillo/elenco.json` (i disegni della terza seduta)

## Cosa fare

1. **Il percorso:** i gruppi del documento (PT17, punto 2), completati con
   `completeDrawing` (PT6), poi ogni oggetto dai gruppi nella versione chiesta, con gli
   elenchi di PT21. Vale per un disegno nuovo, un DXF, un `.cadx` e un DWG di un'altra
   versione.
2. **Da un DWG di un'altra versione** i campi solo-DWG vengono dai bit originali
   (decodificati nella loro versione, `update` ed
   `encode` con quella chiesta, PT5, punto 6); i grezzi non si scrivono.
3. **Gli oggetti che non passano** si omettono con i loro riferimenti, come un oggetto
   cancellato: i grezzi, e da un DXF ogni tipo senza `fromGroups` (`ACAD_TABLE`,
   `3DSOLID`, i proxy…). `saveLosses` li conta tutti, prima di scrivere. Ci
   mette anche, in `basicTableStyles`, il nome di ogni `TABLESTYLE` con un `CELLSTYLEMAP`
   che `readableCellStyles` (PT16) rifiuta. L'assenza del `CELLSTYLEMAP` da sola
   non è una perdita. Uno stile non modificato di un DWG nella sua versione
   conserva i bit e non conta come perdita.
   - Da DXF o `.cadx` a DWG 2010, 2013 o 2018, i gruppi 280 (titolo
     soppresso) e 281 (intestazione soppressa) della sottoclasse
     `AcDbTableStyle` si perdono. Se almeno uno dei due vale 1,
     `saveLosses` aggiunge il nome dello stile a `basicTableStyles` anche
     con un `CELLSTYLEMAP` leggibile o assente. Il nome compare una sola
     volta anche se entrambi valgono 1 o se la mappa è illeggibile.
   - Gli stili di cella della mappa leggibile si conservano. Con mappa
     assente o illeggibile, gli stili di cella si ricavano dai vecchi codici
     come in PT16. Si usa il messaggio per gli stili in forma ridotta e la
     scelta `[Save/Cancel]` di [PT7](PT7-avviso-di-perdita.md).
   - `losses` riporta la voce `basic TABLESTYLE "<nome>"` in ordine di
     nome. Per questa perdita, `roundtrip` esclude dal confronto la
     soppressione dichiarata e riporta la stessa voce dopo `; lost `.
     Gli stili di cella della mappa leggibile restano nel confronto.
     [Catalogo delle domande](../../verifica/domande.md#file).
4. **Gli oggetti solo del DXF:** `CELLSTYLEMAP` entra in `TABLESTYLE` (PT16); gli oggetti
   di round-trip dei DXF 2010 e 2013 (`ACAD_ROUNDTRIP_*`) si tolgono con le loro voci.
   Non sono una perdita: AutoCAD li ricava da sé, e `saveLosses` non li conta.
   `TABLECONTENT` e `TABLEGEOMETRY` seguono la loro `ACAD_TABLE`.
5. **L'intestazione** con `newHeader` (PT16), le sezioni fisse con `fixedSections` (PT4), i
   metadati del contenitore come dice PT16, punto 4. **Le classi** sono quelle degli oggetti scritti, con le versioni di AutoCAD per la
   versione del file.
6. **Handle, in quest'ordine:** il seme parte da uno più del maggiore fra `$HANDSEED` e
   gli handle del documento; prima ne prende uno ogni oggetto che non ce l'ha o lo ha
   doppio (il primo nell'ordine del file tiene il suo); poi, dallo stesso `NewHandles`,
   gli oggetti di `completeDrawing`.
7. **Identificativi** `$FINGERPRINTGUID` e `$VERSIONGUID`: si conservano se ci sono,
   altrimenti si calcolano dai byte degli oggetti scritti, così lo stesso disegno dà gli
   stessi byte.
8. **Le condizioni dell'analisi** (§§ 8.6 e 9.4) sono i casi da provare uno per uno:
   nessun riferimento a un handle che manca; `TABLESTYLE` dagli stili di cella;
   `VISUALSTYLE` del 2010; `LEADER` con la sua annotazione; `PFACE` con i tipi giusti;
   spline con dati coerenti.
9. **Testi in forma semplice** (#1411). Da DXF, `.cadx` o DWG 2018 a DWG
   2010 o 2013 si applica il punto 10 dell'ADR 0062.
   - Un `MTEXT` a colonne si scrive come un solo `MTEXT` senza colonne,
     con tutto il valore dei gruppi 3 e 1, lo stesso punto d'inserimento e
     la stessa altezza. Il gruppo 41 è la larghezza totale, spazi fra le
     colonne compresi. Il gruppo 46 vale 0.
   - Un `ATTRIB` o `ATTDEF` su più righe si scrive su una riga, con lo
     stesso nome, posizione, altezza e allineamento. Come valore si usa il
     testo semplice del testo multiriga incorporato, unendo i paragrafi
     con uno spazio. [ADR 0046, punto 2](../../adr/0046-stili-di-testo-e-testo-multiriga.md#2-testo-multiriga).
   - `saveLosses` conta i testi ridotti per nome DXF in
     `SaveLosses::basicTexts`, una mappa da nome DXF a conteggio.
     Anche un elenco con soli `basicTexts` produce l'avviso. Il messaggio
     sui testi segue quello eventuale sugli stili di tabella. Riporta il
     totale e i conteggi per tipo in ordine alfabetico. Al singolare, per
     esempio, `1 text will be saved in its basic form: MTEXT 1.`
     Al plurale, per esempio,
     `3 texts will be saved in their basic form: ATTDEF 1, ATTRIB 2.`
     La scelta resta `Save anyway? [Save/Cancel] <Cancel>:`.
     [PT7](PT7-avviso-di-perdita.md).
   - `losses` elenca i testi in forma semplice dopo le voci
     `basic TABLESTYLE`. `roundtrip` esclude dal confronto quei testi e
     gli `INSERT` che possiedono un `ATTRIB` ridotto, con tutti i loro
     `ATTRIB`, compresi quelli su una riga. Riporta le perdite come in
     `losses`. [Catalogo delle domande](../../verifica/domande.md#file).

## Regole della tappa che valgono qui

- Dopo questo pacchetto c'è la **terza seduta con AutoCAD** (piano, sezione 7): la pull
  request aggiunge i disegni a `tests/verifica/sigillo/elenco.json`, senza hash.
- F14 (#1401) resta: i DXF si scrivono come prima, senza il completamento.

## Test richiesti

- Ogni DXF di prova 2018 della cartella `dwg/` scritto nelle tre versioni e riletto: lo
  stesso rapporto, tolte le perdite dichiarate.
- Un disegno nuovo con ogni tipo che Tecnigrafo crea; un `.cadx`.
- 2018 → 2010 e 2010 → 2018 di `dwg-quote`, `dwg-testi`, `dwg-spline` e `dwg-layout`.
- In DWG 2010 e 2013, da `dwg-testi-2018`: `losses` risponde
  `basic MTEXT 1` e `roundtrip` risponde `identical; lost basic MTEXT 1`.
  `SAVEAS` mostra l'avviso al singolare. Dopo *Save* si riapre il file e
  si verifica che `B7` sia un solo `MTEXT` con tutto il testo originale,
  lo stesso punto e la stessa altezza, e i gruppi 41 = 112.6 e 46 = 0.
- Nelle stesse due versioni, da `dwg-blocchi-2018`: `losses` risponde
  `basic ATTDEF 1; basic ATTRIB 2` e `roundtrip` risponde
  `identical; lost basic ATTDEF 1; basic ATTRIB 2`. `SAVEAS` mostra
  l'avviso al plurale. Dopo *Save* si riapre il file e si verifica che
  `E1` mantenga il nome `DESCRIZIONE` e valga `panel 3 left row B`.
  Nei test di conversione si controllano anche la posizione, l'altezza e
  l'allineamento conservati degli attributi, compreso l'`ATTDEF` del
  blocco. Con *Cancel* il salvataggio si annulla come in PT7.
- I testi con la stessa struttura da DXF e `.cadx` danno le stesse
  riduzioni in DWG 2010 e 2013. In DWG 2018 si conserva la struttura
  e i testi non figurano tra le perdite.
- Un DXF 2000 e uno di un altro programma, senza dizionari né classi.
- In DWG 2010, 2013 e 2018, da `dwg-stile-tabella-senza-titolo-2018-dxf`
  o `dwg-stile-tabella-senza-intestazione-2018-dxf`, `losses` risponde
  `basic TABLESTYLE "PROVA"` e `roundtrip` risponde
  `identical; lost basic TABLESTYLE "PROVA"`. Si conservano gli stili
  di cella della mappa leggibile. `SAVEAS` mostra
  `1 table style will be saved in its basic form: PROVA.` prima di
  `Save anyway? [Save/Cancel] <Cancel>:`. Per
  `dwg-stile-tabella-base-2018-dxf`, `losses` risponde `none`.
- Una `TABLESTYLE` con entrambe le soppressioni in un DXF e in un
  `.cadx`. Con mappa leggibile, assente o illeggibile, lo stile compare
  una sola volta nella perdita. Con mappa leggibile si conservano gli
  stili di cella della mappa. Con mappa assente o illeggibile si usano i
  vecchi codici.
- Un DXF con un `CELLSTYLEMAP` rovinato: la perdita con il nome dello stile, e il DWG con
  gli stili di cella ricavati dai codici vecchi.
- Un DXF con handle doppi, con un `INSERT` di un blocco che manca, con un layer che manca:
  un errore o un file valido, mai un file rotto.

## Fatto quando

- I casi di RT24 passano.
- LibreDWG legge i file senza errori nuovi.
- Nessun DWG scritto contiene `Autodesk` o `TrustedDWG`.

## Prova a secco dei riferimenti

```text
# domande.tgq
D = DXF source=dwg-quote-2018-dxf
W = DWG source=dwg-testi-2018
A = DXF source=dwg-acis-2018-dxf
C = DXF file=stile-rovinato.dxf
B = DWG source=dwg-blocchi-2018
T = DXF source=dwg-stile-tabella-senza-titolo-2018-dxf
H = DXF source=dwg-stile-tabella-senza-intestazione-2018-dxf
S = DXF source=dwg-stile-tabella-base-2018-dxf
; cambia con #1434
? roundtrip D as=dwg2010 -> …
? losses W as=dwg2013 -> basic MTEXT 1
? roundtrip W as=dwg2013 -> identical; lost basic MTEXT 1
? losses B as=dwg2010 -> basic ATTDEF 1; basic ATTRIB 2
? roundtrip B as=dwg2010 -> identical; lost basic ATTDEF 1; basic ATTRIB 2
? losses A as=dwg2018 -> …
? losses C as=dwg2018 -> …
? roundtrip A as=dwg2018 -> …
? losses T as=dwg2010 -> basic TABLESTYLE "PROVA"
? roundtrip T as=dwg2010 -> identical; lost basic TABLESTYLE "PROVA"
? losses H as=dwg2018 -> basic TABLESTYLE "PROVA"
? roundtrip H as=dwg2018 -> identical; lost basic TABLESTYLE "PROVA"
? losses S as=dwg2013 -> none
```

- **Strumenti:** domande annunciate da PT2. `stile-rovinato.dxf` è un DXF scritto a mano da
  chi fa i riferimenti: una `TABLESTYLE` completa di codici vecchi, con un `CELLSTYLEMAP` a
  cui manca un `GRIDFORMAT`.
- **Confine:** `; cambia con #1434` prima della prima domanda. `losses` risponde
  da PT7 e `roundtrip` da PT17, mentre le nuove risposte arrivano con PT24.
  Nei casi con `SAVEAS` il confine è il primo salvataggio che usa la
  conversione di PT24.
- **Dipendenze:** le domande non usano comandi. RT24 usa il `SAVEAS` di PT20
  per un caso che riapre i file salvati e controlla entrambi i testi, `B7` ed
  `E1`.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** la definizione di "identico" fra versioni in `domande.md`; le
  differenze vere fra 2010, 2013 e 2018 sono quelle dichiarate nei cinque casi
  `versions` della 0.8.3 (`gemelli-dwg-blocchi`, `gemelli-dwg-testi`,
  `gemelli-dwg-spline`). Per i testi ridotti vale l'eccezione del punto 9.
