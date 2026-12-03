# [0.8.2-PT14] `core` e `cmd`: `SPLINE` per punti di passaggio

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.2-RT14]` (#…), agente codex, fascia forte: le
  sequenze del comando, i dati del modello (segnali, punti di passaggio,
  tangenti, tolleranza) e la scrittura; punti di controllo e nodi
  dall'archivio dei casi di solid-space per `spline_fit.hpp`, citando il caso
  ([ADR 0030](../../adr/0030-solid-space-kernel-di-tecnigrafo.md), punto 14),
  e da `autocad-spline-cv-a-mano` (F1–F4), `autocad-spline-a-mano` (K1–K3) e
  `autocad-spline-passaggi` (S1–S8)
- **Dipende da:** PT10, PT12, RT14, Matleyx78/solid-space#376 (PS5): i pacchetti
  della tappa gemella `ss-0.4` che realizzano le funzioni che usa (piano della
  0.8.2, sezione 6)
- **Modulo:** `core` (la costruzione) e `cmd` (il comando)
- **Da leggere:** [ADR 0059](../../adr/0059-spline.md), punti 1 e 5; le
  decisioni D3, D7, D11 e D14 del piano ([DECISIONI.md](../../DECISIONI.md),
  2026-11-30, 2026-12-01 e 2026-12-02); in `third_party/solid-space` l'intestazione
  qui sotto; la scheda [PT10](PT10-spline-cv.md) (lo stesso comando, metodo
  *CV*); la cronologia di `autocad-spline-cv-a-mano` (F1–F4, le richieste di
  LT 2026) e quella di `autocad-spline-passaggi` (le tangenti);
  `cmd/src/commands/spline_command.cpp` (di PT10)

## Intestazioni di solid-space che usa

Il contratto accettato con gli ADR 0019–0023 di solid-space e rivisto in
[`[0.4-CS]` #333](https://github.com/Matleyx78/solid-space/issues/333), al
commit [`5ea4b19`](https://github.com/Matleyx78/solid-space/commit/5ea4b1966f629be4e4ce12fbc9be7c453190fcd3)
di `main` di solid-space (2026-12-02, #365):

- `spline_fit.hpp`: `FitData`, `KnotParameterization`, `fitSpline`,
  `kRelativeFitError`.

## Prima di cominciare

- **Sottomodulo.** Il pacchetto sposta `third_party/solid-space` al commit della
  riga «Sottomodulo di solid-space» della issue: quello che chiude il pacchetto
  di solid-space che realizza `spline_fit.hpp` (il pacchetto PS della riga
  «Dipende da»). Se la riga manca, fermati
  ([contratto.md](../../agenti/contratto.md)).
- Prima della pull request confronta l'intestazione al commit di destinazione
  con quella di `5ea4b19` ([contratto.md](../../agenti/contratto.md), «Prima
  della pull request, se sposti il sottomodulo»).

## File

- `third_party/solid-space` (il sottomodulo, spostato al commit della issue)
- `core/include/tg/core/spline_fit.hpp`, `core/src/spline_fit.cpp` (nuovi)
- `core/src/solid_space_bridge.*` (file comune: `fitDataOf`)
- `cmd/src/commands/spline_command.cpp` (catena PT10 → PT14)
- `core/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)
- `tests/core/spline_fit_test.cpp` (nuovo), `tests/cmd/spline_command_test.cpp`
  (le righe del metodo *Fit*)
- `tests/verifica/in-attesa/0.8.2-RT14.txt` (da cancellare)

## Cosa fare

### 1. La costruzione

In `spline_fit.hpp`:

