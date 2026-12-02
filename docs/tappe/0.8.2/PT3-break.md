# [0.8.2-PT3] `core` e `cmd`: `BREAK` su linee, archi, cerchi e polilinee

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.2-RT3]` (#…), agente claude, fascia leggera
- **Dipende da:** PT1 (revisione delle interfacce), RT3
- **Modulo:** `core` (la funzione) e `cmd` (il comando), più i loro test
- **Da leggere:** [ADR 0060](../../adr/0060-curve-nei-comandi-di-modifica.md),
  punti 5 e 8; [ADR 0035](../../adr/0035-taglio-offset-raccordi-unione.md),
  punti 5, 22 e 23; [ADR 0031](../../adr/0031-modifiche-alle-entita.md)
  (identità dei pezzi); [ADR 0036](../../adr/0036-tolleranze-di-tecnigrafo.md),
  punto 5; [REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 1, punto
  8, sezione 2, punto 8, e sezione 3, punto 8 (la regola N1);
  `core/include/tg/core/curve_parts.hpp` (`partOf`, `PartCourse`),
  `core/include/tg/core/intersections.hpp` (`nearestPosition`),
  `core/include/tg/core/proximity.hpp` (`closestPoint`),
  `cmd/src/commands/trim_extend_commands.cpp` (come `TRIM` sostituisce un
  oggetto con i suoi pezzi); le cronologie di `autocad-curve-modifica` e di
  `autocad-break-lengthen` ([dxf-di-prova.md](dxf-di-prova.md)); la scheda
  sorella [PT4](PT4-lengthen.md); più avanti PT22 estende lo stesso comando
  alle ellissi e alle spline

## File

- `core/include/tg/core/break.hpp`, `core/src/break.cpp` (nuovi);
  `core/include/tg/core/intersections.hpp` (solo il commento di
  `nearestPosition`)
- `cmd/include/tg/cmd/commands/break_command.hpp`,
  `cmd/src/commands/break_command.cpp` (nuovi)
- `cmd/src/builtin_commands.cpp`, `cmd/CMakeLists.txt`, `core/CMakeLists.txt`
  (file comuni)
- `tests/core/break_test.cpp`, `tests/cmd/break_command_test.cpp` (nuovi),
  `tests/CMakeLists.txt` (file comune)

## Cosa fare

1. **La funzione** (ADR 0060, punto 5):

   ```cpp
   enum class BreakOutcome : std::uint8_t {
       Done,      ///< `pieces` holds what stays, in order along the entity
       Refused,   ///< nothing changes; `message` says why, as AutoCAD
       NotHandled ///< the type is not one of BREAK's (an ellipse, a spline, a text…)
   };
   struct BreakResult {
       BreakOutcome outcome{BreakOutcome::NotHandled};
       std::vector<Entity> pieces;  ///< 0, 1 or 2 entities, with Done
       std::string message;         ///< with Refused
   };
   /// BREAK of a Line, Arc, Circle or Polyline between `first` and `second`,
   /// each brought onto the entity with Tecnigrafo's projection
   /// (closestPoint, nearestPosition; docs/adr/0060, point 5). `second ==
   /// first`, bit for bit, is "@": the entity splits at one point.
   [[nodiscard]] BreakResult breakEntity(const Entity& entity, const Vec2& first,
                                         const Vec2& second, const ToleranceRule& rule);
   ```

   - **Linea, arco, polilinea aperta:** i due punti si ordinano lungo l'oggetto
     con la regola N1 (per segmento, poi per stazione; a stazioni uguali come
     `@`); restano il pezzo dall'inizio al primo punto e quello dal secondo
     alla fine, ciascuno con `partOf` (`PartCourse::Direct`). Un pezzo vuoto o
     degenere per la regola delle tolleranze non resta (REGOLE-NUMERICHE.md,
     sezione 1, punto 8): un punto su un estremo accorcia l'oggetto e basta.
     Con `@` i due pezzi si toccano nel punto.
   - **Cerchio:** resta l'arco antiorario dal secondo punto al primo (si toglie
     il tratto antiorario dal primo al secondo; DECISIONI.md, 2026-11-21,
     «Curve della 0.8.2», punto 2), con `partOf` dal secondo al primo e il
     `PartCourse` dall'ordine delle due stazioni della regola N1
     (`AcrossStart` quando il primo viene prima del secondo); due punti
     con la stessa stazione, `@` compreso, danno `Refused` con `Arc cannot be
     full 360 degrees` (`autocad-break-lengthen`, B14).
   - **Polilinea chiusa:** il verso è dato dal segno dell’area orientata,
     calcolata con la formula dei lacci più i segmenti circolari dei bulge:
     positiva è antioraria, negativa oraria; se è zero vale il verso di
     memorizzazione. Si toglie il tratto antiorario dal primo al secondo punto
     e resta una polilinea aperta nel verso di partenza, con `partOf`
     (`PartCourse::AcrossStart` quando il tratto che resta passa il vertice 0).
     Due punti con lo stesso posto di taglio per N1 (stesso segmento e stessa
     stazione dopo la forma canonica), `@` compreso, danno `Refused` con
     `Cannot break a closed, periodic curve at only one point.` e niente
     cambia.
   - Prima dell’ordine e di `partOf`, una posizione `AtEnd` su un vertice
     interno si rende canonica come `AtStart` del segmento seguente, con lo
     stesso punto; vale anche alla giunzione col vertice 0 di una chiusa. Una
     polilinea senza segmenti dà `NotHandled`; il comando scrive `Object can't
     be broken` e non cambia il disegno. Se un pezzo richiesto da `partOf` è
     `NotRepresentable`, l’intera operazione dà `Refused`: non equivale a un
     pezzo vuoto e nessuna entità cambia.
   - Gli altri tipi: `NotHandled`. Le ellissi e le spline arrivano con PT22.
   - Il commento di `nearestPosition` (`intersections.hpp`) dice che la usano
     solo `TRIM` ed `EXTEND`: si aggiunge `BREAK`, senza cambiare la funzione.
   - Ogni altra proprietà dei pezzi resta quella dell'oggetto, come `partOf`
     la dà (larghezze interpolate comprese).
2. **Il comando `BREAK`** (alias `BR`), con le richieste della cronologia:
   `Select object:` (domanda `Object`), poi `Specify second break point or
   [First point]:`; con *First point* (`F`) `Specify first break point:` e
   `Specify second break point:`. Senza *First point* il primo punto è quello
   del clic sull'oggetto. `@` alla domanda del secondo punto è lo stesso punto
   del primo, bit per bit.
3. **Nel disegno:** in una transazione `Break`, il primo pezzo prende il posto
   dell'oggetto (stesso id e proprietà), il secondo si aggiunge dopo, con le
   stesse proprietà, come i due pezzi di `TRIM`; senza pezzi l'oggetto si
   cancella. `Refused` scrive il messaggio e non cambia niente; `NotHandled`
   scrive `Object can't be broken` (B15, un testo) e torna a `Select
   object:`.
4. Il comando entra nel catalogo dei comandi (descrizione, come gli altri di
   `builtin_commands.cpp`); icona e voci di menu le fa PT28.

## Regole della tappa che valgono qui

- Testi e messaggi in inglese, dalla cronologia di AutoCAD (ADR 0035, punto
  22).
- I due punti si proiettano con la proiezione di Tecnigrafo, come il clic di
  `TRIM`, e si ordinano con la regola N1 (REGOLE-NUMERICHE.md, sezione 3,
  punto 8; decisione D6 del piano); nessuna
  soglia nuova.
- File comuni: `cmd/src/builtin_commands.cpp`, `cmd/CMakeLists.txt`,
  `core/CMakeLists.txt`, `tests/CMakeLists.txt`; ognuno aggiunge solo le sue
  righe, in ordine alfabetico, e chi arriva dopo si aggiorna.

## Test richiesti

- `break_test.cpp`: le sette `BREAK` di `autocad-curve-modifica` su linea,
  arco, cerchio e polilinea; `@` su una linea e su un arco; un punto su un
  estremo; i due punti in ordine inverso; il cerchio con lo stesso punto
  rifiutato; la polilinea chiusa nei due versi; una polilinea con larghezze;
  `(0,0) → (10,0) → (10,10)` tagliata da `(10,0)` a `(10,5)`, per la
  canonicalizzazione del vertice interno; la giunzione al vertice 0 di una
  chiusa e la polilinea col solo vertice `(3,4)`, tagliata in `(3,4)` con `@`,
  che dà `NotHandled`, scrive `Object can't be broken` e resta invariata; un
  `NotRepresentable`, che rifiuta senza cancellare né conservare solo l’altro
  pezzo; il quadrato chiuso `(0,0),(10,0),(10,10),(0,10)` con `(5,0)` due
  volte, con `@`, con i clic distinti `(5,1)` e `(5,-1)` che si proiettano
  entrambi alla stazione 5 del segmento 0, e con lo stesso vertice indicato
  come fine di un segmento e inizio del seguente, sempre rifiutato col
  messaggio deciso e invariato; la chiusa autointersecante
  `(0,0),(10,10),(0,10),(10,0)`, con `(8,10)` e `(8,0)`, che ad area zero
  lascia `(8,0),(0,0),(10,10),(8,10)`; inoltre una chiusa con area positiva,
  una con area negativa e una con bulge, per i tre rami della regola del verso.
