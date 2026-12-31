# [3.0-PT10] `schematic`: potenziali, numeri di filo e rimandi di foglio

- **Tappa:** 3.0 — [piano](../3.0-modello-degli-schemi.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[3.0-RT10]` (#…), agente codex
- **Dipende da:** PT9, RT10
- **Modulo:** `schematic`
- **Da leggere:** [ADR 0066](../../adr/0066-modello-degli-schemi.md), punto 10; [PT4](PT4-scheletro-e-domande.md);
  [PT8](PT8-collegamenti.md)

## File

- `schematic/include/tg/schematic/potential.hpp`, `schematic/src/potential.cpp`
- `schematic/questions/potential_questions.cpp`
- `tests/schematic/potential_test.cpp`

## Cosa fare

1. **I tipi:**

   ```cpp
   struct Potential {
       std::string name;               ///< empty when no label gives one
       std::vector<std::size_t> nets;  ///< in order
   };
   struct PotentialSet {
       std::vector<Potential> potentials;       ///< every net is in exactly one
       std::vector<std::string> wireNumbers;    ///< one per net, empty without
       /// The folio references joined: the symbols of the exit and the entry.
       std::vector<std::pair<std::size_t, std::size_t>> folioPairs;
   };
   ```

2. **Le etichette** `PotentialLabel` e `WireLabel` stanno già in `Net::ports` del loro
   filo (PT8). Un'etichetta che non è in nessuno: `loose-label`. Una che è in
   più di uno: `ambiguous-label`, e non dà né nome né numero a nessuno.
3. **Il dominio di un'etichetta** è quello del filo che tocca.
4. **Si uniscono in un potenziale:** i collegamenti ai lati di un simbolo di un tipo in
   `passThroughClasses`; quelli con lo stesso `TG_SIGNAL`, su un'etichetta o su un rimando,
   **dello stesso dominio**, in tutto l'insieme. I nomi si confrontano esatti, senza
   distinguere le maiuscole.
5. **Il nome:** l'unico `TG_SIGNAL` del potenziale. Se sono due diversi,
   `joined-potentials`, e vale il primo in ordine.
6. **I rimandi di foglio:** ogni uscita va con le entrate dello stesso `TG_SIGNAL`. Più
   entrate per un'uscita vanno bene; due uscite, o nessuna corrispondenza, danno
   `unpaired-folio`.
7. **I numeri:** l'unico `TG_WIRE` del collegamento. Due diversi: `two-numbers`, e vale il
   primo. Lo stesso numero in due potenziali diversi dello stesso dominio:
   `repeated-number`. Nessun numero e nessun nome di potenziale: `unnumbered-wire`, solo
   nel dominio elettrico, cioè con `quantity` potenziale.

## Regole della tappa che valgono qui

- Il file delle domande di questo passo dichiara realizzati i suoi tipi di avviso
  ([PT4](PT4-scheletro-e-domande.md), sezione 4): prima `sch-warnings` non li sa chiedere.
- Un simbolo di terra non dà un nome e non unisce niente oltre al suo collegamento: lo
  `0V` collegato a una terra non è `joined-potentials`.
- Un numero uguale ai due lati di un morsetto non è un avviso.
- PT8 resta com'è: se per il punto 2 serve una modifica a `net.cpp`, è un buco da
  segnalare.

## Test richiesti

- Morsetto fra due fili con numeri diversi, uguali e senza; due morsetti in fila.
- `+24V` su due fogli senza rimandi; un rimando con due entrate; uno senza.
- Un `TG_WIRE` e un `TG_SIGNAL` su un incrocio senza punto: `ambiguous-label`, nessun
  potenziale unito.
- `0V` collegato a una terra, e un'altra terra con l'etichetta `PE`: nessun avviso.
- `L1` elettrico e `L1` pneumatico; un fusibile fra due fili.

## Fatto quando

- I casi di RT10 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/schemi/potenziali/domande.tgq
D = DXF source=schemi-elettrico
S = SCHEMATIC D
? sch-potentials S -> …
? sch-warnings S kinds=loose-label,ambiguous-label,unnumbered-wire,two-numbers,repeated-number,joined-potentials,unpaired-folio -> …
```

- **Strumenti:** le domande annunciate da PT4.
- **Dipendenze:** `schemi-elettrico`; PT9.
- **Risposte condivise:** nessuna: PT8 esclude già le etichette da `sch-nets` e da `loose-wire`.
- **Regole già scritte:** `TG_SIGNAL` dei rimandi della libreria (`TG_EL_FOLIO_OUT`, `TG_EL_FOLIO_IN`).
