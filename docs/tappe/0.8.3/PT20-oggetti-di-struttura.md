# [0.8.3-PT20] `io`: oggetti di struttura e ordine di `OBJECTS`

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT20]` (#…), agente codex, fascia leggera
- **Dipende da:** PT10 (registro; `dwg_order_objects.cpp`, catena), PT13 (le
  `APPID`: il gruppo 1001 della XDATA, con `ACAD` nei dizionari e
  `ACAD_PSEXT` nei `LAYOUT`), RT20
- **Modulo:** `io` (`io/src/dwg/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 2–4, 11 e 17; le schede [PT9](PT9-descrizione-unica.md) (la descrizione e i dati comuni) e [PT10](PT10-read-dwg.md) (il registro, gli ordini, i grezzi); in ACadSharp `DwgObjectReader.cs` (`readDictionary`, `readDictionaryWithDefault`, `readPlaceHolder`, `readXRecord`, `readDictionaryVar`, `readLayout`, `readScale`, `readGroup`, `readSortentsTable`); in LibreDWG `dwg.spec`; l'analisi, §§ 2.2 e 2.4 (il 6 e il 102/360 dei `LAYOUT`; gli oggetti di round-trip del 2010 e del 2013); i gemelli `dwg-vuoto`, `dwg-layout`, `dwg-non-gestiti`, `dwg-spline`

## File

- `io/src/dwg/dwg_objects.hpp`, `io/src/dwg/dwg_objects.cpp` (nuovi)
- `io/src/dwg/dwg_order_objects.cpp` (catena con PT10)
- `tests/io/dwg_objects_test.cpp` (nuovo)
- `io/src/dwg/dwg_types.cpp` e `io/src/dwg/dwg_types.hpp` (file comuni: le righe dei tipi, in ordine alfabetico)
- `io/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)

## Cosa fare

1. Le descrizioni di `DICTIONARY`, `ACDBDICTIONARYWDFLT`, `ACDBPLACEHOLDER`,
   `XRECORD` (con i gruppi di ogni tipo), `DICTIONARYVAR`, `LAYOUT`, `SCALE`,
   `GROUP`, `SORTENTSTABLE`.
2. **Ordine di `OBJECTS`** (`dwg_order_objects.cpp`): la visita di AutoCAD a
   partire dal dizionario radice, ricavata dai gemelli 2018 (il dizionario
   radice, poi i suoi oggetti e quelli che possiedono, nell'ordine in cui il
   gemello li scrive; in `dwg-entita-base-2018-dxf`: `C`, `A1`, `7E`, `63`,
   `6A`, `D`…); gli oggetti che la visita non raggiunge in fondo, per handle.
3. Gli oggetti di round-trip **del DWG** (2010 e 2013) si scrivono come gli
   altri: nel confronto sono `dwg-only` (PT4).

## Regole della tappa che valgono qui

- Una descrizione per tipo, che legge, scrive ed elenca i gruppi (ADR 0062, punto 3); i campi dal lettore di ACadSharp e da LibreDWG, incrociati e controllati sui gemelli; le letture sbagliate delle due librerie (analisi, §§ 2.2, 2.3, 7, 9.2) non si copiano.
- Il riferimento è il gemello di AutoCAD: dove le due fonti e il gemello non tornano, fa testo il gemello (DECISIONI.md, 2026-12-02).
- Provenienza e avvisi nei file (ADR 0062, punto 17).
- File comuni: `dwg_types.cpp` e `.hpp`, `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- Un `XRECORD` con gruppi di ogni tipo, un `LAYOUT` con il nome della vista di
  stampa vuoto, un `GROUP`, un `SORTENTSTABLE`: andata e ritorno e gruppi
  uguali al gemello.
- L'ordine di `OBJECTS` su un disegno costruito con dizionari annidati.

## Fatto quando

- I casi di RT20 passano (`twin` e `recode` con `types=` sui tipi del pacchetto, nelle tre versioni); la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/dwg/oggetti/domande.tgq
D = DWG source=dwg-vuoto-2018
T = DXF source=dwg-vuoto-2018-dxf
; cambia con #<issue di PT20>
? twin D T types=DICTIONARY,ACDBDICTIONARYWDFLT,ACDBPLACEHOLDER,XRECORD,DICTIONARYVAR,LAYOUT,SCALE
? recode D types=DICTIONARY,ACDBDICTIONARYWDFLT,ACDBPLACEHOLDER,XRECORD,DICTIONARYVAR,LAYOUT,SCALE
D10 = DWG source=dwg-vuoto-2010
T10 = DXF source=dwg-vuoto-2010-dxf
? twin D10 T10 types=DICTIONARY,ACDBDICTIONARYWDFLT,ACDBPLACEHOLDER,XRECORD,DICTIONARYVAR,LAYOUT,SCALE
L = DWG source=dwg-layout-2013
M = DXF source=dwg-layout-2013-dxf
? twin L M types=LAYOUT,DICTIONARY
N = DWG source=dwg-non-gestiti-2018
O = DXF source=dwg-non-gestiti-2018-dxf
? twin N O types=GROUP,SORTENTSTABLE
```

Righe da controllare: `twin` senza differenze, quindi con i soli conteggi
attesi (i conteggi non accompagnano `same`, PT4): nel 2018 `not-in-dwg
XRECORD 1` (un xrecord del DXF che il DWG non ha); nel 2010 `not-in-dwg
DICTIONARY 30; not-in-dwg XRECORD 33; dwg-only DICTIONARY 31; dwg-only XRECORD
33`; nel 2013 i conteggi del suo file; `same` dove non ce ne sono. Un oggetto
del 2010 che il nostro DXF scrive, che è nella mappa degli handle e che il
gemello non ha, è `dwg-only` e mai anche `extra` (PT4, esiti disgiunti).
`recode` `same`.
Niente oracolo: le domande sono tutte di Tecnigrafo (il caso non si dichiara
`; oracle: ezdxf`).

- **Strumenti:** `twin`, `recode` e le definizioni `DWG` annunciate da PT33 (vere con PT4); le domande dell'oracolo su un disegno `DWG` dal gemello (PT5, strada **A**); le fonti da RT10. Tutto in «Dipende da» del RT.
- **Dipendenze:** PT20; i nomi delle `APPID` nella XDATA dei dizionari e dei `LAYOUT` (PT13), in «Dipende da» di PT20: finché la tabella è grezza resta grezzo anche chi ne chiede un nome ([PT10](PT10-read-dwg.md), punto 1.3).
- **Fonte:** i gemelli di AutoCAD; i conteggi `not-in-dwg` e `dwg-only` dai risultati di dwg-analisi a `e8a419e` (`risultati/lettura/dettagli/libredwg/dwg-vuoto-*.json`, `compare.by_type.*.missing` e `compare.extra_by_type`: 2018 XRECORD 1 mancante; 2010 DICTIONARY 30 e XRECORD 33 mancanti, DICTIONARY 31 e XRECORD 33 in più; 2013 DICTIONARY 5 e XRECORD 8 mancanti, DICTIONARY 5 e XRECORD 7 in più), che il RT ricontrolla con gli «Handles DXF … vs 2018» dei `.txt`.
- **Risposte condivise:** nessuna: le domande hanno `types=` sui tipi del pacchetto, e le domande dell'oracolo su un disegno `DWG` le risponde il gemello.
- **Regole già scritte:** ADR 0062, punto 4 (round-trip); PT4 (le regole di `twin`); ADR 0018, punto 6.
