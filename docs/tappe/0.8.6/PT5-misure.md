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
   /// For a crossing polyline or spline, sum the absolute areas of its loops.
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

   Per una **spline** aperta o chiusa che forma un anello semplice si usa `area()`
   di solid-space, che chiude quella aperta con la corda. Per una spline che si
   incrocia si applica la regola degli anelli qui sotto, anche agli incontri con
   la corda. La lunghezza scritta per una spline aperta segue la sola curva.

   Il perimetro di un **retino** è la somma delle lunghezze di tutti i suoi
   contorni, isole comprese. Un retino non ha `~length`.

   Le risposte di `properties` restano quelle di oggi: `~area` usa l'area
   algebrica in valore assoluto per una spline chiusa ed è assente per una
   spline aperta.

   **Una figura che si incrocia** (polilinea, contorno a punti o spline) dà la
   somma dei valori assoluti delle aree dei suoi anelli. La polilinea a otto di
   `autocad-misure` dà `285.1800`, due triangoli da 142,59. La spline aperta O6
   attraversa la corda e dà `251.5595`, la somma dei due lobi.

   Il calcolo dei tagli comprende la corda di chiusura quando c'è. Al calcolo
   dell'area consegna le occorrenze nell'ordine stabilito da solid-space lungo i
   tratti, con un'identità di nodo condivisa da tutti i passaggi nello stesso
   punto. Per le spline valgono l'ordine e la fascia di coincidenza di
   `any_curve.hpp`. Si conservano tutti i contatti dei tagli di solid-space prima
   della riduzione fatta da `selfIntersections()` al primo contatto superstite
   per taglio. Due passaggi nello stesso nodo restano due occorrenze in posizioni
   distinte del giro. Identità e ordine vengono dai tagli e dai loro contatti,
   anche sulla corda. Coordinate, stazioni e parametri arrotondati servono a
   costruire i pezzi e non a ricostruire identità e ordine (regola 1.1 e decisione
   [#359](https://github.com/Matleyx78/tecnigrafo/issues/359#issuecomment-6563748188)). Per la spline si cercano gli incontri
   fra i suoi tratti senza incroci e con la corda. Quando si usa `partOf()`, si
   passa `PartCourse` dal percorso delle occorrenze, come in `curve_parts.hpp`.

   Si percorre la figura chiusa dal suo inizio. A ogni ritorno in un nodo già
   visto nel percorso rimasto, il giro da quel nodo è un anello. Lo si toglie,
   rimuovendo dall'elenco dei nodi visitati le occorrenze che ne facevano parte
   dopo il nodo comune, e si continua da quel nodo. Si aggiunge il valore assoluto
   dell'area di ciascun anello semplice intero. Per un anello che è una spline
   si può usare `area()` di solid-space. Se due tratti si sovrappongono resta la
   somma con segno, in valore assoluto. Una figura che gira due volte intorno
   alla stessa zona non è registrata in AutoCAD: vale questa regola, e i
   riferimenti non la usano.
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
- Spline chiusa di grado 1 e nodi uniformi, da `(0,0)` per `(40,30)`, `(0,30)` e
  `(40,0)` fino a `(0,0)`: `areaOf` dà `600`, due triangoli da 300. Per la spline
  aperta O6 di `autocad-misure`, che incontra la corda, `AREA` *Object* al clic
  `203.1,6.3` scrive `Area = 251.5595`, come nel caso RT5 già registrato.
- Polilinea chiusa `(-4,0) → (4,0) → (0,4) → (0,-4) → (-4,-4) → (4,4)` con
  tre passaggi per `(0,0)`. Gli anelli che si tolgono nell'ordine del giro sono i
  triangoli `(0,0) (4,0) (0,4)`, `(0,0) (0,-4) (-4,-4)` e
  `(-4,0) (0,0) (4,4)`. `areaOf` dà `24` e `signedAreaOf` dà `8`.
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
