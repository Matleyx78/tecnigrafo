# [0.8.6-PT8] `core` e `cmd`: `STRETCH`

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.6-RT8]` (#…), agente codex, fascia forte
- **Dipende da:** PT1, PT4, PT10, RT8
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

1. **Le finestre.** Ogni oggetto porta la **sua** finestra: quella a intersezione
   che lo ha aggiunto alla selezione. `SelectionInput` riceve

   ```cpp
   /// Parallel to ids, or empty: the crossing window that added each object,
   /// if one did. Only STRETCH reads it.
   std::vector<std::optional<core::BBox>> crossings;
   ```

   Una seconda finestra su un oggetto già scelto non conta (`1 found (1
   duplicate), 1 total`): in `autocad-stretch`, G1, si muove solo l'estremo della
   prima. Un oggetto tolto e aggiunto di nuovo prende la finestra nuova.
2. **La domanda.** `STRETCH` (alias `S`) scrive `Select objects to stretch by
   crossing-window or crossing-polygon...` e chiede gli oggetti. Vale solo la
   finestra a intersezione, con il mouse o con `C` (decisione D8); un oggetto
   scelto con un clic o con una finestra da sinistra a destra si **sposta** intero,
   un oggetto tolto resta fermo. **Una selezione già fatta salta la domanda**, come
   negli altri comandi, e i suoi oggetti si spostano interi, anche se era fatta con
   una finestra a intersezione (G5).
3. **La funzione:**

   ```cpp
   /// `record` stretched by `offset` (docs/tappe/0.8.6/PT8-stretch.md): the
   /// definition points inside `window`, borders included, move; the others
   /// stay. With every point inside, or without a window, the entity moves as
   /// a whole. The entity unchanged when no point is inside.
   [[nodiscard]] TransformOutcome stretchedIn(const Document& document,
                                              const EntityRecord& record,
                                              const std::optional<BBox>& window,
                                              const Vec2& offset);
   ```

4. **I punti di ogni tipo:**

   | Tipo | Punti che si muovono |
   |---|---|
   | linea | i due estremi |
   | arco | i due estremi, **con la freccia invariata** |
   | polilinea | i vertici; le larghezze restano, e un segmento curvo che cambia corda **tiene la freccia**, non il bulge |
   | `SOLID` | i quattro vertici |
   | cerchio, ellisse intera | si sposta se il centro è dentro, altrimenti niente |
   | arco d'ellisse | i due estremi, con l'affinità del punto 5 |
   | spline per punti di passaggio | i punti di passaggio; la curva si ricalcola come con il loro grip |
   | spline per vertici | i vertici di controllo |
   | testo, `MTEXT`, `ATTDEF`, inserimento | si sposta intero se il punto d'inserimento è dentro; un testo *Fit* o *Aligned* se lo è uno dei suoi due punti |
   | quota lineare, allineata, angolare | i punti di definizione; la quota si rigenera, misura compresa. La linea di quota passa ancora per il suo punto (gruppo 10), se è fuori; l'arco di un'angolare tiene il raggio |
   | quota radiale e diametrale | si sposta intera se è dentro uno dei suoi punti di definizione, anche se il cerchio resta fermo |
   | quota con dentro il solo testo | si sposta solo il testo, come con il suo grip (decisione D11); in AutoCAD lo segue la linea di quota |
   | retino | i punti del suo contorno, con le regole di linee, archi, ellissi e spline; origine e motivo restano (decisione D10) |

5. **La freccia invariata.** La distanza fra la corda e il punto medio dell'arco non
   cambia:
   - per un arco e per un segmento curvo il bulge nuovo è `bulge · L / L'`, con `L`
     e `L'` la corda prima e dopo: in `autocad-stretch`, C5, da 1 a `0,518364`. Non
     è la regola del grip, che fa passare l'arco per il suo medio di prima;
   - per un arco d'ellisse si orientano la corda vecchia e la nuova dallo stesso
     estremo corrispondente. Se un punto ha coordinata `s` lungo la corda vecchia
     e distanza con segno `h` sulla sua normale sinistra, la mappa gli dà
     coordinata `s · L' / L` lungo la corda nuova e distanza `h` sulla nuova
     normale sinistra. La componente normale si conserva senza scorrimento
     lungo la corda. L'ellisse trasformata la dà la funzione di `ellipse.hpp`.
     Per B4 dà centro `189,95358; 415,92791` e rapporto `0,2930339`, gli stessi
     del DXF.
