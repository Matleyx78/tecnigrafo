# [0.8.2-PT2] Oracolo ezdxf: `SPLINE` e lati curvi di `HATCH`

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: infrastruttura dei riferimenti; le autoprove
  di `controlla_casi.py --self-test` nella CI
- **Dipende da:** —
- **Modulo:** `tests/verifica/oracolo/` (Python), più il suo README
- **Da leggere:** [ADR 0020](../../adr/0020-fuzzing-e-oracolo-ezdxf.md) e
  [ADR 0011](../../adr/0011-modalita-di-controllo.md), punto 6 (l'oracolo non
  legge Tecnigrafo); [verifica/rapporto.md](../../verifica/rapporto.md),
  «Tappa 0.8.2: la spline e i lati curvi dei retini» (il formato da dare);
  [ADR 0059](../../adr/0059-spline.md), punto 1 (quando una spline è nel piano
  e valida); [ADR 0061](../../adr/0061-retini-con-contorni-curvi.md), punto 1;
  `tests/verifica/oracolo/ezdxf_attesi.py` (`managed`, `hatch_loop`,
  `entity_answer`, `generated_answer`), `controlla_casi.py` (`self_test`)

## File

- `tests/verifica/oracolo/ezdxf_attesi.py`
- `tests/verifica/oracolo/controlla_casi.py` (solo le autoprove nuove)
- `tests/verifica/oracolo/README.md`

## Cosa fare

1. **Tipi.** `SPLINE` entra fra i tipi della tappa che l'oracolo conosce, ma
   **non** fra quelli attivi: l'elenco dei tipi attivi lo cambia PT8, quando
   Tecnigrafo comincia a gestirla. Fino ad allora una `SPLINE` conta in
   `unhandled`, come oggi.
2. **`managed()` di una `SPLINE`**, con le regole dell'ADR 0059, punto 1, lette
   da ezdxf e senza chiedere niente a Tecnigrafo: normale assente o `(0,0,1)`
   esatta; la stessa Z in tutti i punti di controllo e di passaggio; Z nulla
   nelle tangenti; grado da 1 a 10; almeno grado + 1 punti di controllo; nodi
   tanti quanti punti di controllo più grado più 1, finiti e non decrescenti,
   con `knots[grado] < knots[numero dei punti di controllo]`; pesi assenti o
   uno per punto, tutti finiti e maggiori di 0. Altrimenti non gestita.
3. **`entity_answer()` di una `SPLINE`**, nel formato di rapporto.md, campo
   per campo e nell'ordine scritto lì: `degree`, `closed`, `periodic`,
   `rational`, `linear`, `method`, `knots-from`, `knots`, `control` con
   `weight`, `fit`, `start-tangent`, `end-tangent`, le tre tolleranze con i
   loro valori predefiniti, `z`. I bit si leggono dal gruppo 70 così com'è
   (`entity.dxf.flags`), non dalle proprietà calcolate di ezdxf.
4. **Lati dei contorni.** `hatch_loop()` scrive i lati 3 (`ellipse=`) e 4
   (`spline=`) nel formato di rapporto.md; un arco d'ellisse orario si porta
   in senso antiorario come gli archi (gli estremi si scambiano). `managed()`
   di un `HATCH` continua a dire non gestito un retino con lati 3 o 4 finché
   un interruttore della tappa, falso qui, non dice che i lati curvi sono
   gestiti: lo accende il pacchetto dei lati curvi nel DXF della
   [0.8.5](../0.8.5-blocchi.md), dove i retini con lati curvi sono passati
   con D9 (2026-12-01).
5. **`generated_answer()`**: `SPLINE` entra **subito** fra le forme della
   geometria generata (`shape_types`), con la stessa riga di
   `entity_answer()`, indipendentemente dall'elenco dei tipi attivi: così RT8
   copia dal log le risposte `? generated` degli inserimenti con spline (strada
   A anche per `generated`). Nessun caso già unito ne risente: nessuna
   domanda `? generated` di `main` riguarda un disegno con una `SPLINE` (le
   sole spline dei casi sono in `import-blocco/entita-non-spostabile/grezzo.dxf`,
   fuori da ogni `? generated`). Sotto un inserimento con scala diversa in
   X e in Y, ezdxf trasforma anche i punti di passaggio, mentre AutoCAD li
   toglie (ADR 0059, punto 4; `autocad-spline-blocco`, I2 e I3): la riga
   generata li toglie come AutoCAD, con i bit 1024, 32, 64 e 128. È una regola
   del formato di AutoCAD, non una lettura di Tecnigrafo.
6. **README:** la `SPLINE`, i lati curvi e i due interruttori.

## Regole della tappa che valgono qui

- L'oracolo non legge Tecnigrafo: niente codice comune, niente chiamate al
  programma (ADR 0011, punto 6).
- Strada **A** per i campi nuovi ([tappe/0000-pacchetto.md](../0000-pacchetto.md),
  prova a secco): questo pacchetto entra prima dei riferimenti che usano la
  `SPLINE` (RT8, RT10, RT13 e i seguenti), che lo citano in «Dipende da».

## Test richiesti

- Autoprove in `controlla_casi.py --self-test`, con DXF costruiti da ezdxf: una
  spline per vertici di grado 3; una razionale; una per passaggi con le due
  tangenti e la tolleranza; una chiusa e periodica; una con la Z costante
  diversa da 0; un inserimento con una spline a scala uniforme e uno a scala
  diversa in X e in Y (`generated`); una con la normale `(0,0,-1)` e una con il grado 11 (tutte e
  due non gestite); un retino con un lato d'ellisse orario e uno con un lato
  spline razionale con i punti di passaggio. Per ognuna la riga attesa per
  intero e il conteggio in `count` o `unhandled`.

## Fatto quando

- Le autoprove passano nella CI, compresa una `? generated` di un
  inserimento con una spline costruito da ezdxf (la riga della spline,
  senza i punti di passaggio sotto una scala non uniforme).
- Nessun caso già unito cambia.
