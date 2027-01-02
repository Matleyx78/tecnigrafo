# [0.8.4-PT20] `cmd`: `SAVE`, `QSAVE` e `SAVEAS` in DWG

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.4-RT20]` (#…), agente claude, fascia leggera
- **Dipende da:** PT7, PT17, RT20
- **Modulo:** `cmd` (più `edit/include/tg/edit/document_file.hpp`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punto 12; [ADR 0021](../../adr/0021-comandi-dei-file.md); `cmd/src/commands/file_commands.cpp`; la scheda [PT7](PT7-avviso-di-perdita.md)

## File

- `cmd/src/commands/file_commands.cpp`,
  `cmd/include/tg/cmd/commands/file_commands.hpp`
- `edit/include/tg/edit/document_file.hpp`, `edit/src/document_file.cpp`
- `tests/cmd/file_commands_test.cpp`, `tests/cmd/drawing_session_test.cpp`

## Cosa fare

1. **Un nome `.dwg`** si accetta in `SAVE`, `QSAVE` e `SAVEAS`, in qualunque caso di
   maiuscole. Il messaggio dei tipi diventa `only .cadx, .dwg and .dxf files are
   supported.` `saveRefusal` risponde sempre `nullopt` e `cmd` non la chiama più; la
   toglie PT22, insieme alla chiamata di `app/src/main_window.cpp`.
2. **La versione** (D9: un DWG aperto e salvato con `SAVE` o `QSAVE` resta nella versione
   letta):
   - `QSAVE` e `SAVE`, anche con un altro nome, **non la chiedono**: per un disegno il cui
     file è un DWG è quella del file; per ogni altro disegno, 2018;
   - `SAVEAS` la chiede, dopo il nome:

     ```text
     Enter DWG version [2018/2013/2010] <2018>:
     ```

     con `Invio` 2018, sempre, anche per un DWG 2010 aperto, come AutoCAD 2021.
     Per `.dxf` e `.cadx` la domanda non c'è: restano nella versione letta, 2018 per un
     disegno nuovo (F15, #1443).
3. **L'ordine delle domande:** nome, versione, sostituzione, perdita (PT7).
4. **La versione del file corrente** sta in `DocumentFile`: dopo `SAVEAS` in DWG 2010 di
   un disegno nato da un DXF, `QSAVE` scrive il 2010.
5. **Gli errori di `io`** escono con `Cannot save <nome>: <motivo>`, il disegno resta
   modificato e il file di prima non si tocca. Finché PT19, PT21 e PT24 non sono uniti
   molti salvataggi rispondono così: i test non fissano quei messaggi.
6. Senza estensione il nome resta `.cadx`: il formato dei disegni nuovi è
   un'impostazione della finestra (PT22).

## Regole della tappa che valgono qui

- Messaggi in inglese. La domanda della versione non contiene `Yes` (vedi PT7,
  punto 3).

## Test richiesti

- `SAVEAS`: le tre versioni, `Invio`, `Esc`, un valore non valido.
- `QSAVE`, e `SAVE` con un altro nome, di un DWG 2010 e 2013: nessuna domanda, stessa
  versione; `SAVE` in DWG di un `.cadx`: chiede a `writeDwg` il 2018.
- L'ordine delle quattro domande in un solo salvataggio.
- `SAVE` con un altro nome non cambia il file corrente; `SAVEAS` sì, con la versione.
- Un `writeDwg` che fallisce: messaggio, disegno modificato, file intatto.
- `NEW` e `OPEN` con «Save changes?» su un DWG.

## Fatto quando

- I casi di RT20 passano: un DWG aperto, salvato e riaperto dà lo stesso rapporto.

## Prova a secco dei riferimenti

```text
# script.tgs
OPEN
dwg-simbolo-2013.dwg
SAVE
uscita.dwg
OPEN
uscita.dwg
!report
SAVEAS
uscita.dwg
2013
Yes
!report
```

- **Strumenti:** direttive di `main`; il DWG nella cartella del caso.
- **Dipendenze:** un disegno modificato si scrive da PT19 e in un'altra versione da PT24:
  i casi di RT20 salvano DWG non modificati nella versione letta, e a `SAVEAS` rispondono
  con quella (`Invio` sarebbe il 2018). RT20 aspetta PT7, perché corregge un caso che RT7
  ha già corretto.
- **Risposte condivise:** `salvataggio/saveas-estensioni` (il rifiuto `only .cadx and .dxf files
  are supported.` di `progetto.dwg`) e `apertura/open-dwg` (il rifiuto di D1 su un nome
  `.dwg`): RT20 li corregge con `; cambia con #<PT20>`.
- **Regole già scritte:** ADR 0021, punti 2 e 4.
- **Confine:** il commento `; cambia con #<PT20>` (ADR 0037, punto 5) sta prima della riga
  `SAVE`: fino a questo pacchetto il programma rifiuta quel salvataggio.
