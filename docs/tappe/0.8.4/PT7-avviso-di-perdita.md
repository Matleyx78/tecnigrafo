# [0.8.4-PT7] `cmd`: l'avviso di perdita da DWG a DXF e `.cadx`

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.4-RT7]` (#…), agente codex, fascia leggera
- **Dipende da:** PT1, RT7, #1443 (F15: il DXF e il `.cadx` di un DWG restano nella versione letta)
- **Modulo:** `cmd` (più `io/src/dwg/dwg_losses.cpp`, la domanda `losses` in `script` e `edit/include/tg/edit/document_file.hpp`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punto 10; [ADR 0006](../../adr/0006-modello-dati-dwg-e-formato-cadx.md), punto 2; [ADR 0021](../../adr/0021-comandi-dei-file.md); `cmd/src/commands/file_commands.cpp` (`SaveCommand`); `core/include/tg/core/dwg_source.hpp`

## File

- `io/src/dwg/dwg_losses.cpp`
- `script/src/file_questions.cpp` (la risposta di `losses`)
- `cmd/src/commands/file_commands.cpp`,
  `cmd/include/tg/cmd/commands/file_commands.hpp`
- `edit/include/tg/edit/document_file.hpp`, `edit/src/document_file.cpp`
- `tests/io/dwg_losses_test.cpp` (toglie la prova della risposta provvisoria),
  `tests/cmd/file_commands_test.cpp`, `tests/script/file_test.cpp`

## Cosa fare

1. **`io::saveLosses`** per `Dxf` e `Cadx`: conta per nome DXF gli oggetti di
   `raw().dwg` rimasti solo nei bit (`decoded == false`) che il disegno ha ancora.
   Un'entità grezza che l'utente ha cancellato non si conta. Per i tre formati DWG:
   nessuna perdita se è la versione letta; altrimenti gli stessi grezzi. PT24 aggiunge i tipi
   che un DXF ha e il DWG non sa scrivere. Da qui la domanda `losses` risponde per tutti i
   formati.
2. **La domanda**, dopo il nome e l'eventuale «Do you want to replace it?»:

   ```text
      3 objects cannot be saved in this format: 3DSOLID 1, ACAD_TABLE 2.
   1 table style will be saved in its basic form: Standard.
   Save anyway? [Save/Cancel] <Cancel>:
   ```

   Le prime due righe sono messaggi, ciascuno solo se serve; al singolare `1 object cannot
   be saved in this format: …`, al plurale `2 table styles will be saved in their basic
   form: A, B.` (gli stili di tabella li trova PT24: qui il messaggio si prova con un
   elenco dato dal test). La domanda è una sola. *Cancel*, `Invio` ed `Esc` lasciano file e disegno com'erano, con il
   messaggio `*Cancel*`.
3. **Perché non `[Yes/No]`:** il canale MCP (`mcp/src/session.cpp`) risponde da solo
   `Y` a ogni domanda con `Yes` quando si chiede di sostituire il file, e la
   finestra (`asksToReplace` in `app/src/document_types.cpp`) riconosce la domanda
   della sostituzione dalle due parole *Yes* e *No*. Con parole diverse nessuno dei
   due accetta una perdita senza mostrarla.
4. **Una volta sola.** Accettata la perdita per un file, i salvataggi successivi
   sullo stesso file non la richiedono finché l'elenco non cambia:
   `DocumentFile` tiene l'elenco accettato e lo dimentica con un altro nome o un
   altro disegno.
5. **`saveRefusal`** (D1 della 0.8.3) rifiuta ormai solo un nome `.dwg`, con il
   messaggio di oggi, fino a PT20; per `.dxf` e `.cadx` si salva. La toglie PT22.
6. La domanda vale anche per il salvataggio dentro `NEW`, `OPEN` e la chiusura:
   *Cancel* ferma anche il comando che l'ha chiesto, come un salvataggio non
   riuscito.
7. **Dizionari e gruppi del file salvato.** Nel DXF e nel `.cadx` di un disegno
   letto da un DWG, anche quando non c'è niente da avvisare, un oggetto omesso segue
   la regola dei riferimenti dell'[ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md),
   punto 10. La segue anche un'entità **decodificata e poi cancellata** (decisione del
   2027-01-02, eccezione all'[ADR 0018](../../adr/0018-conservazione-dati-non-gestiti.md),
   punto 4):
   - l'oggetto si toglie dai dizionari e dai gruppi che lo nominano;
   - con lui spariscono il suo dizionario d'estensione, tutto ciò che questo possiede
     e un gruppo rimasto senza entità;
   - ciò che sparisce così **non compare nell'avviso**, e il disegno aperto non cambia.

   Un disegno letto da un DXF o da un `.cadx` segue sempre l'ADR 0018, punto 4: quegli
   oggetti restano.

   Esempio, `dwg-non-gestiti-2010` salvato in DXF o `.cadx`:

   | Cancellati | Spariscono dal file | Restano |
   |---|---|---|
   | l'`MTEXT` `A2` | il dizionario `A3` e il suo contenuto: il dizionario `A4` e i `FIELD` `A5` e `A6` | il gruppo `NG-GRUPPO` (`9F`), che ha la `LINE` `9D` e il `CIRCLE` `9E` |
   | anche `9D` | — | il gruppo, con il solo `9E` |
   | anche `9E` | il gruppo, rimasto vuoto, e la sua voce nel dizionario | — |

   L'avviso elenca in ogni riga gli stessi oggetti che senza cancellare niente.

   **Limite accettato:** si sistemano solo dizionari e gruppi. L'elenco dei campi del
   disegno (`FIELDLIST` `A7`) resta com'è e può nominare i campi tolti: nell'esempio
   nomina ancora `A5` e `A6`.

## Regole della tappa che valgono qui

- Messaggi in inglese. Un elenco è in ordine alfabetico, come quello di `OPEN`.
- Fino a PT22 la finestra tratta questa domanda come un salvataggio non riuscito, e
  `saveRefusal` la precede: è voluto.

## Test richiesti

- `saveLosses`: nessun grezzo, uno, molti; un'entità grezza cancellata; un disegno
  non letto da un DWG.
- La domanda con *Save*, *Cancel*, `Invio` ed `Esc`; il singolare; la sostituzione
  del file e poi la perdita; il secondo `QSAVE` senza domanda, e di nuovo con la
  domanda se l'elenco cambia.
- `SAVEAS` di un nome `.dwg`: il rifiuto di oggi.
- L'esempio del punto 7, riga per riga, con l'avviso che non cambia e il limite di
  `FIELDLIST`; le stesse cancellazioni nel DXF gemello, dove tutto resta.

## Fatto quando

- Il caso di RT7 passa, e il DXF salvato si riapre senza i grezzi e senza riferimenti rotti nei dizionari.

## Prova a secco dei riferimenti

```text
# script.tgs
OPEN
dwg-non-gestiti-2018.dwg
SAVEAS
uscita.dxf
Cancel
!report
SAVEAS
uscita.dxf
Save
!report
```

- **Strumenti:** direttive di `main`. Il DWG sta nella cartella del caso, copiato da
  dxf-test-file. `? losses W as=dxf` è annunciata da PT2 e la
  realizza questo pacchetto: il caso di domande resta in attesa da solo fino ad allora.
- **Dipendenze:** nessuna oltre a `main` e PT2.
- **Risposte condivise:** cambia `apertura/open-dwg`, che nel rapporto 4 fissa il
  rifiuto di D1 per `QSAVE`, `SAVE` e `SAVEAS`: RT7 lo corregge con `; cambia con #<PT7>`
  prima del primo dei tre, e lo mette nel suo file in attesa. Il nome `.dwg` resta
  rifiutato fino a PT20.
- **Regole già scritte:** i conteggi del rapporto di `OPEN` (PT27 della 0.8.3).
- **Confine:** in uno script il commento `; cambia con #<PT7>` (ADR 0037, punto 5) sta
  prima del primo comando che salva, che oggi è rifiutato.
