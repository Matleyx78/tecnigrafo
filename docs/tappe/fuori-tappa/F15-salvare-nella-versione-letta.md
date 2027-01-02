# [F15] `io` e `cmd`: salvare nella versione letta

- **Tappa:** fuori tappa; corregge un difetto delle tappe chiuse (decisione del
  responsabile del 2027-01-01, in chat; la voce è in
  [DECISIONI.md](../../DECISIONI.md))
- **Issue:** #1443
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** forte; impegno medio
- **Riferimenti:** non servono prima: nessuna risposta dei casi uniti deve cambiare; li
  fissano i test di unità
- **Dipende da:** #1401 (F14), #1405 (0.8.4-PT2, che cambia `file_questions.cpp` e
  `domande.md`)
- **Modulo:** `io`, `cmd` (più la domanda `roundtrip` in `script`)
- **Da leggere:** [ADR 0006](../../adr/0006-modello-dati-dwg-e-formato-cadx.md), punto 3;
  [ADR 0017](../../adr/0017-modulo-io-e-dxf.md), punti 2 e 3

## Perché

Un DXF di AutoCAD 2000, 2004, 2007, 2010 o 2013 salvato con `SAVEAS` diventava 2018, ma
nel file restavano dati della versione vecchia: `$ACADMAINTVER` con il gruppo 70 invece
del 90, `$XCLIPFRAME`, le classi, i `VISUALSTYLE`. AutoCAD 2021 scarta il file. Lo stesso
passaggio a 2018 avveniva nei `.cadx`. Provato il 2027-01-01 sul commit d02589d; il
difetto c'era già nella 0.8.3.

## Decisione

Tecnigrafo non converte più la versione di un DXF: la conserva.

1. `SAVE`, `QSAVE` e `SAVEAS` in DXF scrivono nella versione letta, anche con un altro
   nome.
2. Il `drawing.dxf` di un `.cadx` resta nella versione letta. Il lettore accetta le
   versioni dalla 2000 (`AC1015`) alla 2018 (`AC1032`), con la codifica che l'ADR 0017,
   punto 3, dà a ognuna. Le altre si rifiutano come prima.
3. Un disegno nuovo resta 2018.
4. La regola vale anche per un disegno letto da un DWG: un DWG 2010 dà un DXF o un `.cadx`
   2010.
5. `format` nel manifest resta 1. Tecnigrafo 0.8.3 rifiuta un `.cadx` che non è 2018, ed è
   accettato.
6. I `.cadx` già salvati convertendo male non si riparano: si riparte dal DXF originale.
   Lo dice il manuale.
7. **Le code page non gestite restano fuori** (seconda decisione del responsabile, dopo il
   giro 3 della revisione). Un disegno 2000 o 2004 con una code page diversa da `ANSI_1250`,
   `ANSI_1251` e `ANSI_1252` non si salva con `SAVEAS`, con `SAVE` in un altro file né in
   `.cadx`: l'errore è quello che dava la conversione, per esempio
   `Cannot save plan.dxf: cannot safely convert code page ANSI_932`, e nessun file viene
   scritto. `QSAVE` sullo stesso file resta com'era.

Scartata: la conversione completa a 2018, perché ha molti punti da sistemare per ogni
versione di partenza. `writeDxf` verso una versione più nuova resta com'è, ma nessun
comando la usa più.

Questa decisione autorizza a cambiare due ADR accettati, solo per queste regole e con una
riga **Precisazione:** in testa: ADR 0006 (punto 3 e conseguenze) e ADR 0017 (punti 2 e 3,
alternative e conseguenze).

### Scelte non visibili

- Un DXF senza `$ACADVER` si legge come prima e si salva in 2018. Dentro un `.cadx` si
  rifiuta come prima; cambia solo il messaggio, che ora nomina le versioni ammesse:
  `drawing.dxf: missing $ACADVER, expected AC1015 (AutoCAD 2000) to AC1032 (AutoCAD 2018)`.
- Lettore e scrittore del DXF scelgono la codifica con la stessa funzione,
  `io::textEncoding`, senza distinguere maiuscole e minuscole in `$DWGCODEPAGE`: un testo di
  un file `ansi_1250` torna nella sua code page.
- `ANSI_1251` si aggiunge alle code page gestite, con lo stesso schema (ADR 0017, punto 3 e
  conseguenze): si legge in cirillico, e un carattere che non ci sta, come «é», si scrive
  `\U+00E9`.
- Il controllo del punto 7 è `io::unsupportedCodePage`: lo chiamano il comando, per il DXF, e
  `writeCadx`. `writeDxf` nella versione letta scrive ancora quei disegni, perché serve a
  `QSAVE`, e a `SAVE` con il nome del file corrente. `SAVEAS` si rifiuta anche con quel
  nome, come prima.
