# [0.8.2-PT4] `core` e `cmd`: `LENGTHEN` su linee, archi e polilinee aperte

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.2-RT4]` (#…), agente claude, fascia leggera
- **Dipende da:** PT1 (revisione delle interfacce), RT4 (che dipende da RT3)
- **Modulo:** `core` (la funzione) e `cmd` (il comando), più i loro test
- **Da leggere:** [ADR 0060](../../adr/0060-curve-nei-comandi-di-modifica.md),
  punti 6 e 8; [ADR 0035](../../adr/0035-taglio-offset-raccordi-unione.md),
  punti 22 e 23; [ADR 0036](../../adr/0036-tolleranze-di-tecnigrafo.md),
  punti 5 e 6; [REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 1,
  punti 7 e 8, sezione 2, punti 1 e 8, e sezione 3, punti 1, 9 e 10 (le regole
  N2 e N3); `core/include/tg/core/curve_parts.hpp` (`partOf`, `extendTo`,
  `EntityEnd`), `core/include/tg/core/arc.hpp`, `line.hpp`, `polyline.hpp`
  (`length()`), `core/include/tg/core/math.hpp` (`normalizeAngle`, `sinCos`);
  `cmd/include/tg/cmd/command.hpp` (`CommandDefaults`); le cronologie di
  `autocad-curve-modifica` e `autocad-break-lengthen`
  ([dxf-di-prova.md](dxf-di-prova.md)); la scheda sorella [PT3](PT3-break.md);
  più avanti PT22 estende lo stesso comando agli archi d'ellisse e alle spline

## File

- `core/include/tg/core/lengthen.hpp`, `core/src/lengthen.cpp` (nuovi)
- `cmd/include/tg/cmd/commands/lengthen_command.hpp`,
  `cmd/src/commands/lengthen_command.cpp` (nuovi)
- `cmd/include/tg/cmd/command.hpp` (file comune: l'opzione e i valori che
  restano)
- `cmd/src/builtin_commands.cpp`, `cmd/CMakeLists.txt`, `core/CMakeLists.txt`
  (file comuni)
- `tests/core/lengthen_test.cpp`, `tests/cmd/lengthen_command_test.cpp`
  (nuovi), `tests/CMakeLists.txt` (file comune)

## Cosa fare

1. **Le funzioni** (ADR 0060, punto 6):

   ```cpp
   /// The length LENGTHEN measures: a Line, an Arc, a Circle, a Polyline,
   /// open or closed (all its segments); std::nullopt for every other entity.
   /// AutoCAD measures closed objects too, but does not change them.
   [[nodiscard]] std::optional<double> lengthOf(const Entity& entity);
   /// The included angle of an Arc, in radians; std::nullopt otherwise.
   [[nodiscard]] std::optional<double> includedAngleOf(const Entity& entity);

   enum class LengthenKind : std::uint8_t { Delta, DeltaAngle, Percent, Total, TotalAngle };
   struct LengthenChange {
       LengthenKind kind{LengthenKind::Delta};
       double value{0.0};  ///< length, radians, or percent, as the user wrote it
   };
   enum class LengthenOutcome : std::uint8_t { Done, Refused, NotHandled };
   struct LengthenResult {
       LengthenOutcome outcome{LengthenOutcome::NotHandled};
       std::optional<Entity> entity;  ///< with Done
       std::string message;           ///< with Refused, as AutoCAD writes it
   };
   /// `entity` with its end `end` moved by `change` (docs/adr/0060, point 6):
   /// along its line for a Line and a straight last (or first) polyline
   /// segment, along its circle for an Arc and a curved one.
   [[nodiscard]] LengthenResult lengthened(const Entity& entity, EntityEnd end,
                                           const LengthenChange& change,
                                           const ToleranceRule& rule);
   ```

   - **Linea:** l'estremo `end` si sposta lungo la linea, l'altro resta; la
     lunghezza nuova è `L + Δ`, `L · p / 100` o il totale.
   - **Arco:** l'angolo dell'estremo `end` cambia di `Δ / r` (lunghezza) o di
     `Δ` (*Angle*), o fino all'ampiezza totale; centro e raggio restano; gli
     angoli nuovi con `normalizeAngle` (REGOLE-NUMERICHE.md, sezione 2, punto
     8).
   - **Polilinea aperta:** cambia solo il segmento dell'estremo `end` (il
     primo o l'ultimo), ma *Percent* e *Total* misurano la lunghezza dell'intera
     polilinea: dalla lunghezza nuova complessiva si sottrae la somma dei
     segmenti immutati. *DElta* cambia della quantità indicata il segmento
     dell'estremo. Il bulge nuovo viene dall'ampiezza nuova e le larghezze
     restano quelle del vertice. Per *DYnamic*, N3 dà la stazione del segmento
     rispetto al suo estremo fisso; dopo aver rifiutato una stazione non
     positiva, il comando la passa come *Total* aggiungendo la lunghezza dei
     segmenti immutati. `extendTo` non si usa per abbreviare né per una
     stazione interna.
   - **Rifiuti:** una lunghezza o un'ampiezza nuova che non è maggiore di 0
     dà `Refused` con `Results in zero length geometry.` Sulla polilinea il
     confronto è con la lunghezza nuova del solo segmento dell'estremo, dopo
     aver sottratto da *Percent* o *Total* i segmenti immutati; vale quindi
     anche quando la lunghezza complessiva richiesta è ancora positiva
     (`autocad-break-lengthen`, L11); un risultato degenere per la regola
     delle tolleranze anche. Da `autocad-lengthen-2` (AutoCAD LT 2026):
     *DElta* *Angle* su una linea o su un segmento dritto di polilinea dà
     `Refused` con `Cannot LENGTHEN this object by angle.`; *DElta* *Angle*
     che porta un arco a 360° o oltre dà `Refused` con `Invalid angle.` (il
     valore si accetta alla domanda, il rifiuto arriva con l'oggetto). Anche
     *DElta*, *Percent* o *Total* di lunghezza che portano un arco o un
     segmento curvo a un'ampiezza nuova uguale a `2π` o maggiore danno
     `Refused` con `Invalid angle.`, ai due estremi, e niente cambia. Il
     confronto esatto lascia alla fascia di calcolo della soglia i valori che
     arrivano a `2π` solo per errore numerico. Il *Total* *Angle* fuori da
     `(0°, 360°)` non arriva qui: lo rifiuta la
     domanda (punto 2). Un arco che passa per 0° si scrive con gli angoli
     normalizzati (con *Total* *Angle* 341 su un arco da 70° a 300°, `51`
     vale 51). Cerchi, polilinee chiuse e tutti
     gli altri tipi: `NotHandled`, che il comando scrive come `Cannot LENGTHEN
     this object.` (L1–L9: si misurano ma non si cambiano). Archi d'ellisse e
     spline arrivano con PT22.
   - Il valore scritto dall'utente è zero solo al confronto esatto con 0
     (REGOLE-NUMERICHE.md, sezione 1, punto 7).
2. **Il comando `LENGTHEN`** (alias `LEN`), con le richieste della cronologia:
   `Select an object to measure or [DElta/Percent/Total/DYnamic] <Total>:`,
   `Enter delta length or [Angle] <0.0000>:`, `Enter percentage length
   <100.0000>:`, `Specify total length or [Angle] <1.0000>:`, `Select an object
   to change or [Undo]:`, e quelle di *Angle* e *DYnamic* di
   `autocad-break-lengthen`. Un oggetto scelto alla prima domanda scrive la
   riga `Current length: …` (con `, included angle: …` per un arco; per un
   cerchio o una polilinea chiusa senza angolo) come il file, e la domanda si
   ripete. La `<…>` della prima domanda è il modo dell'ultima volta nella
   sessione, *Total* all'avvio (AutoCAD lo tiene nel registro: i casi
   scelgono sempre il modo).
   - Alla domanda dell'oggetto da cambiare: l'estremo è quello più vicino al
     clic (regola N2); ogni oggetto si cambia subito, in una transazione
     `Lengthen`, e la domanda si ripete finché Invio; *Undo* annulla l'ultimo
     cambiato. `NotHandled` e `Refused` scrivono il loro messaggio e la domanda
     si ripete, come `Cannot LENGTHEN this object.` nella cronologia.
   - ***DYnamic***: dopo la scelta dell'oggetto, `Specify new end point:`; il
     punto si porta sull'oggetto con la regola N3 e dà il totale; l'anteprima
     segue il puntatore. Se il punto è esattamente il centro del cerchio di un
     arco o di un segmento con bulge, la direzione radiale non esiste: ai due
     estremi dà `Refused` con `Cannot LENGTHEN this object by dynamic point.`,
     non cambia l'entità e il comando prosegue come dopo il rifiuto di una
     stazione non positiva di N3. Il confronto è esatto, senza la tolleranza
     del documento; per un segmento con bulge vale il centro costruito da
     `arcFromBulge`. Con il puntatore nel centro l'anteprima non mostra
     modifiche.
   - L'opzione scelta e il suo valore restano per il `LENGTHEN` successivo,
     come la `<…>` di AutoCAD (in `CommandDefaults`): anche l'angolo di
     *DElta* *Angle* e di *Total* *Angle* (`<0>`, poi `<15>`, `<60>`; `<57>`,
     poi `<338>`, `autocad-lengthen-2`).
   - Le domande di *DElta* *Angle* e *Total* *Angle* usano un numero non
     ridotto (`PromptKind::Number`, non `Angle`): il comando valida i gradi e
     solo dopo li converte, col segno, in radianti. Così `-15` resta negativo
     e 360 o 400 non diventano 0 o 40.
   - ***Total* *Angle***: `Specify total angle <…>:` accetta un valore
     maggiore di 0 e minore di 360; altrimenti `Value must be greater than 0
     and less than 360.` e la stessa domanda, con lo stesso predefinito.
   - Una riga vuota a `Select an object to measure or […] <Total>:` prende il
     modo predefinito, come AutoCAD; non chiude il comando.
3. Il comando entra nel catalogo dei comandi; icona e voci le fa PT28.

## Regole della tappa che valgono qui

- Testi e messaggi in inglese, dalle cronologie di AutoCAD; numeri come la
  cronologia (quattro decimali nelle `<…>`).
- Lunghezze e angoli di Tecnigrafo (`length()` delle entità, `sinCos` e
  `normalizeAngle`), senza richieste a solid-space (decisione D6 del piano);
  l'estremo con la regola N2, *DYnamic* con la N3 (REGOLE-NUMERICHE.md,
  sezione 3, punti 9 e 10).
- File comuni: `cmd/include/tg/cmd/command.hpp` (un campo in
  `CommandDefaults`), `cmd/src/builtin_commands.cpp`, `cmd/CMakeLists.txt`,
  `core/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- `lengthen_test.cpp`: i tre `LENGTHEN` di `autocad-curve-modifica` su linea,
  arco e polilinea; *DElta* *Angle* e *Total* *Angle* su un arco; un *DElta*
  negativo che lascia lunghezza 0 e uno che la supera (rifiutati); *Percent*
  sotto 100; l'estremo iniziale di una polilinea con un segmento curvo; sulla
  polilinea `(0,0)→(20,0)→(20,14)`, *Percent* 117 dà totale 39,78, *Total*
  47,3 dà totale 47,3 e *DYnamic* verso `(25,6)` dà stazione 6 e totale 26;
  gli stessi rami dall'inizio. Sulla stessa polilinea, dall'estremo finale,
  *Total* 20 (segmento nuovo 0), *Total* 15 e *Percent* 50 (segmento nuovo
  negativo), e dall'estremo iniziale *Total* 14 (segmento nuovo 0), danno
  `Refused` con `Results in zero length geometry.` e non cambiano l'entità.
  Su un arco di raggio 10 e ampiezza 300°,
  *Total* 70, *Percent* 125 e *DElta* 20 rifiutano con `Invalid angle.`;
  provare anche l'uguaglianza a `2π`, un segmento con bulge e i due estremi.
