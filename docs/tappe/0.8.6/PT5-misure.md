# [0.8.6-PT5] `core` e `cmd`: `DIST`, `ID`, `AREA`

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.6-RT5]` (#…), agente claude
- **Dipende da:** PT2, RT5
- **Modulo:** `core` (le misure) e `cmd` (i comandi)
- **Da leggere:** `core/include/tg/core/lengthen.hpp` (`lengthOf`),
  `entity_properties.hpp` (`~area` di ellissi, spline e retini),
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
   ```

   Polilinee e punti: somma dei prodotti vettoriali **rispetto al primo
   vertice**, più i segmenti circolari dei bulge, in valore assoluto. Ellissi,
   spline e retini: i valori di `~area` e `~length`; il perimetro di un retino è
   la somma dei suoi contorni, isole comprese.

   **Una figura che si incrocia** dà la somma delle aree dei suoi anelli, non la
   somma con segno: la polilinea a otto di `autocad-misure` dà `285.1800`, cioè
   due triangoli da 142,59 (con segno farebbe 0). Si percorre la figura chiusa
   tagliata nei punti di `selfIntersections()`; a ogni ritorno in un punto già
   visto il giro fatto da allora è un anello, si toglie e se ne somma l'area in
   valore assoluto. Se due tratti si sovrappongono resta la somma con segno, in
   valore assoluto. Una figura che gira due volte intorno alla stessa zona non è
   registrata in AutoCAD: vale questa regola, e i riferimenti non la usano.
2. **`ID`:** chiede un punto, scrive `X = … Y = … Z = …` e lo lascia come ultimo
   punto (`@`).
3. **`DIST`** (alias `DI`): due punti, poi distanza, angolo nel piano, angolo dal
   piano, `Delta X`, `Delta Y`, `Delta Z`, come la cronologia; due punti uguali
   danno distanza e angolo 0. L'opzione *Multiple points* scrive `Distance = …`
   con il totale a ogni punto, e *Total* (o Invio) lo ripete e finisce.
4. **`AREA`** (alias `AA`): punti finché Invio, *Object*, *Add area*, *Subtract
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
5. Nessuno dei tre cambia il disegno né lascia passi di annullamento.
6. **Fuori:** gli archi fra i punti e la lunghezza scritta (*Arc*, *Close* e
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
  incrocia fra un arco e un segmento, di una aperta, di una con due vertici.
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
10,0

S
O
60,0


!report
```

Righe da controllare: le righe `Area = …` e `Total area = …` della cronologia, e
`undo:` vuoto.

- **Strumenti:** righe normali su `main`.
- **Dipendenze:** la fonte `autocad-misure`, che RT5 aggiunge ai suoi manifest.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** `~area` e `~length` in
  [domande.md](../../verifica/domande.md).
