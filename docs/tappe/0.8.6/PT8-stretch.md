# [0.8.6-PT8] `core` e `cmd`: `STRETCH`

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.6-RT8]` (#…), agente codex, fascia forte
- **Dipende da:** PT1, PT4, RT8
- **Modulo:** `core` (la funzione) e `cmd` (il comando e la selezione)
- **Da leggere:** `core/include/tg/core/grips.hpp` e `generated.hpp` (`moveGripIn`,
  `transformedIn`); `cmd/src/command_runner.cpp` (`selectionClick`);
  [ADR 0032](../../adr/0032-richieste-di-oggetti-e-sequenze-degli-script.md),
  punto 3; [ADR 0047](../../adr/0047-quote-e-stili-di-quota.md) (rigenerare una
  quota); la cronologia e i disegni di `autocad-stretch`

## File

- `core/include/tg/core/stretch.hpp`, `core/src/stretch.cpp`
- `cmd/include/tg/cmd/commands/stretch_command.hpp`,
  `cmd/src/commands/stretch_command.cpp`
- `cmd/include/tg/cmd/input.hpp`, `cmd/src/command_runner.cpp` (le finestre della
  selezione)
- `tests/core/stretch_test.cpp`, `tests/cmd/stretch_command_test.cpp`

## Cosa fare

1. **Le finestre.** `SelectionInput` riceve
   `std::vector<core::BBox> crossings`: i rettangoli a intersezione con cui la
   selezione è stata costruita, nell'ordine. Gli altri comandi li ignorano.
2. **La domanda.** `STRETCH` (alias `S`) chiede **sempre** gli oggetti, con una
   domanda `Selection` sua: una selezione già fatta non ha finestre. Vale solo la
   finestra a intersezione, con il mouse o con `C` (decisione D8); un oggetto
   scelto in un altro modo si **sposta** intero, un oggetto tolto resta fermo.
3. **La funzione:**

   ```cpp
   /// `record` stretched by `offset` (docs/tappe/0.8.6/PT8-stretch.md): the
   /// definition points inside one of `windows`, borders included, move; the
   /// others stay. With every point inside, or without windows, the entity
   /// moves as a whole. The entity unchanged when no point is inside.
   [[nodiscard]] TransformOutcome stretchedIn(const Document& document,
                                              const EntityRecord& record,
                                              std::span<const BBox> windows,
                                              const Vec2& offset);
   ```

4. **I punti di ogni tipo:**

   | Tipo | Punti che si muovono |
   |---|---|
   | linea | i due estremi |
   | arco | i due estremi; la freccia (distanza dell'arco dalla corda) resta |
   | polilinea | i vertici, con bulge e larghezze invariati |
   | `SOLID` | i quattro vertici |
   | cerchio, ellisse intera | si sposta se il centro è dentro, altrimenti niente |
   | arco d'ellisse, spline | come registrato in `autocad-stretch` |
   | testo, `MTEXT`, `ATTDEF`, inserimento | si sposta se il punto d'inserimento è dentro |
   | quota | i punti di definizione; la quota si rigenera, misura compresa |
   | retino | come registrato in `autocad-stretch` |

   Un risultato degenere (due estremi uguali) si comporta come registrato.
5. **Il comando:** punto base o *Displacement*, secondo punto o Invio (il primo
   punto è lo spostamento), con l'anteprima. Un passo di annullamento `Stretch`.
   Layer bloccati come gli altri comandi.

## Regole della tappa che valgono qui

- **Tipi che non conosce:** la visita ha un ramo generico, che lascia l'entità com'è. Così PT3, che
  aggiunge tre tipi nello stesso periodo, compila senza toccare questo file.
- Richieste e messaggi in inglese, dalla cronologia di `autocad-stretch` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- «Dentro» comprende il bordo, con confronti esatti, come
  `selectInRectangle`.
- L'identità degli oggetti resta
  ([ADR 0031](../../adr/0031-modifiche-alle-entita.md), punto 5).
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- Ogni riga della tabella con il punto dentro, fuori e sul bordo; due finestre
  separate sullo stesso oggetto; un oggetto aggiunto con un clic; uno tolto con
  `Shift`; una polilinea chiusa con due vertici dentro; un arco con un estremo.
- La selezione già fatta non salta la domanda; annulla e ripeti; Esc.
- Tutti gli altri comandi con selezione restano uguali.

## Fatto quando

- I casi di RT8 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/stretch/polilinea-e-quota/script.tgs
OPEN
ingresso.dxf
STRETCH
C
60,-10
120,40

100,0
130,0
!report
```

Domande: `entity`, `bbox` e `length` di ogni oggetto, `~measurement` della quota.

- **Strumenti:** righe normali e domande su `main`.
- **Dipendenze:** la fonte `autocad-stretch`; `ingresso.dxf` lo scrive RT8 con le
  entità di partenza della ricetta.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** la selezione scritta (ADR 0032, punto 4), i messaggi
  `n found`.