6. **Degeneri.** Una linea i cui estremi vanno a coincidere resta, lunga zero, come
   in AutoCAD (A5). Un arco con gli estremi coincidenti non esiste: l'oggetto resta
   com'è, con `Cannot stretch that object.` (scritto da noi). Un segmento curvo di
   polilinea con la corda nulla prende bulge 0
   ([REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 2, punto 8).
7. **Il comando:** punto base o *Displacement*, secondo punto o Invio (il primo
   punto è lo spostamento), con l'anteprima. Un passo di annullamento `Stretch`.
   Layer bloccati come gli altri comandi.

## Regole della tappa che valgono qui

- **Tipi che non conosce:** la visita ha un ramo generico, che lascia l'entità com'è. Così PT3, che
  aggiunge tre tipi nello stesso periodo, compila senza toccare questo file.
- Richieste e messaggi in inglese, dalla cronologia di `autocad-stretch` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- **Retini:** in AutoCAD si stira solo quello associativo (F1), e quello non
  associativo resta fermo (F2). Qui si stirano tutti (decisione D10), perché quelli
  di Tecnigrafo nascono non associativi: F2 non è un riferimento.
- `Dimension disassociated.` di AutoCAD (E5) non si scrive: le nostre quote non sono
  associative ([ADR 0047](../../adr/0047-quote-e-stili-di-quota.md), punto 6).
- «Dentro» comprende il bordo, con confronti esatti, come
  `selectInRectangle`.
- L'identità degli oggetti resta
  ([ADR 0031](../../adr/0031-modifiche-alle-entita.md), punto 5).
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- Ogni riga della tabella con il punto dentro, fuori e sul bordo; due finestre
  sullo stesso oggetto (conta la prima) e su due oggetti diversi (ognuno la sua); un
  oggetto aggiunto con un clic; uno tolto con `Shift`; una polilinea chiusa con due
  vertici dentro; un arco con un estremo, anche oltre il mezzo giro; una linea che
  diventa lunga zero.
- La selezione già fatta salta la domanda e sposta gli oggetti interi; annulla e
  ripeti; Esc.
- Arco d'ellisse con corda da `(0,0)` a `(10,0)` portata da `(0,0)` a `(20,0)`:
  il punto `(5,3)` va in `(10,3)`. Si ottiene lo stesso risultato orientando
  entrambe le corde dagli estremi opposti. Verificare anche centro e rapporto
  di B4 con la corda che cambia direzione.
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

Righe da controllare, in `entities:` del rapporto (le domande non vedono un disegno
cambiato da uno script):

- la `LWPOLYLINE`: ogni `vertex=` e `bulge=`, con l'identificativo di prima;
- la `DIMENSION`: `origin1=`, `origin2=`, `line-point=`, `text-point=` e soprattutto
  `measurement=`, che dice che la quota si è rigenerata;
- in tutte e due `layer=` e `color=`, che non cambiano;
- `undo:` con il solo passo `Stretch`.

- **Strumenti:** righe normali su `main`.
- **Dipendenze:** la fonte `autocad-stretch`; `ingresso.dxf` lo scrive RT8 con le
  entità di partenza della ricetta, **senza** `POINT`, `XLINE` e `RAY`, che prova RT15.
- **Risposte condivise:** nessuna, perché `ingresso.dxf` non ha i tre tipi che PT13
  comincia a leggere.
- **Regole già scritte:** la selezione scritta (ADR 0032, punto 4), i messaggi
  `n found`.
