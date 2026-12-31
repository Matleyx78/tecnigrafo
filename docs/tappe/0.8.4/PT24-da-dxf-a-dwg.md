# [0.8.4-PT24] `io`: da DXF, `.cadx` o un'altra versione a DWG

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** impegnativa
- **Agente:** claude
- **Modello e impegno:** forte; impegno alto
- **Riferimenti:** issue `[0.8.4-RT24]` (#…), agente codex, fascia forte
- **Dipende da:** PT6, PT7, PT21, RT24
- **Modulo:** `io`
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 4, 9, 10, 12 e 14; analisi della #1082, §§ 8 e 9.4; le schede [PT6](PT6-oggetti-del-disegno-nuovo.md), [PT16](PT16-gruppi-intestazione-e-tabelle.md) e [PT21](PT21-nuovi-e-cancellati.md); dwg-analisi, `risultati/autocad-sonde-0.8.4-2/esiti.md`, parte B

## File

- `io/src/dwg/dwg_write_convert.cpp`, `io/src/dwg/dwg_write.hpp`,
  `io/src/dwg/dwg_write.cpp`
- `io/src/dwg/dwg_losses.cpp`
- `tests/verifica/sigillo/elenco.json` (i disegni della terza seduta)

- `tests/io/dwg_write_convert_test.cpp`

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
   che `readableCellStyles` (PT16) rifiuta. Un `CELLSTYLEMAP` assente non è una perdita, e
   nemmeno lo è uno stile non modificato di un DWG nella sua versione, che tiene i bit.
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

## Regole della tappa che valgono qui

- Dopo questo pacchetto c'è la **terza seduta con AutoCAD** (piano, sezione 7): la pull
  request aggiunge i disegni a `tests/verifica/sigillo/elenco.json`, senza hash.
- F14 (#1401) resta: i DXF si scrivono come prima, senza il completamento.

## Test richiesti

- Ogni DXF di prova 2018 della cartella `dwg/` scritto nelle tre versioni e riletto: lo
  stesso rapporto, tolte le perdite dichiarate.
- Un disegno nuovo con ogni tipo che Tecnigrafo crea; un `.cadx`.
- 2018 → 2010 e 2010 → 2018 di `dwg-quote`, `dwg-testi`, `dwg-spline` e `dwg-layout`.
- Un DXF 2000 e uno di un altro programma, senza dizionari né classi.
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
; cambia con #<PT24>
? roundtrip D as=dwg2010 -> …
? roundtrip W as=dwg2013 -> …
? losses A as=dwg2018 -> …
? losses C as=dwg2018 -> …
? roundtrip A as=dwg2018 -> …
```

- **Strumenti:** domande annunciate da PT2. `stile-rovinato.dxf` è un DXF scritto a mano da
  chi fa i riferimenti: una `TABLESTYLE` completa di codici vecchi, con un `CELLSTYLEMAP` a
  cui manca un `GRIDFORMAT`.
- **Confine:** `; cambia con #<PT24>` prima della prima domanda: `losses` risponde da PT7 e
  `roundtrip` da PT17, che però non sa ancora convertire.
- **Dipendenze:** nessun comando; un caso con `SAVEAS` usa PT20, già unito.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** la definizione di "identico" fra versioni in `domande.md`; le
  differenze vere fra 2010, 2013 e 2018 sono quelle dichiarate nei cinque casi
  `versions` della 0.8.3 (`gemelli-dwg-blocchi`, `gemelli-dwg-testi`,
  `gemelli-dwg-spline`).