```cpp
enum class KnotMethod : std::uint8_t { Chord, SquareRoot, Uniform };

/// What the Fit method of SPLINE collects (docs/adr/0059, point 5), and what
/// SPLINEDIT changes (PT15).
struct FitInput {
    std::vector<Vec2> points;           ///< in order; a closed spline does not repeat the first
    KnotMethod knots{KnotMethod::Chord};
    std::optional<Vec2> startTangent;   ///< the direction the curve leaves its first point
    std::optional<Vec2> endTangent;     ///< the direction it arrives at its last point
    bool closed{false};
    double tolerance{0.0};
};

/// The SPLINE of the Fit method: degree 3, control points and knots from
/// fitSpline() of solid-space, and the fit data kept in the model (fit
/// points, unit tangents through hypot, fitTolerance), with the flags that
/// AutoCAD writes:
/// - open: kSplinePlanar | kSplineFitMethod and the bit of the knots (1064,
///   1096, 1160, as K1–K3 of autocad-spline-a-mano);
/// - closed without a start tangent (the periodic spline of the new SPLINE):
///   also kSplineClosed, kSplinePeriodic and bit 2048 (3115 with Chord, F2 of
///   autocad-spline-cv-a-mano);
/// - closed with a start tangent (the old SPLINE): 1067, as S6–S8 of
///   autocad-spline-passaggi; the end tangent is the start one.
/// std::nullopt when solid-space refuses the data (fewer than two points,
/// three for a closed one, two consecutive equal points, values beyond its
/// domain).
[[nodiscard]] std::optional<Spline> fittedSpline(const FitInput& fit, double z = 0.0);

/// The fit data of a spline that keeps them (kSplineFitMethod and fit
/// points), for SPLINEDIT: points, knot method from the bits, tangents,
/// closed from kSplineClosed, tolerance (0 without fitTolerance and with
/// AutoCAD's conventional 1e-10 when the effective tolerance was 0). The
/// effective tolerance is carried separately: a user-entered positive 1e-10
/// remains positive and is never confused with that conventional group 44.
/// std::nullopt for a spline without fit points.
[[nodiscard]] std::optional<FitInput> fitInputOf(const Spline& spline);
```

- La tolleranza diversa da 0 segue D3: la curva passa entro la tolleranza dai
  punti, con i punti di controllo del metodo di solid-space; `fitTolerance` è
  quella data, come F1 (`44` 0,7), e 1e-10 con tolleranza 0, come S1.
- **D11** ([DECISIONI.md](../../DECISIONI.md), 2026-12-02): con tolleranza
  effettiva diversa da 0, compreso `1e-10` scritto dall'utente, `fittedSpline`
  mette `fitByTecnigrafo` (il campo
  di PT5), e PT8 la scrive senza punti di passaggio: rileggendo il DXF AutoCAD
  rifarebbe i punti di controllo dai punti di passaggio con il suo metodo
  (`autocad-spline-tolleranza`), e la curva cambierebbe. Nella sessione i dati
  di passaggio restano, per `SPLINEDIT`.

### 2. Il comando

`SPLINE` con *Method* *Fit* (PT10 ha il metodo *CV* e il messaggio `The Fit
method is not available yet.`, che qui si toglie), con le richieste della
cronologia di LT 2026 (`autocad-spline-cv-a-mano`, F1–F4):

- `Current settings: Method=Fit   Knots=Chord`, poi `Specify first point or
  [Method/Knots/Object]:` come in PT10 (*Object* resta fuori: la parola non si
  accetta, ADR 0059, punto 9); *Knots* `Enter knot parameterization
  [Chord/Square root/Uniform] <Chord>:`, che riscrive la riga `Current
  settings`.
- Il secondo punto: `Enter next point or [start Tangency/toLerance]:`; il
  terzo `Enter next point or [end Tangency/toLerance/Undo]:`; dal quarto
  `Enter next point or [end Tangency/toLerance/Undo/Close]:`.
- *toLerance*: `Specify fit tolerance <0.0000>:` (la `<…>` è quella corrente
  della spline), poi la domanda del punto si ripete.
- *start Tangency* e *end Tangency*, come la prova a mano in LT 2026
  ([dxf-di-prova.md](dxf-di-prova.md), «Ramo registrato a mano»):
  - *start Tangency*: `Specify start tangent:`, poi di nuovo `Enter next point
    or [start Tangency/toLerance]:` (la tangente si può ridare);
  - *end Tangency*: `Specify end tangent:`, e il comando **finisce** con la
    spline;
  - la tangente iniziale è la direzione dal primo punto di passaggio verso il
    punto dato, quella finale dall'ultimo punto di passaggio verso il punto
    dato (la direzione in cui la curva arriva), tutte e due come versori
    (`hypot`), come i gruppi 12 e 13 dei file (S2–S4) e come `FitData` di
    solid-space. Nella sessione AutoCAD usa per la tangente iniziale il
    vettore non normalizzato (la curva cambia finché il file non si
    riapre); Tecnigrafo dà la curva che AutoCAD mostra dopo la riapertura,
    che rifà la spline dai punti di passaggio con i versori del file (D7,
    D11).
- *Close* chiude e finisce; *Undo* toglie l'ultimo punto; Invio finisce. Con
  meno di due punti (tre per *Close*) non nasce niente.
- L'anteprima è `fittedSpline` dei punti dati più il puntatore; se
  solid-space la rifiuta, la spezzata dei punti.
