# [0.8.3-PT24] `io`: `SPLINE`, con i gruppi che AutoCAD calcola per il DXF

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.3-RT24]` (#…), agente codex, fascia forte
- **Dipende da:** PT13 (le `APPID`), PT14, RT24
- **Modulo:** `io` (`io/src/dwg/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 2–4, 11 e 17; le schede [PT9](PT9-descrizione-unica.md) (la descrizione e i dati comuni) e [PT10](PT10-read-dwg.md) (il registro, gli ordini, i grezzi); [ADR 0059](../../adr/0059-spline.md), punti 1, 4 e 5 (D3, D7, D11, D14 della 0.8.2); `core/include/tg/core/spline_fit.hpp` (`fittedSpline`, `fitInputOf`), `core/include/tg/core/spline.hpp` (`controlSpline`, i segnali di 70); [ADR 0023 di solid-space](https://github.com/Matleyx78/solid-space/blob/6381eab/docs/adr/0023-spline-per-punti-di-passaggio.md) e `third_party/solid-space/geom2d/include/solid_space/geom2d/spline_fit.hpp` (`kRelativeFitError`, al `v0.4.0` del sottomodulo); l'analisi, §§ 9.2 e 9.5; [DECISIONI.md](../../DECISIONI.md), 2026-12-14; in ACadSharp `readSpline` e in LibreDWG `dwg.spec` (`SPLINE`): i campi, non il calcolo dei punti di controllo, che LibreDWG sbaglia; [dxf-di-prova.md](dxf-di-prova.md), «Le spline»

## File

- `io/src/dwg/dwg_spline.hpp`, `io/src/dwg/dwg_spline.cpp` (nuovi)
- `tests/io/dwg_spline_test.cpp` (nuovo)
- `io/src/dwg/dwg_types.cpp` e `io/src/dwg/dwg_types.hpp` (file comuni: le righe dei tipi, in ordine alfabetico)
- `io/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)

## Cosa fare

1. **La descrizione di `SPLINE`** con le due forme del DWG: per punti di
   passaggio (dati di adattamento: punti, tangenti, tolleranza, nodi, e dal
   2013 i campi del metodo e dei nodi) e per vertici di controllo (grado,
   nodi, punti di controllo, pesi, periodica, chiusa, razionale).
2. **I gruppi che AutoCAD calcola per il DXF** (ADR 0062, punto 4; D4
   aggiunta A; DECISIONI.md, 2026-12-14), tutti nella descrizione:
   - **punti di controllo e nodi** di una spline che nel DWG ha solo i punti
     di passaggio (`A5`–`A8` in tutte le versioni; `8C`, `8D`, `91` dal 2013):
     con `core::fittedSpline` sui dati letti (`FitInput`: punti, metodo dei
     nodi, tangenti, chiusa, tolleranza; la tolleranza convenzionale 1e-10 di
     AutoCAD è 0, come in `fitInputOf`). La spline nel documento tiene **anche
     i punti di passaggio** (2026-12-14); nel DXF valgono D7 e D14 della 0.8.2,
     quindi `8C`, `8D` e `91` si scrivono senza, come il gemello. Consegnare
     a PT10, punto 1.4, la spline con i dati di adattamento per handle
     prima di ometterli dai gruppi, anche nei blocchi. Non ricostruire
     passaggi dove il DWG contiene solo i controlli;
   - **D3 di questo piano:** `fitByTecnigrafo` **spento** anche quando la
     tolleranza è diversa da 0 (`A7`): il DXF la scrive con i punti di
     passaggio, come il gemello, e AutoCAD rileggendolo rifà la sua curva;
   - **la forma del DXF della spline chiusa per vertici** (`90`): il DWG 2013 e
     2018 tiene 5 punti e 6 nodi in forma periodica, il DXF (e il DWG 2010) 8
     punti e 12 nodi agganciati, con 70 2059. La prima ipotesi da provare sulla
     coppia 2010/2013 è `core::controlSpline(punti, grado, true)`, che dà
     proprio 70 2059, 8 punti e 12 nodi uniformi; il pacchetto la conferma o la
     corregge, e la regola trovata va nel commento;
   - **il codice 70**: dai campi del 2013 e del 2018; nel 2010 dall'XDATA
     `ACAD_SPLINE_DATA`, che il DXF di AutoCAD non ha e quindi non si scrive
     (la consuma la descrizione); il bit 8 delle piane;
   - **la normale** 210/220/230 delle spline piane, che il DWG non porta.
3. **Tolleranza e riferimento esatto** (regola N1, piano, sezione 5): i punti
   di controllo e i nodi calcolati si confrontano con il gemello entro
   `kRelativeFitError` · M e `kRelativeFitError` · |ultimo nodo|, con
   `kRelativeFitError` = 2^-44 (`spline_fit.hpp`, `v0.4.0`) e M la più grande
   coordinata in valore assoluto dei punti di passaggio (dei punti di controllo
   per `90`). Una prova fatta preparando il piano rifà `A5` e `A6` dai dati del
   gemello 2018 entro 1,4e-13, contro fasce di 4,2e-12 e 8,5e-12. **Eccezione
   dichiarata:** `A7` (tolleranza 0,65), i cui punti di controllo vengono dal
   metodo nostro (D3 della 0.8.2) e non tornano con quelli di AutoCAD.

## Regole della tappa che valgono qui

- Una descrizione per tipo, che legge, scrive ed elenca i gruppi (ADR 0062, punto 3); i campi dal lettore di ACadSharp e da LibreDWG, incrociati e controllati sui gemelli; le letture sbagliate delle due librerie (analisi, §§ 2.2, 2.3, 7, 9.2) non si copiano.
- Il riferimento è il gemello di AutoCAD: dove le due fonti e il gemello non tornano, fa testo il gemello (DECISIONI.md, 2026-12-02).
- Provenienza e avvisi nei file (ADR 0062, punto 17).
- Nessuna richiesta a solid-space: `spline_fit` è nel contratto (ADR 0023 di solid-space).
- Le spline lette tengono i punti di passaggio; nel DXF valgono D7 e D14 della 0.8.2 (DECISIONI.md, 2026-12-14).
- File comuni: `dwg_types.cpp` e `.hpp`, `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- Le 17 spline di `dwg-spline` con i dati del DWG costruiti nel test (dalle
  coppie del gemello): andata e ritorno nelle tre versioni; i gruppi uguali al
  gemello, con N1 per i punti calcolati; `A7` con la differenza dichiarata;
  `90` dalla forma periodica a quella del DXF; il 70 dall'XDATA del 2010.
- Per `8C`, `8D`, `91` del 2013 e 2018, insieme: punti di passaggio nel
  documento (`fit` nel rapporto), gruppo 74 a 0 sia nei gruppi di PT10
  sia dopo `writeDxf`, nessuna differenza in `recode`. Nel 2010 niente
  passaggi per le tre spline. Ripetere in un blocco. Per `A7` con
  tolleranza 0,65, `fitByTecnigrafo` spento anche dopo `fittedSpline`,
  passaggi e tolleranza presenti anche nel DXF.

## Fatto quando

- I casi di RT24 passano (`twin` e `recode` con `types=` sui tipi del pacchetto, nelle tre versioni); la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/dwg/spline/domande.tgq
; oracle: ezdxf
D = DWG source=dwg-spline-2018
T = DXF source=dwg-spline-2018-dxf
; cambia con #<issue di PT24>
? twin D T types=SPLINE
? recode D types=SPLINE
? entity D A5
? entity D 90
D13 = DWG source=dwg-spline-2013
T13 = DXF source=dwg-spline-2013-dxf
? twin D13 T13 types=SPLINE
D10 = DWG source=dwg-spline-2010
T10 = DXF source=dwg-spline-2010-dxf
? twin D10 T10 types=SPLINE,APPID
? recode D10 types=SPLINE
? versions D D10
? versions D D13
```

Righe da controllare: `twin` con N1 in 2010, 2013 e 2018, con l'eccezione
dichiarata `different A7 SPLINE <codice>`, il primo gruppo che non torna (i
nodi 40, se AutoCAD li ha diversi come per S5 della 0.8.2, altrimenti un
punto 10); ogni altra spline senza differenze. `twin … types=SPLINE,APPID`
del 2010 con le due `APPID` del DWG che il DXF non ha come `dwg-only APPID 2`
(risultati di dwg-analisi, `extra_by_type` di LibreDWG su `dwg-spline-2010`),
mai anche come `extra` (PT4, esiti disgiunti). `recode`
`same`. `entity` dall'oracolo solo per spline il cui gemello ha gli stessi dati
del documento: `A5` (punti calcolati, entro 1e-9) e `90` (forma del DXF);
**non** per `8C`, `8D` e `91`, che nel documento hanno anche i punti di
passaggio e nel gemello no (decisione del 2026-12-14): la riga del rapporto li
mostra. `versions` fra 2018 e 2010: `different entities 8C; different
entities 8D; different entities 91`, **differenze dichiarate** (PT4, punto
5): nel DWG 2010 queste tre spline hanno i punti di controllo e l'XDATA
`ACAD_SPLINE_DATA`, non i punti di passaggio, che il documento del 2018 tiene
(punto 2) e il rapporto scrive come `fit` (fonte: analisi di dwg-analisi,
§ 9.2, la tabella «Nel DWG 2010»; i gemelli, con 74 = 0 in tutte e due le
versioni, non lo mostrano). Ogni altra entità e ogni record sono uguali: le
`APPID` e i gruppi che cambiano con la versione (il `348 0` dei `LAYER`) non
sono nel rapporto; `A5`–`A8` hanno i punti di passaggio in tutte le versioni;
la `90` passa dalla forma del DWG 2018 a quella del DWG 2010, uguale entro la
fascia di N1. `versions` fra 2018 e 2013: `same`. Il controllo dei punti nel
documento resta in `entity` e in `twin`, che non cambiano.

- **Strumenti:** `twin`, `recode` e le definizioni `DWG` annunciate da PT33 (vere con PT4); le domande dell'oracolo su un disegno `DWG` dal gemello (PT5, strada **A**); le fonti da RT10. Tutto in «Dipende da» del RT.
- **Dipendenze:** PT24, con tabelle e blocchi (PT13, PT14). `versions` confronta i documenti: un tipo ancora grezzo (l'`ELLIPSE` prima di PT15) è `unhandled ELLIPSE` in tutti e due e non cambia la risposta.
- **Fonte:** i gemelli di AutoCAD; la fascia N1 da `spline_fit.hpp` di solid-space `v0.4.0`; i conteggi `dwg-only` da dwg-analisi a `e8a419e`.
- **Risposte condivise:** nessuna: le domande hanno `types=` sui tipi del pacchetto, e le domande dell'oracolo su un disegno `DWG` le risponde il gemello.
- **Regole già scritte:** ADR 0059, punti 1, 4 e 5; D3, D7, D11 e D14 della 0.8.2; la regola N1 (piano, sezione 5); PT4 (`twin`).
