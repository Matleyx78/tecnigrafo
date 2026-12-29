# [0.8.6-PT13] `io` e `script`: `POINT`, `XLINE` e `RAY` da DXF, `.cadx` e DWG, nel rapporto e nelle domande

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[0.8.6-RT13]` (#…), agente codex, fascia forte
- **Dipende da:** PT3, PT22, RT13
- **Modulo:** `io` e `script`
- **Da leggere:** [ADR 0064](../../adr/0064-punti-e-rette-illimitate.md), punto 1;
  [ADR 0018](../../adr/0018-conservazione-dati-non-gestiti.md);
  `io/src/dxf_line.cpp` e `dxf_solid.cpp` (un codec), `dxf_entities.cpp`,
  `dxf_header.cpp`; la scheda
  [0.8.3-PT15](../0.8.3/PT15-entita-semplici.md); `script/src/report.cpp`,
  `question_table.cpp`, `entity_reader.cpp`;
  [rapporto.md](../../verifica/rapporto.md), «Come cresce il formato»

## File

- `io/src/dxf_point.cpp`, `io/src/dxf_construction_line.cpp` (nuovi),
  `io/src/dxf_entities.cpp`, `io/src/dxf_header.cpp`, `io/CMakeLists.txt`
- `script/src/report.cpp`, `script/src/entity_reader.cpp`, `script/src/script.cpp`,
  `script/src/question_table.cpp`
- `tests/verifica/oracolo/ezdxf_attesi.py`
- `docs/verifica/rapporto.md`, `docs/verifica/domande.md`,
  `docs/verifica/script.md`,
  `docs/formati/` dove elenca i tipi gestiti
- `tests/io/dxf_point_test.cpp`, `tests/io/dxf_construction_line_test.cpp`
  (nuovi), test di `script`

## Cosa fare

1. **Tre codec**, come `kLineCodec`: i gruppi del modello una volta sola, gli
   altri negli extra, Z e spessore nei `placement`. Restano **non gestiti**: una
   normale diversa da `(0,0,±1)`, una direzione con Z diversa da 0 o nulla, un
   gruppo che manca o si ripete. Con la normale `(0,0,−1)` valgono le regole della
   `LINE`: i punti sono nel sistema globale.
2. **`$PDMODE` e `$PDSIZE`** passano dai dati conservati al `PointStyle` del
   documento, e si riscrivono da lì. Un valore che AutoCAD non ammette resta
   com'è nel file e vale 0 per il disegno.
3. **DWG:** la 0.8.3 decodifica già i tre tipi e le due variabili e li passa
   all'assemblatore del DXF. Qui diventano entità senza toccare `io/src/dwg`; se
   non basta, fermati e scrivilo nella issue. I bit originali restano al loro
   posto per la 0.8.4.
4. **Blocchi:** le tre entità entrano nelle definizioni, e `-INSERT` di un file non
   le conta più fra quelle che non si possono portare.
5. **Rapporto:**

   ```
   POINT position=10,20
   XLINE base=0,0 direction=1,0
   RAY start=0,0 direction=0,1
   ```

   con `angle=` solo se diverso da 0, e `point style: <mode> <size>` dopo
   `lwdisplay:`, solo se diverso da `0 0`. Le stesse forme nelle definizioni delle
   domande.
6. **Domande:** `bbox` di una retta è `empty`, `length` è `none`; `distance`,
   `closest`, `inside`, `crosses` e `snaps` rispondono come PT3.
7. **Annuncio per PT14:** `!osnap nod` e `modes=nod` in `script.md` e
   `domande.md`, come i modi della 0.8.1 prima del loro pacchetto: lo script si
   legge e si ferma con `not implemented yet`.
8. **Oracolo ezdxf:** i tre tipi fra quelli attivi (strada B di
   [0000-pacchetto.md](../0000-pacchetto.md): fino a questo pacchetto i casi non
   dichiarano `; oracle: ezdxf`, e dopo il merge una piccola pull request di soli
   riferimenti rimette la dichiarazione).

## Regole della tappa che valgono qui

- Niente si scarta in silenzio (ADR 0006): un file letto e riscritto è uguale.
- I casi già uniti che cambiano li corregge RT13, con `; cambia con #<PT13>` e la
  riga nel suo file di `in-attesa/`; questo pacchetto non tocca i casi.

## Test richiesti

- Ogni gruppo mancante, ripetuto, non numerico; le normali; direzione nulla.
- Andata e ritorno in DXF e `.cadx`, con extra e XDATA; un blocco con i tre tipi,
  inserito a scala non uniforme ed esploso.
- `PDMODE` 35 e `PDSIZE` −3 letti, riscritti e annullati.

## Fatto quando

- I casi di RT13 passano, compresi quelli già uniti che cambiano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/punti-e-rette/dxf/domande.tgq
D = file @sources/autocad-rette
? entity D <handle di una XLINE>
? bbox <la stessa>
? roundtrip D
? unhandled D
```

- **Strumenti:** le domande di `main`.
- **Dipendenze:** #1255, #1257 e #1259 della 0.8.3, che hanno i casi dei DWG da
  correggere; le fonti `autocad-punti` e `autocad-rette`.
- **Risposte condivise:** sì. Casi già uniti da correggere, trovati il
  2026-12-29: `dwg/entita-semplici-non-gestiti`, `apertura/open-dwg`,
  `dxf/r11-public`, `dxf/conservazione-xdata`,
  `dxf-blocchi/blocchi-grezzi-e-spazio-carta`. RT13 rifà la ricerca su tutti i
  casi, `dati.dxf` scritti a mano compresi, e su `dxf-test-file`.
- **Regole già scritte:** l'ordine dei campi in
  [rapporto.md](../../verifica/rapporto.md); ADR 0018, punto 6.
