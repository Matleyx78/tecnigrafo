# [0.8.6-PT11] `cmd`: `ALIGN`

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** facile
- **Agente:** codex
- **Modello e impegno:** leggero; impegno medio
- **Riferimenti:** issue `[0.8.6-RT11]` (#…), agente claude
- **Dipende da:** PT2, RT11
- **Modulo:** `cmd`
- **Da leggere:** `core/include/tg/core/similarity.hpp`; `cmd/src/commands/rotate_scale_commands.cpp`
  (*Reference*); la cronologia di `autocad-matchprop-align`

## File

- `cmd/include/tg/cmd/commands/align_command.hpp`,
  `cmd/src/commands/align_command.cpp`
- `tests/cmd/align_command_test.cpp`

## Cosa fare

`ALIGN` (alias `AL`), nel piano. Le coppie sono un punto di partenza e uno di
arrivo.

1. **Una coppia**, poi Invio: spostamento.
2. **Due coppie**, poi Invio alla domanda della terza: spostamento che porta il
   primo punto sul primo arrivo, poi rotazione intorno a quell'arrivo che porta la
   direzione fra i due punti di partenza su quella fra i due arrivi. Alla domanda
   della scala, con *Yes* anche una scala, il rapporto fra le due distanze; con
   *No* (predefinita) il secondo punto cade sulla retta degli arrivi, non per
   forza sull'arrivo.
3. **Terza coppia:** nel piano non aggiunge niente. Se l'utente la dà, si comporta
   come registrato in `autocad-matchprop-align`; senza un caso registrato i due
   punti si ignorano e la scala non si chiede.
4. Due punti di partenza uguali, o due arrivi uguali: il messaggio della
   cronologia, e resta il solo spostamento della prima coppia.
5. La trasformazione è una sola `Similarity`, composta e applicata una volta, con
   `transformedIn` e i suoi rifiuti. Le righe fra partenza e arrivo si vedono
   nell'anteprima.
6. Un passo di annullamento `Align`.

## Regole della tappa che valgono qui

- Richieste e messaggi in inglese, dalla cronologia di `autocad-matchprop-align` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- L'identità degli oggetti resta (ADR 0031, punto 5).
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- Una coppia; due senza scala; due con scala 2 e 0,5; rotazione di 90° esatta; un
  testo e un inserimento; punti uguali; Esc alla domanda della scala.

## Fatto quando

- I casi di RT11 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/align/due-coppie/script.tgs
LINE
0,0
10,0

ALIGN
5,0

0,0
100,0
10,0
100,20

Y
!report
```

Righe da controllare: la linea da `100,0` a `100,20`.

- **Strumenti:** righe normali su `main`.
- **Dipendenze:** la fonte `autocad-matchprop-align`.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** REGOLE-NUMERICHE.md, sezione 2.
