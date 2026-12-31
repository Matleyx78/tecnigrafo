# [0.8.6-PT6] `cmd`: `LIST`

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.6-RT6]` (#…), agente codex
- **Dipende da:** PT2, PT5, RT6
- **Modulo:** `cmd`
- **Da leggere:** `cmd/src/commands/lengthen_command.cpp` (la riga `Current length`);
  `core/include/tg/core/entity_properties.hpp`; `edit/include/tg/edit/layer_rules.hpp`;
  [ADR 0023](../../adr/0023-layer-e-proprieta.md); la cronologia di
  `autocad-misure`

## File

- `cmd/include/tg/cmd/commands/list_command.hpp`,
  `cmd/src/commands/list_command.cpp`
- `cmd/src/list_text.hpp`, `cmd/src/list_text.cpp` (nuovi: le righe di ogni tipo)
- `cmd/CMakeLists.txt` (file comune)
- `tests/cmd/list_command_test.cpp`

## Cosa fare

1. **`LIST`** (alias `LI`): chiede gli oggetti, o usa la selezione già fatta, e
   scrive per ognuno, nell'ordine in cui sono stati scelti, gli **stessi dati di
   AutoCAD nello stesso ordine** (decisione D7):

   | Riga | Quando c'è |
   |---|---|
   | tipo e `Layer:` | sempre |
   | `Space:` | sempre |
   | `Color:` e `Linetype:`, sulla stessa riga | quando non sono ByLayer |
   | `LineWeight:` | quando non è ByLayer |
   | `Linetype scaling =` | quando non è 1 |
   | `Thickness =` | quando lo spessore dell'oggetto non è 0 |
   | `Handle =`, esadecimale in minuscolo | sempre |
   | la geometria del tipo | sempre |

   `Thickness` è lo **spessore dell'oggetto** (gruppo 39), un'altra cosa dallo spessore
   di linea (gruppo 370, `LineWeight`): sta fra i gruppi conservati, in
   `EntityExtras::placement`. L'ordine è quello della linea `F3` di `autocad-misure`,
   che ha tutte le righe. Con uno solo fra colore e tipo di linea diverso da ByLayer
   (non registrato) si scrive la sola voce diversa.
2. Una funzione per tipo, che dà le righe:

   ```cpp
   /// The lines LIST writes for the entity (docs/tappe/0.8.6/PT6-list.md).
   [[nodiscard]] std::vector<std::string> listLines(const core::Document& document,
                                                    const core::EntityRecord& record);
   ```

   Ogni riga è un messaggio della cronologia. Gli spazi all'inizio della riga si
   conservano, quelli in fondo no.
3. Le voci di ogni tipo, nell'ordine della cronologia. In particolare:
   - polilinee: `Open`, area e lunghezza (`areaOf` e `perimeterOf` di
     [PT5](PT5-misure.md)), poi un gruppo per vertice con le due
     larghezze e, per un arco, bulge, centro, raggio e angoli;
   - spline: lunghezza, ordine, proprietà, intervallo del parametro, punti di
     controllo e, se ci sono, punti di passaggio e tolleranza. I nodi non si
     scrivono;
   - inserimenti: poi un blocco per ogni attributo, con il suo handle, e `END
     SEQUENCE`;
   - quote: le variabili sovrascritte sotto `dimension style overrides:`.

   **Non registrati:** una polilinea chiusa e una con larghezza costante (0
   compresa). La scheda fissa `Closed` al posto di `Open`, `perimeter` al posto di
   `length`, e una riga sola `Constant width` prima dell'area, senza larghezze nei
   vertici. I pesi di una spline razionale: una riga `Weight` dopo il punto.
4. Le pause (`Press ENTER to continue:`) non ci sono: la cronologia si scorre.
5. Un tipo che `autocad-misure` non copre scrive i dati comuni e la sua riga del
   tipo, senza inventare voci. `POINT`, `XLINE` e `RAY` li aggiunge PT15.
6. Il disegno non cambia.

## Regole della tappa che valgono qui

- **Tipi che non conosce:** la visita ha un ramo generico, che scrive i soli dati comuni. Così PT3, che
  aggiunge tre tipi nello stesso periodo, compila senza toccare questo file.
- Richieste e messaggi in inglese, dalla cronologia di `autocad-misure` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- Numeri con `formatLength` e `formatAngle`: nella cronologia gli angoli sono
  interi (`AUPREC` 0), qui hanno quattro decimali.
- Il codice delle righe è nostro: dai testi di AutoCAD si prendono solo le etichette dei dati.
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- Una riga per ogni tipo della tabella di `entityTypeName`; un oggetto su un
  layer spento; ByBlock; il gruppo 39 da solo e insieme a tutte le altre righe
  facoltative; un inserimento con attributi; una selezione di tre
  oggetti in un ordine diverso da quello degli handle.

## Fatto quando

- I casi di RT6 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/list/tipi-semplici/script.tgs
OPEN
@sources/autocad-misure
LIST
353.75,14.0
27.0,14.6

!report
```

Due oggetti nell'ordine in cui si scelgono, che non è quello degli handle: la linea
`9B`, poi il cerchio `8D`. Righe da controllare: tutte quelle fra l'eco dell'ultima riga
e `prompt:`, contro la cronologia.

Un caso a parte è `LIST` della linea `F3` (clic `120.4,91.05`), che ha colore, tipo e
spessore di linea, scala e `Thickness = 2.6000`.

- **Strumenti:** righe normali su `main`.
- **Dipendenze:** la fonte `autocad-misure`. Un caso per famiglia di tipi: curve
  semplici, polilinee e spline, testi, quote e retini, inserimenti.
- **Risposte condivise:** sì, con PT13, come i casi di [PT5](PT5-misure.md): il `POINT`
  `F0`, la `XLINE` `F1` e il `RAY` `F2` di `autocad-misure` cambiano l'avviso di `OPEN` e
  le righe del disegno. I casi li adegua RT13.
- **Regole già scritte:** gli handle dei file letti
  ([ADR 0018](../../adr/0018-conservazione-dati-non-gestiti.md)).