- Il risultato è una `SPLINE` nuova, in una transazione `Spline`, con le
  proprietà correnti; *Knots* resta per la `SPLINE` successiva (`SPLKNOTS`,
  in `CommandDefaults`, già di PT10).
- Se alla conclusione ci sono punti sufficienti ma `fittedSpline` rifiuta i
  dati, il comando segnala l'operazione non riuscita e non crea l'entità. Una
  tangente nulla è passata alla diagnosi, mai normalizzata dividendo per zero.

## Regole della tappa che valgono qui

- **D3**: con tolleranza i riferimenti controllano la distanza dai punti di
  passaggio, non i punti di controllo; qui RT14 controlla il resto dei dati di
  F1, e la distanza la controlla RT16 (prova a secco).
- **D7**, **D11** e **D14**: con *Square root* o *Uniform*, con una tolleranza
  diversa da 0 e chiusa senza tangente (3115), la spline si scrive senza punti
  di passaggio (PT8); nella sessione restano, per `SPLINEDIT`.
- Testi in inglese dalla cronologia di LT 2026, con le parole chiave di AutoCAD.
- File comuni: `core/src/solid_space_bridge.*`, `core/CMakeLists.txt`,
  `tests/CMakeLists.txt`.

## Test richiesti

- `spline_fit_test.cpp`: `fittedSpline` dà K1–K3 (segnali, nodi, punti di
  controllo entro l'errore di solid-space), S2 con le due tangenti, F2 chiusa
  (3115), S6 chiusa con tangente (1067), F1 con tolleranza (passa entro 0,7);
  `fitInputOf` andata e ritorno; i dati rifiutati; `fitByTecnigrafo` acceso
  solo con una tolleranza effettiva diversa da 0; distingue il gruppo 44
  convenzionale `1e-10` da `1e-10` inserito dall'utente, anche nell'andata e
  ritorno di `fitInputOf`.
- `spline_command_test.cpp`: le sequenze di F1–F4; *Undo*; *Close*; le due
  tangenti con la sequenza della prova a mano (20,20; T 10,40; 40,30; 60,10;
  T 90,30), che finisce con *end Tangency*; Invio dopo un punto (niente); Esc
  a metà; la conclusione con `(0,0),(10,0),(10,0)` non crea entità e segnala
  il rifiuto; una tangente nulla non produce `NaN`.

## Fatto quando

- I casi di RT14 passano.
- La CI è verde.

## Prova a secco dei riferimenti

```text
# casi/spline/passaggi/script.tgs
SPLINE
M
F
216.5,129.8
248.1,138.6
281.7,131.2
268.4,166.3
227.9,163.1
C
SPLINE
K
S
13.6,193.1
29.4,219.8
42.7,196.5
63.2,224.7
79.1,198.3

```

L'ordine è quello della cronologia di `autocad-spline-cv-a-mano`: prima F2
(*Chord*, il metodo all'avvio), poi F3 con *Knots* *Square root*. Righe da
controllare: le due `SPLINE` del rapporto con i dati di F2 e F3 di
`autocad-spline-cv-a-mano.dxf` letti con l'oracolo (F2 con 3115; F3 con i
punti di passaggio nel modello, che il file non ha per D7); la cronologia con
`Current settings: Method=Fit   Knots=Chord` alla seconda `SPLINE` prima di
*Knots*, e `Knots=Square root` dopo; in un caso a parte la riscrittura in DXF
(F2 e F3 senza punti di passaggio, D14 e D7). Altri casi: F1 con *toLerance*
dato al terzo punto, come la cronologia (segnali, nodi, punti di passaggio e
`44` 0,7; i punti di controllo no, D3), F4, K1, S2 con le tangenti. La
distanza di F1 dai punti di passaggio (D3) la controlla RT16 insieme a F13,
perché la domanda `distance` sulla spline arriva con PT13, che PT14 non
aspetta.

- **Strumenti:** righe di `main`; la riga `SPLINE` del rapporto (PT7) e
  dell'oracolo (PT2).
- **Dipendenze:** PT10 (il comando), PT8 (la scrittura); `main` per il resto.
- **Fonte:** `autocad-spline-cv-a-mano` (F1–F4, la cronologia in inglese),
  `autocad-spline-a-mano` (K1–K3), `autocad-spline-passaggi` (S2–S8);
  punti di controllo e nodi dall'archivio dei casi di solid-space per
  `spline_fit.hpp`, che li confronta con questi file.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** ADR 0059, punti 1 e 5; D3, D7, D11, D14.
