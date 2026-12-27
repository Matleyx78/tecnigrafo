# [0.8.3-PT11] `io`: variabili d'intestazione, prima parte

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: le variabili si leggono in sequenza e
  l'intestazione si confronta intera con il gemello in RT12, dopo
  [PT12](PT12-intestazione-2.md); test di unità
- **Dipende da:** PT10 (`dwg_header.cpp`, catena)
- **Modulo:** `io`
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti
  2–4; la scheda [PT9](PT9-descrizione-unica.md) e la sorella
  [PT12](PT12-intestazione-2.md); in ACadSharp `4ef6c6a`
  `IO/DWG/DwgStreamReaders/DwgHeaderReader.cs`; in LibreDWG 0.15
  `src/header_variables.spec` e `src/header_variables_dxf.spec` (l'ordine del
  DXF); i gemelli `dwg-vuoto-*-dxf` e `dwg-entita-base-*-dxf` (sezione
  `HEADER`); i risultati di dwg-analisi sull'intestazione
  ([`risultati/lettura/dettagli/`](https://github.com/Matleyx78/dwg-analisi/tree/e8a419e/risultati/lettura/dettagli),
  campo `compare.header`: le variabili che ognuna delle due librerie sbaglia)

## File

- `io/src/dwg/dwg_header.cpp`, `io/src/dwg/dwg_header.hpp` (catena con PT10
  e PT12)
- `io/src/dwg/dwg_header_vars.hpp`, `io/src/dwg/dwg_header_vars_a.cpp`
  (nuovi)
- `io/CMakeLists.txt` (file comune)
- `tests/io/dwg_header_test.cpp` (nuovo), `tests/CMakeLists.txt` (file comune)

## Cosa fare

1. **La sezione `AcDb:Header`** con la descrizione unica (PT9): le variabili
   nell'ordine dei bit del DWG 2010–2018, **dall'inizio fino al blocco delle
   variabili di quota escluso** (la prima è quella che `header_variables.spec`
   mette dopo gli handle dei valori correnti: il confine esatto lo scrive il
   pacchetto nel commento, e PT12 parte da lì). Ogni variabile con la sua
   codifica, le sue versioni e il suo nome e codice DXF (`$INSUNITS` 70,
   `$TDCREATE` 40…), o nessuno per le variabili solo-DWG. `$DIMSTYLE` e
   `$CMLSTYLE` sono handle dei valori correnti, quindi sono **di questa parte**:
   finché il loro record è grezzo si omettono (punto 3), e `$DIMSTYLE` arriva
   da sé con i `DIMSTYLE` di [PT14](PT14-blocchi.md), che lo aspetta.
2. **L'ordine del DXF**: la lista delle variabili nell'ordine in cui AutoCAD le
   scrive nel DXF di ogni versione (dai gemelli: il 2010 ne ha meno del
   2018), per tutte le variabili, anche quelle della seconda parte; quelle che
   PT12 non ha ancora letto non si scrivono.
3. **Valori calcolati per il DXF**: le date (`$TDCREATE`, `$TDUCREATE`,
   `$TDUPDATE`, `$TDUUPDATE`, `$TDINDWG`, `$TDUSRTIMER`) dal giorno giuliano e
   dai millisecondi del DWG, `giorno + millisecondi / 86400000`, in `double`
   (regola N2 per il confronto); `$ACADMAINTVER` e `$DWGCODEPAGE` come li
   scrive AutoCAD (`ANSI_1252`, non `ansi_1252`); i nomi dove il DWG ha un
   handle (`$CLAYER`, `$TEXTSTYLE`, `$CELTYPE`…) con il risolutore di PT9.
   Se il nome non è risolvibile, omettere il gruppo 9 e tutti i gruppi di
   valore di quella variabile. Le altre si scrivono nell'ordine del DXF.
   Il documento assume per la variabile omessa il valore che avrebbe
   leggendo un DXF senza quella variabile. I byte originali restano in
   `AcDb:Header` (PT10, punto 1.6). Aggiungere una volta per variabile
   in `ReadReport::warnings`:
   `header variable <VAR> kept as DWG data: <TIPO DEL RECORD> <handle del record> cannot be read`
   (nome DXF della variabile, compreso `$`, e handle esadecimale).
4. `$ACADVER`, `$DWGCODEPAGE`, `$HANDSEED` e `$INSUNITS` vanno nel modello
   come per il DXF (ADR 0018, punto 2): l'assemblatore li prende dai gruppi.
5. La riga di provenienza dei campi (ACadSharp, LibreDWG) come in PT9.

## Regole della tappa che valgono qui

- Le variabili che ACadSharp o LibreDWG leggono male (analisi, § 5.1:
  ACadSharp ne cambia circa 9 e ne perde 3, LibreDWG cambia `$CECOLOR`,
  `$CMLSTYLE`, `$INTERFERECOLOR`) si prendono dall'altra e si controllano sul
  gemello.
- File comuni: `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- L'intestazione della prima parte scritta con `BitOut` e riletta, nelle tre
  versioni, con i gruppi nell'ordine del DXF; le date (un valore con i
  millisecondi a 0 e uno a 86399999).
- `$CLAYER` punta al `LAYER 12` illeggibile, unico guasto. Con il
  risolutore che restituisce `std::nullopt` per `12`, verificare che
  `HEADER` conservi tutti i gruppi attesi, nello stesso ordine, eccetto
  quelli di `$CLAYER`. Il documento assemblato come per `OPEN` ha il
  layer corrente `0` e conserva le altre variabili, compreso un valore
  non predefinito di `$INSUNITS`. Il rapporto contiene una sola volta
  `header variable $CLAYER kept as DWG data: LAYER 12 cannot be read`.

## Fatto quando

- I test passano; la CI è verde. L'intestazione intera la verifica RT12.
