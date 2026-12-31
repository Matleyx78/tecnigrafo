# [0.8.6-PT5] `core` e `cmd`: `DIST`, `ID`, `AREA`

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.6-RT5]` (#…), agente claude
- **Dipende da:** PT1, PT2, RT5
- **Modulo:** `core` (le misure) e `cmd` (i comandi)
- **Da leggere:** `core/include/tg/core/lengthen.hpp` (`lengthOf`),
  `entity_properties.hpp` (`~area` di ellissi, spline chiuse e retini); di
  solid-space `geom2d/arc_length.hpp` (`area` e `length` di ellissi e spline);
  `core/src/hatch.cpp` (`signedArea`); `cmd/include/tg/cmd/value_format.hpp`; la
  cronologia di `autocad-misure`

## File

- `core/include/tg/core/measure.hpp`, `core/src/measure.cpp`
- `cmd/include/tg/cmd/commands/inquiry_commands.hpp`,
  `cmd/src/commands/inquiry_commands.cpp`
- `core/src/hatch.cpp` (solo per usare la funzione comune dell'area)
- `tests/core/measure_test.cpp`, `tests/cmd/inquiry_commands_test.cpp`

## Cosa fare

1. **Le misure:**

   ```cpp
   /// The area AREA gives for an entity: the region of a closed curve; of an
   /// open polyline or spline closed by the straight line between its ends.
   /// std::nullopt for the types AREA refuses. Never negative.
   [[nodiscard]] std::optional<double> areaOf(const Entity& entity);
   /// The length AREA writes next to it.
   [[nodiscard]] std::optional<double> perimeterOf(const Entity& entity);
   /// The signed area of a polyline taken as closed, arcs included: positive
   /// counter-clockwise. A figure that crosses itself counts its loops with
   /// their signs. REVCLOUD reads its sign (docs/tappe/0.8.6/PT12).
   [[nodiscard]] double signedAreaOf(const Polyline& polyline);
   ```

   `signedAreaOf` è la `signedArea()` che oggi sta dentro `core/src/hatch.cpp`: si sposta
   qui, e i retini danno gli stessi risultati.

   Polilinee e punti: somma dei prodotti vettoriali **rispetto al primo
   vertice**, più i segmenti circolari dei bulge, in valore assoluto. Ellissi e
   retini: l'area è quella di `~area`.

   **Due misure le proprietà derivate non le danno**, e qui si calcolano:
   - l'area di una **spline aperta**: `area()` di solid-space, che la chiude con la
     corda, in valore assoluto. `~area` c'è solo per la spline chiusa;
   - il perimetro di un **retino**: la somma delle lunghezze di tutti i suoi
     contorni, isole comprese. Un retino non ha `~length`.

   Le risposte di `properties` restano quelle di oggi.

   **Una figura che si incrocia** dà la somma delle aree dei suoi anelli, non la
   somma con segno: la polilinea a otto di `autocad-misure` dà `285.1800`, cioè
   due triangoli da 142,59 (con segno farebbe 0). Si percorre la figura chiusa
   tagliata nei punti di `selfIntersections()`; a ogni ritorno in un punto già
   visto il giro fatto da allora è un anello, si toglie e se ne somma l'area in
   valore assoluto. Se due tratti si sovrappongono resta la somma con segno, in
   valore assoluto. Una figura che gira due volte intorno alla stessa zona non è
   registrata in AutoCAD: vale questa regola, e i riferimenti non la usano.
2. **Tutto sul piano XY.** Un punto scritto ha due coordinate
   ([ADR 0005](../../adr/0005-comandi-e-annullamento.md)) e arriva al comando come
   `Vec2`. Le voci `Z`, `Delta Z` e `Angle from XY Plane` di AutoCAD si scrivono
   lo stesso, sempre a 0. Una terza coordinata (`5.6,7.8,9.1`) si rifiuta come
   oggi, con `Invalid point or option.`, e la domanda resta: la prova di
   `autocad-misure` che risponde `Z = 9.1000` **non è un riferimento**.
3. **`ID`:** chiede un punto, scrive `X = … Y = … Z = …` e lo lascia come ultimo
   punto (`@`).
4. **`DIST`** (alias `DI`): due punti, poi distanza, angolo nel piano, angolo dal
   piano, `Delta X`, `Delta Y`, `Delta Z`, come la cronologia; due punti uguali
   danno distanza e angolo 0. L'opzione *Multiple points* scrive `Distance = …`
   con il totale a ogni punto, e *Total* (o Invio) lo ripete e finisce.
5. **`AREA`** (alias `AA`): punti finché Invio, *Object*, *Add area*, *Subtract
   area* con il totale.
   - La risposta è `Area = …, Perimeter = …`; per un cerchio `Circumference`; per
     una curva aperta `Length`, con l'area chiusa dalla corda. Il verso dei punti
     non conta.
   - Con meno di tre punti Invio si rifiuta con `Point or option keyword
     required.` e la domanda resta.
   - Linea, arco, testo e gli altri tipi rifiutati: `Selected object does not
     have an area`, e la domanda si ripete; Invio finisce il comando.
   - In *Add* e *Subtract*, dopo ogni oggetto o contorno, la riga dell'area e poi
     `Total area = …`. Invio alla domanda dell'oggetto ripete le due righe e torna
     alla domanda del primo punto; lì Invio scrive `Total area = …` e finisce.
   - Dopo Esc nessun risultato.

   L'anteprima mostra il contorno dei punti dati.
6. Nessuno dei tre cambia il disegno né lascia passi di annullamento.
7. **Fuori:** gli archi fra i punti e la lunghezza scritta (*Arc*, *Close* e
   *Length* di `DIST` e di `AREA`). Le domande non li propongono: `Specify next
   point or [Undo]:`, poi `Specify next point or [Undo/Total] <Total>:`.

## Regole della tappa che valgono qui

- **Tipi che non conosce:** la visita ha un ramo generico, che risponde `std::nullopt`. Così PT3, che
  aggiunge tre tipi nello stesso periodo, compila senza toccare questo file.
- Richieste e messaggi in inglese, dalla cronologia di `autocad-misure` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- Numeri con `formatLength` e `formatAngle` (quattro decimali), come gli altri
  comandi: `LUNITS`, `LUPREC` e `AUNITS` non sono gestite. Nella cronologia gli
  angoli sono interi (`AUPREC` 0): RT5 li calcola.
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- Area di un quadrato a coordinate `1e7` (cancellazione), di una polilinea con
  archi nei due versi, di una a otto (la somma dei due anelli), di una che si
  incrocia fra un arco e un segmento, di una aperta, di una con due vertici; di una
  spline aperta; il perimetro di un retino con un'isola. `signedAreaOf` nei due versi, e
  zero per un otto a lobi uguali.
- `ID`, `DIST` e `AREA` rifiutano una terza coordinata, e la domanda resta.
- `AREA` con *Add*, *Subtract*, Esc a metà; `DIST` con lo stesso punto due volte.

## Fatto quando

- I casi di RT5 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/area/oggetti/script.tgs
OPEN
@sources/autocad-misure
AREA
A
O
94.9,5.4

S
O
27.0,14.6


!report
```

I clic sono quelli della cronologia: la polilinea `8F`, poi il cerchio `8D`. Righe da
controllare: le righe `Area = …` e `Total area = …`, e `undo:` vuoto.

RT5 ha anche un caso per le due misure che `properties` non dà: `AREA` *Object* sulla
spline aperta (clic `203.1,6.3`) e sul retino con l'isola (clic `303.0,11.1415`).

- **Strumenti:** righe normali su `main`.
- **Dipendenze:** la fonte `autocad-misure`, che RT5 aggiunge ai suoi manifest.
- **Risposte condivise:** sì, con PT13. `autocad-misure` contiene un `POINT` (`F0`),
  una `XLINE` (`F1`) e un `RAY` (`F2`), oggi non gestiti: quando PT13 li legge cambiano
  l'avviso di `OPEN` e le righe del disegno nel rapporto. I casi che aprono quel file li
  adegua RT13 ([PT13](PT13-lettura-scrittura.md)).
- **Regole già scritte:** `~area` e `~length` in
  [domande.md](../../verifica/domande.md).
