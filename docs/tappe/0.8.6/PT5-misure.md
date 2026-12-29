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
   vertice**, più i segmenti circolari dei bulge; una figura che si incrocia dà
   il valore assoluto della somma con segno. Ellissi, spline e retini: i valori
   di `~area` e `~length`.
2. **`ID`:** chiede un punto, scrive `X = … Y = … Z = …` e lo lascia come ultimo
   punto (`@`).
3. **`DIST`** (alias `DI`): due punti, poi distanza, angolo nel piano, angolo dal
   piano, `Delta X`, `Delta Y`, `Delta Z`, come la cronologia. L'opzione
   *Multiple points* con il totale a ogni punto.
4. **`AREA`** (alias `AA`): punti finché Invio, *Object*, *Add area*, *Subtract
   area* con il totale; la risposta `Area = …, Perimeter = …` (o la voce che la
   cronologia dà per il tipo). Un oggetto rifiutato scrive il suo messaggio e la
   domanda si ripete. In *Add* e *Subtract* la domanda torna finché Invio.
   L'anteprima mostra il contorno dei punti dati.
5. Nessuno dei tre cambia il disegno né lascia passi di annullamento.

## Regole della tappa che valgono qui

- **Tipi che non conosce:** la visita ha un ramo generico, che risponde `std::nullopt`. Così PT3, che
  aggiunge tre tipi nello stesso periodo, compila senza toccare questo file.
- Richieste e messaggi in inglese, dalla cronologia di `autocad-misure` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- Numeri con `formatLength` e `formatAngle` (quattro decimali), come gli altri
  comandi: `LUNITS`, `LUPREC` e `AUNITS` non sono gestite.
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- Area di un quadrato a coordinate `1e7` (cancellazione), di una polilinea con
  archi nei due versi, di una a otto, di una aperta, di una con due vertici.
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
