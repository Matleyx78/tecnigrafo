# [3.0-PT7] `schematic`: fogli, colonne e cornici di posizione

- **Tappa:** 3.0 — [piano](../3.0-modello-degli-schemi.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[3.0-RT7]` (#…), agente claude
- **Dipende da:** PT6, RT7
- **Modulo:** `schematic`
- **Da leggere:** [ADR 0066](../../adr/0066-modello-degli-schemi.md), punto 9; [PT4](PT4-scheletro-e-domande.md);
  [REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 3, punti 14 e 15

## File

- `schematic/include/tg/schematic/sheet.hpp`, `schematic/src/sheet.cpp`
- `schematic/questions/sheet_questions.cpp`
- `tests/schematic/sheet_test.cpp`

## Cosa fare

1. **I fogli:** i simboli con ruolo `Sheet`. L'area è il rettangolo fra `TG_AREA1` e
   `TG_AREA2` portati nel disegno, ordinati per coordinata. Mancano, coincidono o danno
   un'area nulla: avviso `bad-sheet`, e il foglio non c'è. Un cartiglio ruotato di un
   angolo che non è un multiplo di 90° dà lo stesso avviso.
2. **La colonna:** l'area divisa in `TG_COLUMNS` parti uguali, da sinistra a destra **nel
   verso del cartiglio** (con una rotazione di 90° le colonne corrono in verticale). La
   prima ha il numero `TG_FIRST_COLUMN`. Valori mancanti o vuoti: 10 e 0. Un valore
   scritto ma non valido (non intero, o `TG_COLUMNS` minore di 1) vale come mancante, con
   l'avviso `bad-sheet`, e il foglio resta. Sul confine vale quella a destra; sull'ultimo
   bordo, l'ultima.
3. **Le cornici:** le polilinee chiuse sul layer `TG_LOCATIONS` (nome senza distinguere le
   maiuscole) che contengono il punto base di un simbolo `LocationLabel`. Con più
   etichette vale quella con l'handle più basso. Una cornice senza etichetta, o
   un'etichetta senza cornice, si ignora: può essere un riquadro qualunque.
4. **Dov'è un punto:**

   ```cpp
   struct Position {
       std::optional<std::size_t> sheet;  ///< index in SheetSet::sheets
       std::optional<int> column;
       std::string plant, location;       ///< of the frame, then of the sheet
   };
   [[nodiscard]] Position positionOf(const SheetSet& sheets, std::size_t drawing,
                                     const core::Vec2& point);
   ```

   Vale la cornice più interna, cioè quella di area minore; ciò che la cornice non dice
   (di solito `=`) lo dà il foglio.
5. **Avvisi:** `duplicate-sheet` per numero, `=` e `+` uguali, in tutto l'insieme;
   `outside-sheets` per un simbolo con dominio fuori da ogni foglio, solo nei disegni che
   ne hanno.

## Regole della tappa che valgono qui

- Il file delle domande di questo passo dichiara realizzati i suoi tipi di avviso
  ([PT4](PT4-scheletro-e-domande.md), sezione 4): prima `sch-warnings` non li sa chiedere.
- Il punto dentro una polilinea, archi compresi: la distanza da una regione piena
  (`generated.hpp`) è 0 dove è piena. Non si riscrive un altro calcolo.

## Test richiesti

- Due fogli affiancati in un disegno, un foglio per disegno, nessun foglio.
- Cartiglio con scala 0,5 e ruotato di 90°; punto sul confine fra due colonne e sui bordi.
- `TG_COLUMNS` `0`, `-3`, `otto`, `8` e assente: colonne, avvisi, e il foglio c'è sempre.
- Cornice a L, cornici una dentro l'altra, cornice con `TG_PLANT`.

## Fatto quando

- I casi di RT7 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/schemi/fogli/domande.tgq
D = DXF source=schemi-elettrico
S = SCHEMATIC D
? sch-sheets S -> …
? sch-place S D 98,150 -> …
? sch-place S D 0,0 -> …
? sch-warnings S kinds=duplicate-sheet,outside-sheets,bad-sheet -> …
```

- **Strumenti:** le domande annunciate da PT4.
- **Dipendenze:** PT6 per i simboli; il disegno `schemi-elettrico` (piano, sezione 5). Colonne e cornici si provano anche a mano, con `LWPOLYLINE … layer="TG_LOCATIONS"`.
- **Risposte condivise:** nessuna: le domande sono nuove, e gli avvisi si chiedono con `kinds=`.
- **Regole già scritte:** il cartiglio `TG_SHEET_A3`: area da (20, 10) a (410, 287), 10 colonne da 39 mm.
