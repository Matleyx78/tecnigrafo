# [0.8.2-PT20] `core` e `cmd`: `FILLET` con ellissi e spline

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.2-RT20]` (#…), agente codex, fascia forte: gli
  esiti, i pezzi che restano e l'arco di raccordo; i punti di tangenza e il
  centro dall'archivio dei casi di solid-space per `any_tangency.hpp`,
  citando il caso ([ADR 0030](../../adr/0030-solid-space-kernel-di-tecnigrafo.md),
  punto 14), e da `autocad-curve-modifica` (F1–F4) e
  `autocad-curve-modifica-2` (F1–F6)
- **Dipende da:** PT18, RT20, Matleyx78/solid-space#408 (PS16): i pacchetti
  della tappa gemella `ss-0.4` che realizzano le funzioni che usa (piano della
  0.8.2, sezione 6)
- **Modulo:** `core` (il raccordo) e `cmd` (un messaggio)
- **Da leggere:** [ADR 0060](../../adr/0060-curve-nei-comandi-di-modifica.md),
  punti 3 e 8; [ADR 0035](../../adr/0035-taglio-offset-raccordi-unione.md),
  punti 13, 16 e 23; la decisione D12; in `third_party/solid-space`
  l'intestazione qui sotto; la scheda [PT18](PT18-trim-extend.md) (`partOf` ed
  `extendTo` con ellissi e spline); `core/include/tg/core/fillet.hpp`,
  `cmd/src/commands/fillet_command.cpp`

## Intestazioni di solid-space che usa

Il contratto accettato con gli ADR 0019–0023 di solid-space e rivisto in
[`[0.4-CS]` #333](https://github.com/Matleyx78/solid-space/issues/333), al
commit [`5ea4b19`](https://github.com/Matleyx78/solid-space/commit/5ea4b1966f629be4e4ce12fbc9be7c453190fcd3)
di `main` di solid-space (2026-12-02, #365):

- `any_tangency.hpp`: `fillet` di due `AnyCurve`, `AnyFillet`,
  `AnyTangencyPoint`.

## Prima di cominciare

- **Sottomodulo.** Il pacchetto sposta `third_party/solid-space` al commit della
  riga «Sottomodulo di solid-space» della issue: quello che chiude il pacchetto
  di solid-space che realizza `any_tangency.hpp` (il pacchetto PS della riga
  «Dipende da»). Se la riga manca, fermati
  ([contratto.md](../../agenti/contratto.md)).
- Prima della pull request confronta l'intestazione al commit di destinazione
  con quella di `5ea4b19` ([contratto.md](../../agenti/contratto.md), «Prima
  della pull request, se sposti il sottomodulo»).

## Che cosa resta fuori

- `CIRCLE` *Ttr* con ellissi e spline: il contratto non ha il cerchio tangente
  a due curve qualsiasi; resta `NotAllowed`, come oggi.
- `FILLET` fra una polilinea e un'ellisse o una spline, e *Polyline*: come oggi
  (`NotAllowed`).
- `CHAMFER` resta sugli oggetti lineari (ADR 0060, punto 3).

## File

- `third_party/solid-space` (il sottomodulo, spostato al commit della issue)
- `core/include/tg/core/fillet.hpp`, `core/src/fillet.cpp`
- `core/src/solid_space_bridge.*` (file comune, se servono funzioni)
- `cmd/src/commands/fillet_command.cpp` (il messaggio nuovo)
- `script/src/curve_questions.cpp` (il nome dell'esito nuovo in
  `cornerOutcomeName`), `docs/verifica/domande.md` (gli esiti di `fillet`)
- `tests/core/fillet_test.cpp`, `tests/cmd/fillet_command_test.cpp` (le righe
  nuove)
- `tests/verifica/in-attesa/0.8.2-RT20.txt` (da cancellare)

## Cosa fare

1. **Un esito nuovo** in `CornerOutcome`:

   ```cpp
   /// FILLET only: two ellipses, which AutoCAD refuses (docs/adr/0060,
   /// point 3), without asking solid-space.
   TwoEllipses,
   ```

   Il comando lo scrive come `Unable to fillet curves.`, la riga di
   `autocad-curve-modifica` (F3); la domanda `fillet` come `two-ellipses`
   (`cornerOutcomeName`, che non ha un ramo predefinito, e l'elenco degli
   esiti di domande.md). `CHAMFER` non lo produce mai: il suo
   `failureMessage` ha già un ramo predefinito.
2. **`fillet`** accetta anche `Ellipse` e `Spline` (cambia il commento): quando
   una delle due è un'ellisse o una spline, `fillet()` di `any_tangency.hpp`
   con `bridge::anyCurveOf`; due ellissi (intere o archi) `TwoEllipses`; una
   spline che solid-space rifiuta (D12) `NotAllowed`. La guardia sul raggio
   scritto e fuori dominio resta prima della chiamata al kernel; solo
   `outOfDomain` prodotto dalla costruzione diventa `OutOfDomain`. Gli esiti di solid-space
   come oggi: `found` `Done`, `none` `None`, `infinitelyMany`,
   `ambiguousPick`, `radiusTooLarge`; la diagnosi `outOfDomain` sul raggio
   (input 2) `OutOfDomain`, ogni altra diagnosi `None`.
3. **Con trim**, ogni curva tiene la parte di `keepFirst` e `keepSecond`, con
   la posizione del suo punto di tangenza (`bridge::positionOf`): `partOf`
   quando la posizione è sulla curva, `extendTo` quando è oltre un estremo
   (un arco d'ellisse lungo la sua ellisse, una spline sul raggio), come per
   linee e archi. Un'ellisse intera e una spline chiusa non si tagliano, come
   il cerchio (F1 di `autocad-curve-modifica-2`). Una spline tagliata o
   prolungata perde i punti di passaggio con `FitDataDrop::Edit` (`70` 1288,
   F4 di `autocad-curve-modifica`, F1–F3 e F6 di `autocad-curve-modifica-2`). `NotRepresentable` dà
   `None` e nessuna entità cambia, come oggi. `Empty` o un pezzo degenere
   secondo il ramo di `isDegenerate` definito da PT18, con trim elimina quel
   pezzo; `NotRepresentable` impedisce tutte le modifiche.
   Senza trim le curve intere non cambiano.
4. **L'arco** da `AnyFillet::arc`, con le proprietà della prima entità (ADR
   0035, punto 16); con raggio 0 nessun arco e le due curve fino allo spigolo
   (F6). Con raggio positivo, un arco degenere segue ancora l'ADR 0035, punto
   13. I pareggi e gli esiti `ambiguousPick`, `infinitelyMany` e
   `radiusTooLarge` conservano le mappature esistenti.

## Regole della tappa che valgono qui

- Le posizioni di solid-space vanno a `partOf` ed `extendTo` così come sono.
- **D12**: niente raccordo con una spline rifiutata.
- File comuni: `core/src/solid_space_bridge.*`, `tests/CMakeLists.txt`.

## Test richiesti

- `fillet_test.cpp`: ellisse intera e linea (l'ellisse resta intera), arco
  d'ellisse e arco, spline e linea, ellisse e spline, due spline, spline e
  arco, arco d'ellisse e linea dai due lati, raggio 0 fra spline e linea, due
  ellissi (`TwoEllipses`), senza trim (solo l'arco), un clic ambiguo, una
  spline rifiutata; guardia del raggio fuori dominio distinta dal rifiuto della
  costruzione; `Empty`, degenere e `NotRepresentable` sui due lati
  `BeforeStart` e `AfterEnd`.
- `fillet_command_test.cpp`: `Unable to fillet curves.` per due ellissi.

## Fatto quando

- I casi di RT20 passano.
- La CI è verde.

## Prova a secco dei riferimenti

```text
# casi/fillet/curve-autocad/script.tgs
OPEN
ingresso.dxf
FILLET
R
2.7
<clic sull'ellisse F1>
<clic sulla spline F1>
FILLET
<clic sulla prima ellisse F3 di autocad-curve-modifica>
<clic sulla seconda>
```

Righe da controllare: le curve e l'arco dopo ogni `FILLET`, con i dati di
F1–F4 di `autocad-curve-modifica.dxf` e F1–F6 di `autocad-curve-modifica-2.dxf`
letti con l'oracolo (punti di tangenza, centro e parametri entro l'errore di
solid-space); `Unable to fillet curves.` e nessuna entità cambiata per F3.

- **Strumenti:** righe di `main`; le righe `SPLINE` (PT7) ed `ELLIPSE` del
  rapporto; l'oracolo (PT2).
- **Dipendenze:** PT18 (i pezzi), PT20; `main` per il resto.
- **Fonte:** `autocad-curve-modifica` e `autocad-curve-modifica-2`, con le
  cronologie; i raccordi dall'archivio dei casi di solid-space per
  `any_tangency.hpp`, che li confronta con questi file.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** ADR 0060, punto 3; ADR 0035, punti 13 e 16; D12.
