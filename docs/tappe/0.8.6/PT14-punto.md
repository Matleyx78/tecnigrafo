# [0.8.6-PT14] `cmd`: `POINT`, `PDMODE`, `PDSIZE` e lo snap *Nodo*

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.6-RT14]` (#…), agente claude
- **Dipende da:** PT13, RT14, #1455 (3.0-PT3, che cambia anche lui
  `script/src/questions.cpp`)
- **Modulo:** `cmd` (con lo snap in `core`)
- **Da leggere:** [ADR 0064](../../adr/0064-punti-e-rette-illimitate.md), punto 2;
  [ADR 0033](../../adr/0033-nuovi-snap-e-tracciamento-polare.md), punti 5 e 6, e
  [ADR 0057](../../adr/0057-snap-vicino-prolungamento-parallelo.md), punto 1;
  `cmd/src/commands/aid_commands.cpp` e `grid_commands.cpp` (una variabile del
  disegno); la cronologia di `autocad-punti`

## File

- `cmd/include/tg/cmd/commands/point_commands.hpp`,
  `cmd/src/commands/point_commands.cpp`
- `core/include/tg/core/snap_points.hpp`, `core/src/snap_points.cpp`,
  `core/src/point.cpp`, `core/src/document_query.cpp`
- `edit/include/tg/edit/document_tables.hpp` e il suo `.cpp` (il cambio
  annullabile del `PointStyle`)
- `script/src/script.cpp` e `questions.cpp` (`nod`), `docs/verifica/script.md`,
  `docs/verifica/domande.md`
- `app/` solo dove elenca i modi dello snap
- test in `tests/cmd/`, `tests/core/`, `tests/script/`

## Cosa fare

1. **`POINT`** (alias `PO`): scrive `Current point modes:  PDMODE=…  PDSIZE=…`,
   chiede il punto, lo crea con le proprietà correnti e angolo 0 (l'UCS non c'è, quindi
   niente gruppo 50) e finisce, come negli script
   di AutoCAD. Un passo `Point`. La ripetizione del pulsante di AutoCAD
   (*Multiple Points*) la fa l'azione dell'interfaccia (PT18).
2. **`PDMODE`** e **`PDSIZE`**: domanda con il valore corrente fra `<…>`. Il cambio
   si annulla con `U`.
   - `PDMODE` accetta 0–4, 32–36, 64–68, 96–100, e dopo ogni valore accettato scrive
     `Regenerating model.` Fuori da 0–100: `Requires an integer between 0 and 100.`,
     e la domanda si ripete. Un intero fra 0 e 100 che non è nell'elenco (5): `Cannot
     set PDMODE to that value.`, poi `*Invalid*`, e **il comando finisce**.
   - `PDSIZE` accetta ogni numero finito, senza messaggi.
3. **Snap *Nodo*:** `SnapModes::node`, spento per difetto, e `SnapKind::Node`;
   `!osnap nod` e `modes=nod`. Dà la posizione dei `POINT`, anche nei blocchi,
   fra gli snap di punto entro l'apertura. A pari distanza viene **dopo**
   *Inserimento* e prima di *Vicino*.

## Regole della tappa che valgono qui

- Richieste e messaggi in inglese, dalla cronologia di `autocad-punti` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- Un modo di snap nuovo spento per difetto non cambia nessun caso già unito; il
  campo `snap:` del rapporto non lo nomina quando è spento, come *Vicino*.
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- Ogni valore ammesso, 5 e 101 rifiutati; `U` e `REDO` dopo `PDMODE` e dopo `PDSIZE`, anche
  su un disegno letto con `$PDMODE` 35 e `$PDSIZE` −3, che poi si salva; il punto con lo snap a un
  altro punto; *Nodo* contro *Fine* alla stessa distanza; un punto in un
  inserimento ruotato; `ROTATE` e `MIRROR` di un punto letto con il gruppo 50, con la regola
  di [PT3](PT3-tipi-core.md).

## Fatto quando

- I casi di RT14 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/punti/comando-e-snap/script.tgs
PDMODE
35
POINT
10,10
!osnap nod
LINE
!click 12,11
50,50

!report
```

Righe da controllare: `point style:`, la linea che parte da `10,10`.

- **Strumenti:** `!osnap nod` è di questo pacchetto: PT13 lo **annuncia** in
  `script.md`, come i modi della 0.8.1, così i casi in attesa si leggono.
- **Dipendenze:** PT13 e i suoi riferimenti.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** REGOLE-NUMERICHE.md, sezione 4, «Selezione e snap a
  oggetto».
