# [0.8.6-PT17] `core` e `cmd`: `DIVIDE` e `MEASURE`

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.6-RT17]` (#…), agente claude
- **Dipende da:** PT14, RT17
- **Modulo:** `core` (i punti) e `cmd` (i comandi)
- **Da leggere:** `core/include/tg/core/spline.hpp` e `ellipse.hpp` (lunghezza e punto a una
  distanza di solid-space); `arc_length.hpp` di solid-space;
  `cmd/src/commands/insert_command.cpp`;
  [REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 3, punto 9; la
  cronologia di `autocad-punti`

## File

- `core/include/tg/core/stations.hpp`, `core/src/stations.cpp`
- `cmd/include/tg/cmd/commands/divide_measure_commands.hpp`,
  `cmd/src/commands/divide_measure_commands.cpp`
- `tests/core/stations_test.cpp`, `tests/cmd/divide_measure_commands_test.cpp`

## Cosa fare

1. **I punti sulla curva:**

   ```cpp
   /// A point along a curve and the direction of the curve there.
   struct Station {
       Vec2 point;
       double angle{0.0};  ///< radians, of the tangent
   };
   /// The points that divide the entity into `count` equal parts, ends left
   /// out; on a closed curve its start is the first. std::nullopt for a type
   /// DIVIDE refuses. Precondition: count >= 2.
   [[nodiscard]] std::optional<std::vector<Station>> divisionPoints(const Entity& entity,
                                                                    int count);
   /// The points at every multiple of `length` from the end `from`, as far as
   /// the curve goes.
   [[nodiscard]] std::optional<std::vector<Station>> measurePoints(const Entity& entity,
                                                                   double length, EntityEnd from);
   ```

   Linee, archi, cerchi e polilinee con le lunghezze di `core`; ellissi e spline
   con `length()` e il punto a una distanza di solid-space. Ogni distanza si
   calcola come `k · L / n` o `k · lunghezza`, mai sommando.
2. **`DIVIDE`** (alias `DIV`): un oggetto, il numero di parti (da 2 a 32767) o
   *Block*.
3. **`MEASURE`** (alias `ME`): un oggetto, la lunghezza del tratto o *Block*. Si
   parte dall'estremo più vicino al clic, con la regola di `LENGTHEN`; una curva
   chiusa parte dal suo inizio, un cerchio dall'angolo 0.
4. ***Block*:** il nome di un blocco del disegno, poi se allinearlo alla curva: con
   *Yes* l'inserimento ruota con la tangente.
5. Punti e inserimenti prendono le proprietà correnti e l'ordine lungo la curva. Un
   passo `Divide` o `Measure`. Più di 32767 punti si rifiutano prima di
   cominciare.

## Regole della tappa che valgono qui

- Richieste e messaggi in inglese, dalla cronologia di `autocad-punti` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- Un punto finale che cade sull'estremo entro l'errore della lunghezza
  (`MEASURE` 10 su una linea lunga 30) si comporta come nel disegno di prova.
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- `DIVIDE` di linea, arco, cerchio, polilinea aperta e chiusa con archi, ellisse,
  arco d'ellisse, spline aperta e chiusa; 2 parti; 1 e 32768 rifiutate.
- `MEASURE` dai due estremi, con un tratto più lungo dell'oggetto, con uno che lo
  divide esattamente; blocco allineato e no; testo rifiutato.

## Fatto quando

- I casi di RT17 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/divide/curve/script.tgs
CIRCLE
0,0
10
DIVIDE
10,0
4
!report
```

Righe da controllare: i quattro `POINT`, dal punto a 0°.

- **Strumenti:** le domande di PT13.
- **Dipendenze:** PT14; la fonte `autocad-punti`.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** REGOLE-NUMERICHE.md, sezione 3, punto 9.