- `break_command_test.cpp`: le due sequenze, con e senza *First point*; un
  oggetto che non si spezza; `U` dopo `BREAK`.

## Fatto quando

- I casi di RT3 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/break/autocad/script.tgs
OPEN
ingresso.dxf
BREAK
40,500
F
20,500
35,500
BREAK
140,505
F
140,505
130,515
BREAK
73.1,305.4
@
```

Righe da controllare: le entità dopo ogni `BREAK` (con il primo e il secondo
pezzo, id e proprietà), con i valori di `autocad-curve-modifica.dxf` letti con
l'oracolo per le prime due; il terzo caso (`@` sull'arco BK2) con i due archi
di BK2 di `autocad-spline-cv-a-mano.dxf` (*First point* e lo stesso punto due
volte, che divide come `@` secondo la regola N1); la cronologia con le
richieste. **B3–B6 di `autocad-break-lengthen` non sono riferimenti**: nella
console `@` cancella un pezzo (dxf-di-prova.md, «Nei file pubblicati dopo il
piano»).

- **Strumenti:** righe normali su `main` (`OPEN`, punti, `@`, le entità nel
  rapporto); `entity` dell'oracolo. RT3 aggiunge le fonti di tutta la tappa
  (piano, «Fonti dei riferimenti»: i nove DXF della #921 e quelli che
  mancano), in un file di sorgenti in `tests/verifica/sorgenti/`, e scrive l'`ingresso.dxf` con le entità di
  partenza prese dai file (le stesse delle ricette).
- **Dipendenze:** nessuna: linee, archi, cerchi e polilinee sono su `main`.
- **Fonte:** `autocad-curve-modifica.dxf` (y 500), `autocad-break-lengthen.dxf`
  (tranne B3–B6) e BK1–BK4, BP1–BP4 di `autocad-spline-cv-a-mano.dxf`, con le
  loro cronologie; i messaggi da `autocad-break-lengthen`.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** ADR 0035, punto 5 (proiezione di Tecnigrafo); la
  REGOLE-NUMERICHE.md, sezione 3, punto 8 (N1);
  REGOLE-NUMERICHE.md, sezione 2, punto 8 (angoli dei pezzi d'arco).
