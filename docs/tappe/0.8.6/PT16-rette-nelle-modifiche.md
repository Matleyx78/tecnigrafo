# [0.8.6-PT16] `core`: le rette in `TRIM`, `EXTEND`, `BREAK`, `OFFSET` e `FILLET`

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.6-RT16]` (#…), agente codex, fascia forte
- **Dipende da:** PT15, RT16
- **Modulo:** `core` (con le righe dei comandi in `cmd`)
- **Da leggere:** [ADR 0064](../../adr/0064-punti-e-rette-illimitate.md), punto 4;
  [ADR 0035](../../adr/0035-taglio-offset-raccordi-unione.md) e
  [ADR 0060](../../adr/0060-curve-nei-comandi-di-modifica.md);
  `curve_parts.hpp`, `intersections.hpp`, `offset.hpp`, `fillet.hpp`, `break.hpp`;
  `edit/include/tg/edit/editor.hpp` (`replace` ammette solo lo stesso tipo, o da
  cerchio ad arco); i disegni di `autocad-rette`

## File

- `core/src/curve_parts.cpp`, `intersections.cpp`, `offset.cpp`, `fillet.cpp`,
  `break.cpp`, `join.cpp`, `lengthen.cpp` e le loro intestazioni
- `edit/include/tg/edit/editor.hpp`, `edit/src/editor.cpp` (i cambi di tipo)
- `cmd/src/commands/trim_extend_commands.cpp`, `break_command.cpp`,
  `offset_command.cpp`, `fillet_command.cpp`, solo dove elencano i tipi
- test in `tests/core/`, `tests/edit/`, `tests/cmd/`

## Cosa fare

1. **I pezzi.** `partOf()` di una retta fra due posti:

   | Oggetto | Resta | Diventa |
   |---|---|---|
   | `XLINE` | da un taglio in avanti, o all'indietro | `RAY` che parte dal taglio |
   | `XLINE` | fra due tagli | `LINE` |
   | `RAY` | dall'inizio a un taglio, o fra due | `LINE` |
   | `RAY` | da un taglio in avanti | `RAY` che parte dal taglio |

   Un taglio in mezzo dà due oggetti: quello che resta con l'identità è quello del
   disegno di prova.
2. **`Editor::replace`** ammette anche `XLine → Ray`, `XLine → Line` e
   `Ray → Line`, conservando identità, proprietà ed extra: i gruppi propri del tipo
   vecchio non passano al nuovo.
3. **`TRIM`, `EXTEND`:** le rette valgono come limite e come oggetto da tagliare.
   Nel modo rapido il pezzo tolto è quello sotto il clic; una `XLINE` senza tagli
   si cancella, come una linea. `EXTEND` di una retta scrive il messaggio della
   cronologia.
4. **`BREAK`:** due punti tolgono il tratto fra loro; lo stesso punto due volte
   divide in due.
5. **`OFFSET`:** la copia ha lo stesso tipo e la stessa direzione, bit per bit; il
   lato con `sideOf`.
6. **`FILLET`:** le rette si accorciano fino al punto di tangenza, dalla parte del
   clic; raggio 0 dà lo spigolo. `CHAMFER` come registrato.
7. **`JOIN`, `LENGTHEN`, `EXPLODE`:** il rifiuto della cronologia.
8. Tutti gli incontri passano da `carrierOf()` (PT3) e da solid-space con
   `Extension::extended`: nessuna geometria nuova in Tecnigrafo.

## Regole della tappa che valgono qui

- Richieste e messaggi in inglese, dalla cronologia di `autocad-rette` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- L'esito esatto di solid-space non si rilegge mai da punti o stazioni arrotondati
  (#359).

## Test richiesti

- Ogni riga della tabella; retta contro arco, ellisse, spline e polilinea; due
  rette parallele e quasi parallele; un `RAY` il cui taglio cade esattamente
  sull'inizio; base a coordinate `1e6`.
- Annulla e ripeti di ogni cambio di tipo; layer e colore conservati.
- I casi già uniti dei cinque comandi restano uguali.

## Fatto quando

- I casi di RT16 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/rette/trim/script.tgs
OPEN
ingresso.dxf
TRIM
5,0

!report
```

Domande: `entity` di ciò che resta, `length` delle linee nate da una retta.

- **Strumenti:** le domande di PT13.
- **Dipendenze:** PT15 e i suoi riferimenti; la fonte `autocad-rette`.
- **Fonte dei punti:** l'archivio dei casi di solid-space per le intersezioni con
  il prolungamento (ADR 0030, punto 14), dove il caso c'è; altrimenti il disegno
  di AutoCAD.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** REGOLE-NUMERICHE.md, sezione 3, punti 2, 3 e 8.
