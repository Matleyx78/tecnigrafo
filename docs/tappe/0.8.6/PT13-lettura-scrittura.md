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
  `io/src/dxf_line.cpp` e `dxf_solid.cpp` (un codec), `dxf_blocks.hpp` (`ModelGroup`,
  `fillGroups`), `dxf_entities.cpp`,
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
   normale diversa da `(0,0,1)` e da `(0,0,−1)`, una direzione con Z diversa da 0 o
   nulla, un gruppo che manca o si ripete.

   **Con la normale `(0,0,−1)` valgono le regole della `LINE`** (decisione D13; ADR
   0064, punto 1): le coordinate sono globali e non si specchiano, l'entità ricorda
   l'estrusione (`flippedExtrusion`) e i gruppi 210/220/230 si riscrivono com'erano.

   **La rotazione del punto si converte qui, e solo qui** (ADR 0064, punto 1).
   `Point::angle` è la rotazione della figura nel disegno; il gruppo 50 è un'altra cosa:

   | Normale | Lettura | Scrittura |
   |---|---|---|
   | `(0,0,1)` o assente | `angle = −g50` | `g50 = −angle` |
   | `(0,0,−1)` | `angle = g50` | `g50 = angle` |

   In lettura il valore in gradi, con il suo segno, passa da `reducedDegreesToRadians`; in
   scrittura si riporta in [0°, 360°). Il gruppo che manca vale 0, e con `angle` 0 non si
   aggiunge. **Il gruppo 50 riscritto è uguale a quello letto:** il testo del file si
   conserva, e si riscrive com'era finché, riletto, dà lo stesso `angle`, come fa
   `fillGroups` per `INSERT` (`io/src/dxf_blocks.hpp`). Ricalcolarlo non basta: 30° in
   radianti e ritorno fa `30.000000000000004`.

   | Punto | Normale | Gruppo 50 | `angle` | Trattino di `PDMODE` 4 |
   |---|---|---|---|---|
   | `A5` di `autocad-punti` | +Z | 330 | 30° | 120° |
   | A (`8C`) di `autocad-punto-normale` | −Z | 150 | 150° | 240° |
   | B (`8E`) | −Z | 180 | 180° | 270° |
   | C (`90`) | +Z | assente | 0° | 90° |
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

   con `angle=` solo se diverso da 0: è `Point::angle` in gradi, la rotazione nel disegno,
   **non il gruppo 50**, e `rapporto.md` lo dice nella riga del campo; in fondo `z=`, `thickness=` ed `extrusion=` quando
   non sono quelle predefinite, come le altre entità; e `point style: <mode> <size>` dopo
   `lwdisplay:`, solo se diverso da `0 0`. Le stesse forme nelle definizioni delle
   domande.
6. **Domande:** `bbox` di una retta è `empty`, `length` è `none`; `distance`,
   `closest`, `inside`, `crosses` e `snaps` rispondono come PT3.
7. **Annuncio per PT14:** `!osnap nod` e `modes=nod` in `script.md` e
   `domande.md`, come i modi della 0.8.1 prima del loro pacchetto: lo script si
   legge e si ferma con `not implemented yet`.
8. **Oracolo ezdxf:** i tre tipi fra quelli attivi, anche con la normale `(0,0,−1)` e
   con la stessa conversione del gruppo 50
   (strada B di
   [0000-pacchetto.md](../0000-pacchetto.md): fino a questo pacchetto i casi non
   dichiarano `; oracle: ezdxf`, e dopo il merge una piccola pull request di soli
   riferimenti rimette la dichiarazione).

## Regole della tappa che valgono qui

- Niente si scarta in silenzio (ADR 0006): un file letto e riscritto è uguale.
- I casi già uniti che cambiano li corregge RT13, con `; cambia con #<PT13>` e la
  riga nel suo file di `in-attesa/`; questo pacchetto non tocca i casi.

## Test richiesti

- Ogni gruppo mancante, ripetuto, non numerico; direzione nulla.
- Le normali: `(0,0,1)`, assente, `(0,0,−1)` per ognuno dei tre tipi, inclinata (resta non
  gestita). Un `POINT` a `(10,20)` con 230 = −1 e il gruppo 50 a 330: posizione `10,20`,
  non `−10,20`, `angle` 330° e il file riscritto uguale; con 230 = 1 `angle` 30°.
- Il gruppo 50 riscritto com'era: `330.0`, `30`, `-30`, `390`, `0` e assente, con le due
  normali. Dopo una rotazione di 90° il gruppo cambia nel verso giusto con tutte e due.
- Andata e ritorno in DXF e `.cadx`, con extra e XDATA; un blocco con i tre tipi,
  inserito a scala non uniforme ed esploso.
- `$PDMODE` 35 e `$PDSIZE` −3 letti da un `ingresso.dxf` scritto a mano e riscritti
  uguali; un valore non ammesso; le variabili assenti. `autocad-punti` non basta: la sua
  ricetta rimette i valori di partenza e il DXF ha 0 e 0. L'annullamento del cambio è di
  [PT14](PT14-punto.md).

## Fatto quando

- I casi di RT13 passano, compresi quelli già uniti che cambiano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/punti-e-rette/dxf/domande.tgq
D = DXF source=autocad-rette
? roundtrip D   -> …
; cambia con #<PT13>
? entity D 8C   -> …
? bbox D:8C     -> …
? unhandled D   -> …
```

`8C` è una `XLINE` del file. `roundtrip` risponde già oggi e non cambia, quindi sta sopra
il confine; `entity` (oggi `unhandled XLINE`) e `unhandled` cambiano, e stanno sotto. Il
confine serve al controllo anticipato, e la strada B del punto 8 solo all'oracolo.

```text
# casi/punti-e-rette/punto-normale/domande.tgq
D = DXF source=autocad-punto-normale
? roundtrip D   -> …
; cambia con #<PT13>
? entity D 8C   -> …
? entity D 8E   -> …
? entity D 90   -> …
```

Da controllare: `position=` uguale ai gruppi 10 e 20, `angle=150`, `angle=180` e nessun
`angle=`; `extrusion=` nei primi due. Un terzo caso chiede `entity D A5` di `autocad-punti`:
`angle=30`.

- **Strumenti:** le domande di `main`.
- **Dipendenze:** #1255, #1257 e #1259 della 0.8.3, che hanno i casi dei DWG da
  correggere (chiuse); PT5 e PT6, che hanno i casi di questa tappa da correggere; le fonti
  `autocad-punti`, `autocad-rette` e `autocad-punto-normale`, tutte pubblicate.
- **Risposte condivise:** sì. Casi già uniti da correggere, trovati il
  2026-12-29: `dwg/entita-semplici-non-gestiti`, `apertura/open-dwg`,
  `dxf/r11-public`, `dxf/conservazione-xdata`,
  `dxf-blocchi/blocchi-grezzi-e-spazio-carta`. **E i casi di RT5 e RT6 che aprono
  `autocad-misure`**, che contiene un `POINT`, una `XLINE` e un `RAY`: cambiano l'avviso
  di `OPEN` e le righe del disegno, non quelle dei comandi. RT13 rifà la ricerca su tutti i
  casi, `dati.dxf` scritti a mano compresi, e su `dxf-test-file`.
- **Regole già scritte:** l'ordine dei campi in
  [rapporto.md](../../verifica/rapporto.md); ADR 0018, punto 6.
