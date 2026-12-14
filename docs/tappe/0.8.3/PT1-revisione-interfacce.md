# [0.8.3-PT1] Revisione delle interfacce: i bit nel documento, la descrizione unica, `readDwg`, le domande dei DWG, `OPEN` e `-INSERT`

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** impegnativa
- **Agente:** codex
- **Modello e impegno:** forte; impegno alto
- **Riferimenti:** non servono: è una revisione di documenti; verbale nella
  issue
- **Dipende da:** —
- **Modulo:** nessuno: il lavoro sta nella issue, non in una pull request
- **Da leggere:** la lista di controllo di
  [CONTRATTI.md di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/CONTRATTI.md),
  punti 1–11; l'[ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md) per
  intero; [ADR 0018](../../adr/0018-conservazione-dati-non-gestiti.md), punti
  1–4 e 6; [ADR 0017](../../adr/0017-modulo-io-e-dxf.md), punti 5–7;
  [ADR 0045](../../adr/0045-blocchi-e-attributi.md), punto 7; le schede qui
  sotto e il codice che toccano; [dxf-di-prova.md](dxf-di-prova.md)

## Perché

Le schede qui sotto aggiungono un tipo a `core` (i bit del DWG nel documento),
l'interfaccia pubblica `tg/io/dwg.hpp`, l'interfaccia interna su cui si
scrivono tutti i tipi del DWG (la descrizione unica, che servirà anche alla
0.8.4) e le domande nuove del sistema di verifica. Prima che partano si
controllano con la lista ([tappe/0000-modello.md](../0000-modello.md), sezione
6; la revisione vale anche fuori da `core`, [DECISIONI.md](../../DECISIONI.md),
2026-11-07). Chi le ha scritte ha già passato la lista sul codice che chiamano
(la pull request del piano lo dice scheda per scheda); questa revisione parte da
lì e porta al responsabile solo i buchi veri.

## Che cosa si rivede

| Scheda | Interfacce nuove | Come usa le altre |
|---|---|---|
| [PT3](PT3-bit-nel-documento.md) | `core::DwgObject`, `core::DwgSection`, `core::DwgSource`, `RawDrawing::dwg`; `io::readDwg`, `io::looksLikeDwg`, `io::recodeDwg`, `ReadReport::raw`; le entità grezze senza gruppi | `Document::insertRaw`, `appendEntities` di `dxf_write.cpp` |
| [PT9](PT9-descrizione-unica.md) | la descrizione unica (i tre adattatori, i campi, l'ordine dei gruppi, i valori calcolati), i dati comuni di oggetti ed entità | il flusso di bit di PT6, la cornice di PT8 |
| [PT10](PT10-read-dwg.md) | `readDwg`, il registro dei tipi, l'ordine delle sezioni, gli oggetti solo del DXF, i grezzi al loro posto e la loro appartenenza, `recodeDwg`; `readDwgFull` e `DwgRead` (interni a `io`, per PT28 e PT30) | `readDrawing` (con il parametro interno del posto delle grezze) e `GroupFile` di `io`, PT8, PT9 |
| [PT4](PT4-domande-dwg.md) | le definizioni `DWG` e le domande `twin` (con gli esiti disgiunti), `versions` (sui documenti, nella forma del rapporto), `recode`, `raw`; `open-error` sui DWG | `askAboutDrawing`, `FileDrawing`, `readGroups`, `writeDxf`, le righe del rapporto di `report.cpp` |
| [PT27](PT27-open.md) | `OPEN` di un `.dwg`, il rapporto dei grezzi, il salvataggio rifiutato (D1), `cmd::saveRefusal` | `NewCommand::open`, i comandi di salvataggio |
| [PT28](PT28-insert-dwg.md) | `importBlock` da un DWG, `BlockImport::leftOut` e `unknownOwner`, lo stadio della domanda della D2 e della D2b | `importBlock` (la rinumerazione nell'ordine del file), `readDwgFull`, `insert_command.hpp` e `.cpp` |
| [PT29](PT29-app-mcp.md) | `DocumentType::openExtensions`; il rifiuto del Salva con nome prima della finestra | `chooseFile`, la ricerca del tipo per estensione, `saveDocumentAs`, `cmd::saveRefusal` |

## Come

Ogni punto della lista, per ogni tipo e funzione e per ogni passaggio da una
all'altra. Insisti su:

- dove vivono i bit di un oggetto e chi li tocca: che `core` li conservi senza
  interpretarli, che non entrino nell'annullamento, e che la 0.8.4 possa dire
  da lì se un oggetto è modificato (ADR 0062, punto 8);
- le entità grezze senza gruppi: chi le vede (`unhandled`, rapporto di `OPEN`,
  `writeDxf`, `importBlock`, la selezione, `EXPLODE`) e che nessuno le scriva
  o le perda in silenzio (ADR 0006, punto 2);
- la descrizione unica: che lettura, scrittura ed elenco dei gruppi siano
  davvero la stessa funzione, e dove i gruppi del DXF hanno un ordine o un
  valore che i bit non danno (punti 3 e 4 dell'ADR);
- le regole di confronto di `twin` e `versions` (round-trip, oggetti solo del
  DXF, riferimenti esclusi, `$HANDSEED`, `$LASTSAVEDBY`, N1 e N2): che dicano
  `same` solo quando il nostro DXF è quello di AutoCAD;
- che cosa arriva al chiamante (punto 11): un handle nuovo dato a un oggetto
  solo del DXF, un valore calcolato passato avanti come se fosse letto.

Il verbale va nella issue, con un elenco per scheda. I buchi li decide il
responsabile in [DECISIONI.md](../../DECISIONI.md), e una pull request li
applica alle schede e chiude la issue (tappe/0000-modello.md, sezione 6).

## Fatto quando

- Il verbale è nella issue e ogni scheda della tabella ha il suo elenco, anche
  vuoto.