- Un `.cadx` di un altro programma con dentro una di quelle code page si apre, con l'avviso,
  ma non si risalva in `.cadx`. Tecnigrafo non ne scrive.
- Un DXF 2000 o 2004 senza `$DWGCODEPAGE` si legge come `ANSI_1252`, con l'avviso, e si salva
  dappertutto.

### Cose rimandate

- **Il supporto delle altre code page** (per esempio `ANSI_1253` o `ANSI_932`), ognuna con la
  sua tabella. Fino ad allora il testo di quei file si legge come `ANSI_1252`, e con `QSAVE`
  un `\U+00E9` o una «é» scritta in Tecnigrafo escono con il byte `E9`, che in quella code
  page è un altro carattere. Era già così.
- **La lunghezza dei gruppi 3 e 1 di un `MTEXT`** prima del 2007: il testo si divide ogni 250
  caratteri prima che quelli fuori dalla code page diventino `\U+XXXX`, di sette caratteri
  l'uno, e un gruppo può superare il limite del DXF. Era già così.

## File

- `cmd/src/commands/file_commands.cpp`, `io/src/cadx.cpp`, `script/src/file_questions.cpp`
  (`roundtrip`)
- `io/include/tg/io/dxf_groups.hpp`, `io/src/dxf_groups.cpp`, `io/src/encoding.cpp`,
  `io/src/dxf_write.cpp` e `tests/io/encoding_test.cpp`: la code page dichiarata, dalla
  revisione della pull request (giro 1)
- `io/include/tg/io/io.hpp`: `unsupportedCodePage`, per il punto 7
- `tests/cmd/file_commands_test.cpp`, `tests/io/cadx_test.cpp`,
  `tests/app/file_menu_test.cpp`, `tests/script/file_test.cpp`: i test che fissavano il
  passaggio a 2018 cambiano con la regola
- `docs/adr/0006-modello-dati-dwg-e-formato-cadx.md`, `docs/adr/0017-modulo-io-e-dxf.md`,
  `docs/formati/cadx.md`, `docs/verifica/domande.md` (`roundtrip`),
  `docs/manuale/comandi.md` («Quale versione viene scritta»), `docs/DECISIONI.md`
- schede della 0.8.4 da allineare: PT22, PT7 e PT20; il piano `docs/tappe/0.8.4-dwg-scrittura.md`
- `tests/verifica/oracolo/controlla_casi.py` (solo `audit_outputs` e la sua autoprova):
  leggeva ogni `drawing.dxf` come UTF-8, e avrebbe respinto un `.cadx` 2000 o 2004 valido
  con un carattere accentato
- `docs/parita/comandi.md` (solo la riga di `SAVEAS`, che diceva «DXF R2018»)

## Test richiesti

- Per ogni versione dalla 2000 alla 2018: `SAVEAS` in DXF e `SAVE` con un altro nome
  conservano la versione; lo stesso passando da un `.cadx` e poi di nuovo a DXF.
- Un disegno nuovo: 2018, in DXF e in `.cadx`.
- Un `.cadx` 2000 con caratteri fuori dalla code page: il testo torna uguale.
- I byte del DXF salvato e di quello nel `.cadx` con `ANSI_1250`, `ansi_1250`, `ANSI_1251` e
  `ANSI_1252`: quelli del file tornano uguali, e nessun `\U+XXXX` diventa un byte che nella
  code page dichiarata è un altro carattere.
- `ANSI_932`: `SAVEAS`, `SAVE` in un altro file e `.cadx` danno l'errore del punto 7 senza
  scrivere niente; `QSAVE` scrive come prima.
- Un `.cadx` con una versione non ammessa: errore chiaro.
- Un disegno letto da un DWG 2010 o 2013, scritto in `.cadx`: stessa versione.
- `roundtrip`, in DXF e `as=cadx`, su un DXF 2000 e uno 2013: `identical`.

## Fatto quando

- I test ci sono, la CI è verde e nessun caso di `tests/verifica/` è cambiato.
- **Prova in AutoCAD del responsabile, prima del merge:** un DXF di AutoCAD 2000, 2004,
  2007, 2010 e 2013, ognuno con una quota, un retino, un testo con caratteri fuori dalla
  code page e un colore vero (RGB), salvato con `SAVEAS` e anche passando da un `.cadx`, si
  apre con 0 errori di `AUDIT`. Se AutoCAD rifiuta qualcosa, ci si ferma e decide il
  responsabile.
