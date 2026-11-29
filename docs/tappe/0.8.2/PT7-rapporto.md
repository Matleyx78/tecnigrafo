# [0.8.2-PT7] `script`: la `SPLINE` nel rapporto e nelle domande

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: cambia una fonte di verifica, provata dai test
  di unità di `script` (come PT9 della 0.8)
- **Dipende da:** PT5
- **Modulo:** `script` (più il catalogo in `docs/verifica/`)
- **Da leggere:** [verifica/rapporto.md](../../verifica/rapporto.md),
  «Entità», «Tappa 0.8.2: la spline e i lati curvi dei retini» e
  «Definizioni nelle domande» (il formato, già scritto: questo pacchetto lo
  realizza, non lo cambia); [verifica/domande.md](../../verifica/domande.md),
  «Su un oggetto»; `script/src/new_entities_format.cpp` (come `ELLIPSE` e
  `HATCH` si scrivono e si leggono), `script/src/report.cpp`,
  `script/src/question_table.cpp`; la scheda [PT5](PT5-scheletro.md) (il
  tipo e i bit del gruppo 70); la scheda della 0.8
  [PT9](../0.8/PT9-rapporto-entita-nuove.md) (come sono entrati i tipi della
  0.8)

## File

- `script/src/new_entities_format.cpp` (la riga `SPLINE`, scritta e letta)
- `script/src/report.cpp` (il nome del tipo; le forme `SPLINE` di
  `generated`)
- `script/src/question_table.cpp` (file comune: la spline nelle domande su un
  oggetto)
- `tests/script/spline_format_test.cpp` (nuovo), `tests/CMakeLists.txt` (file
  comune)
- `docs/verifica/domande.md` (la riga `SPLINE` della tabella dei tipi)

## Cosa fare

1. **Scrivere** una `core::Spline` nel formato di rapporto.md, campo per campo
   e nell'ordine della tabella: `degree`, `closed` (sempre), poi `periodic`,
   `rational`, `linear`, `method`, `knots-from` solo quando i loro bit ci sono;
   `knots` con i nodi separati da `;`; ogni `control`, seguito dal suo `weight`
   con `rational=yes`; ogni `fit`; le tangenti; le tolleranze diverse da quelle
   di AutoCAD; `z` se diversa da 0. Con `rational=yes` e `weights` vuoto (dato
   incoerente di un file) il peso scritto è 1. Numeri come tutto il rapporto.
2. **Leggere** la stessa riga nelle domande, con le libertà di rapporto.md
   (ordine libero, una volta ciascuna, tranne `control`, `weight` e `fit`, il
   cui ordine conta; omissioni con i valori predefiniti; derivate ignorate).
   Un `weight` senza `rational=yes`, un numero di `weight` diverso da quello
   dei `control`, `knots` non numerici sono errori del file di domande. Un bit
   del gruppo 70 si ricostruisce dalla proprietà; `planar` (8) è sempre
   acceso. Finché `core::isSupported` è falso la riga si legge, si controlla e
   si rifiuta con `SPLINE is not supported yet.`, come i tipi della 0.8.
3. **`generated`:** una forma `SPLINE` della geometria generata si scrive con
   la stessa riga.
4. **Domande su un oggetto:** la spline risponde con le funzioni di `core`
   per tipo (PT6, e dopo il contratto PT13 e PT23): `length` `none` finché
   `core` non dà la lunghezza; `distance` `inf` e `closest` `none` fino a
   PT13; `snaps` dalle funzioni di snap; `inside` e `crosses` come la
   selezione. La riga `SPLINE` della tabella dei tipi di domande.md lo dice,
   con i pacchetti che lo cambieranno.

## Regole della tappa che valgono qui

- Il formato è già scritto in rapporto.md: se una parte non si può realizzare
  così com'è, il pacchetto si ferma e lo scrive nella issue (è un buco della
  scheda).
- L'oracolo dà la stessa riga (PT2): i nomi e l'ordine dei campi sono quelli
  di rapporto.md, non altri.
- File comuni: `script/src/question_table.cpp`, `tests/CMakeLists.txt`.

## Test richiesti

- `spline_format_test.cpp`: scrivere e rileggere senza perdite S1 (per
  passaggi, *Chord*), S2 (tangenti), S5 (tolleranza 0,85), R1 (razionale), VC
  (chiusa e periodica), G1 (grado 1), K2 (`knots-from=square-root` senza punti
  di passaggio), una con Z 7,5, con i dati copiati dai file di prova; una riga
  con i campi in un altro ordine; i quattro errori del punto 2; una riga con il grado 11,
  che `core::isSupported` rifiuta, con `SPLINE is not supported yet.` (vale
  prima e dopo PT6).

## Fatto quando

- I test passano; la CI è verde, con tutti i casi di verifica invariati.