- `lengthen_command_test.cpp`: la misura con `Current length`; più oggetti in
  fila e *Undo*; *DYnamic* con un punto scritto; un cerchio rifiutato; i
  valori che restano; alle domande *Angle*, 360 e 400 non ridotti e rifiutati
  dove previsto, un delta -15 accettato, sia sull'estremo iniziale sia su
  quello finale. Per *DYnamic*, sull'arco di centro `(0,0)`, raggio 10 e
  angoli 90°→180°, il punto `(0,0)` dall'estremo finale e da quello iniziale
  dà `Cannot LENGTHEN this object by dynamic point.` e lascia invariato
  l'arco; lo stesso ai due estremi dei segmenti di polilinea
  `(10,0)→(-10,0)` con bulge `1` e `(-10,0)→(10,0)` con bulge `-1`. Provare
  anche l'anteprima con il puntatore nel centro, che non mostra modifiche. Sul
  segmento `(0,10)→(-10,0)` con bulge `0,41421356`, invece, il punto `(0,0)`
  non è il centro costruito (ne dista circa `5,7e-8`): dall'estremo finale N3
  dà `Done` e il segmento diventa `(0,10)→(-7,0711;7,0711)`.

## Fatto quando

- I casi di RT4 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/lengthen/autocad/script.tgs
OPEN
ingresso.dxf
LENGTHEN
DE
4.2
35,608
74,600
110,614

LENGTHEN
35,668

```

Righe da controllare: la linea, l'arco e la polilinea dopo *DElta* 4,2, con i
valori di `autocad-curve-modifica.dxf` letti con l'oracolo; la riga
`Current length: …` della misura e la richiesta seguente
`Select an object to measure or [DElta/Percent/Total/DYnamic] <DElta>:`, come
la cronologia.

- **Strumenti:** righe normali su `main`; `entity` dell'oracolo. Le fonti le
  aggiunge RT3, per tutta la tappa (piano, «Fonti dei riferimenti»); RT4
  scrive `ingresso.dxf` con le entità di partenza della ricetta (y 600, 660,
  720).
- **Dipendenze:** RT3 (le fonti).
- **Fonte:** `autocad-curve-modifica.dxf` e `autocad-break-lengthen.dxf`, con
  le cronologie.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** REGOLE-NUMERICHE.md, sezione 1, punti 7 e 8, e
  sezione 3, punti 9 e 10 (N2 e N3).
