# [0.8.4-PT5] `io`: dai gruppi DXF ai campi del DWG

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** impegnativa
- **Agente:** claude
- **Modello e impegno:** forte; impegno alto
- **Riferimenti:** non servono: la risposta giusta della domanda `rebuild` è sempre `same`, per definizione; i casi per famiglia sono di RT8 e RT9, e qui la provano i test su `LINE`, `CIRCLE` e `ARC`
- **Dipende da:** PT1, PT2
- **Modulo:** `io` (più la risposta di `rebuild` in `script/src/dwg_questions.cpp`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 3, 8 e 16; `io/src/dwg/dwg_describe.hpp`, `dwg_io.hpp`, `dwg_types.hpp`, `dwg_common.hpp`, `dwg_entities_simple.hpp`; `rebuildDwg` in `dwg.hpp` (PT1)

## File

- `io/src/dwg/dwg_groups_in.hpp`, `io/src/dwg/dwg_groups_in.cpp`
- `io/src/dwg/dwg_rebuild.cpp`
- `io/src/dwg/dwg_types.hpp` (`DecodedObject`, `DescribedObject`)
- `io/src/dwg/dwg_common.hpp`, `io/src/dwg/dwg_common.cpp`
- `io/src/dwg/dwg_entities_simple.hpp` (solo `LineEntity`, `CircleEntity`,
  `ArcEntity`)
- `io/src/dwg/dwg_leaders.hpp`, `io/src/dwg/dwg_styles.hpp` (solo la riga di
  provenienza che manca, ADR 0062, punto 17)
- `script/src/dwg_questions.cpp` (la risposta di `rebuild`)
- `tests/io/dwg_groups_in_test.cpp`

## Cosa fare

1. **`GroupsIn`**, il quarto adattatore della descrizione: riempie i campi di un
   oggetto con i gruppi DXF. La descrizione resta una sola: `describe(io, object)`
   non cambia, e nessun tipo riceve una seconda descrizione.
2. **Come abbina i gruppi ai campi.** La descrizione visita i campi nell'ordine dei
   **bit**, e i gruppi del DXF sono in un altro ordine (`beginOrder`, `rank`). Lo
   stesso codice, per esempio 40 o 10, torna più volte. Quindi:
   1. un primo passaggio registra ogni gruppo che `GroupsOut` darebbe, con il campo
      da cui viene, e li ordina come `GroupsOut`; registra anche i gruppi che
      `onlyIf` toglie, segnandoli;
   2. dentro ogni sottoclasse (100) i gruppi nuovi si abbinano a quelli registrati
      per codice, nell'ordine;
   3. un gruppo abbinato che dice lo stesso valore **non tocca il campo**, che
      tiene i suoi bit; uno diverso lo converte; un campo tolto da `onlyIf` e senza
      gruppo resta com'è.
   La struttura interna la sceglie il pacchetto, se queste regole valgono.
3. **`fromGroups`.** Ciò che l'abbinamento non può sapere lo dice, accanto a
   `describe`, una funzione per tipo, chiamata **prima**:

   ```cpp
   /// Sets what the match of GroupsIn cannot: the sizes of the lists, the flags
   /// and the fields whose DXF group is computed (dxfOnly).
   void fromGroups(LineEntity& object, GroupsReader& groups);
   ```

   `GroupsReader` dà i gruppi dell'oggetto per codice e per sottoclasse, la
   versione e i nomi. Un tipo è **pronto** quando ha `fromGroups`, anche vuota: il
   registro la trova da solo (`requires`), quindi le famiglie non toccano
   `dwg_types.cpp`. Un tipo senza `fromGroups` va in `RebuildReport::missing`.
4. **I nomi.** Un gruppo che porta il nome di un record diventa un handle:

   ```cpp
   /// The handle of the record `name` of a table ("LAYER", "LTYPE", "STYLE",
   /// "DIMSTYLE", "BLOCK_RECORD", "APPID", "UCS", "VPORT"), or std::nullopt.
   std::function<std::optional<std::uint64_t>(std::string_view table, std::string_view name)>
   ```

   La tabella viene dal codice (8 `LAYER`, 6 `LTYPE`, 1001 `APPID`); dove il codice
   dice cose diverse secondo il tipo la passa `fromGroups`. Un nome che non c'è è un
   errore, mai un handle 0.
5. **I dati comuni** (`dwg_common.hpp`): handle, proprietario, reattori, dizionario
   d'estensione, dati estesi, layer, colore con indice, colore vero e nome,
   trasparenza, tipo e scala di linea, spessore, visibilità, materiale, stile di
   stampa. Sono di ogni tipo: qui si completano.
6. **`rebuildDwg`:** per ogni oggetto decodificato parte da una copia in cui ogni
   campo con un gruppo DXF è azzerato e quelli solo-DWG restano, la riempie dai suoi
   gruppi e confronta i gruppi dei due: testi uguali, numeri entro 1e-9 relativo
   (un angolo passa da gradi a radianti). Poi ricodifica i bit e li rilegge, con lo
   stesso confronto.
7. **I primi tipi:** `LINE`, `CIRCLE`, `ARC`.

## Regole della tappa che valgono qui

- Il modello dell'oggetto esce dal registro: PT19 e PT24 useranno
  `DecodedObject::update(groups, names)` e `DecodedObject::encode(version, handle)`,
  che si dichiarano qui.
- Nessuna tolleranza decide se un campo è cambiato: conta il valore `double`
  letto dal testo.

## Test richiesti

- L'abbinamento, con una descrizione finta: codici ripetuti, `rank`, `onlyIf` che
  toglie e rimette un gruppo, una lista che cresce e una che cala, due sottoclassi
  con lo stesso codice.
- Un valore uguale non cambia i bit; uno diverso cambia solo il suo campo.
- Un nome presente, uno assente, uno con maiuscole diverse.
- `LINE`, `CIRCLE` e `ARC` con ogni proprietà comune, nelle tre versioni.
- `rebuild` di un tipo non pronto: `missing <TIPO> <n>`.

## Fatto quando

- `rebuild` risponde `same` per `LINE`, `CIRCLE` e `ARC` in `dwg-entita-base` e
  `dwg-specchiati`, nelle tre versioni.
- `recode` e `twin` dei casi già uniti sono invariati.
- La scheda dice, in fondo, come una famiglia aggiunge un tipo, con un esempio:
  la leggono PT8–PT16.
