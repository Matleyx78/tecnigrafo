# [0.8.3-PT5] Oracolo e fonti: i DWG con il loro gemello

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: infrastruttura dei riferimenti; le autoprove
  di `controlla_casi.py --self-test` e di `scripts/sorgenti.py` nella CI
- **Dipende da:** —
- **Modulo:** `tests/verifica/oracolo/` (Python) e `scripts/sorgenti.py`, più
  i loro test e il README
- **Da leggere:** [ADR 0020](../../adr/0020-fuzzing-e-oracolo-ezdxf.md) e
  [ADR 0011](../../adr/0011-modalita-di-controllo.md), punto 6 (l'oracolo non
  legge Tecnigrafo); [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md),
  punto 16; [docs/verifica/casi.md](../../verifica/casi.md),
  «`tests/verifica/sorgenti.json`»; `tests/verifica/oracolo/controlla_casi.py`
  (`DEFINITION`, `check_case`, `self_test`), `ezdxf_attesi.py`
  (`print_answers`), `scripts/sorgenti.py`; `cmake/TecnigrafoVerifica.cmake`
  (che legge i campi delle fonti); [dxf-di-prova.md](dxf-di-prova.md), «Come
  si usano»

## File

- `scripts/sorgenti.py`, `scripts/sorgenti_test.py`
- `tests/verifica/oracolo/controlla_casi.py`, `ezdxf_attesi.py`, `README.md`
- `docs/verifica/casi.md` (i due campi nuovi delle fonti)
- `cmake/TecnigrafoVerifica.cmake` **solo se** non accetta i campi in più (la
  scheda lo permette); oggi li ignora

## Cosa fare

1. **Due campi facoltativi delle fonti**: `"format"` (`"dxf"`, il valore
   predefinito, o `"dwg"`) e `"twin"` (il nome di un'altra fonte, solo con
   `"format": "dwg"`, obbligatorio lì). `scripts/sorgenti.py controlla`
   accetta solo questi campi in più, controlla che `twin` nomini una fonte DXF
   che esiste in uno dei file e che un nome non sia gemello di due DWG. Il
   download di CMake non cambia: controlla nome e SHA-256 anche dei file
   binari (provalo con un file binario nelle autoprove di `prova/` se non è già
   coperto).
2. **L'oracolo legge il gemello.** In `controlla_casi.py` la definizione
   `D = DWG source=<nome>` vale come `D = DXF source=<gemello>`: ogni domanda
   che l'oracolo sa rispondere (`version`, `units`, `count`, `unhandled`,
   `entity`, `layers`, `linetypes`, `blocks`, `styles`, `dimstyles`,
   `generated`, `grid`, `attdisp`) si risponde con ezdxf **dal DXF gemello di
   AutoCAD**, che è il riferimento del DWG (strada **A** per tutti i RT della
   tappa). `D = DWG file=<nome>` non si dichiara con l'oracolo (non ha
   gemello): un caso così è un errore dell'oracolo, con un messaggio chiaro. Le
   domande che l'oracolo non conosce (`twin`, `versions`, `recode`, `raw`) si
   lasciano a Tecnigrafo, come oggi.
3. **Le risposte stampate** («Oracolo ezdxf: answers») saltano le fonti
   `"format": "dwg"` (ezdxf non legge i DWG) e, sotto ogni gemello, dicono di
   quale DWG lo è.
4. Il README dice le due regole.

## Regole della tappa che valgono qui

- L'oracolo non legge mai Tecnigrafo né LibreDWG (ADR 0011, punto 6): un DWG
  lo legge solo attraverso il gemello di AutoCAD.

## Test richiesti

- Autoprove di `controlla_casi.py`: un caso `D = DWG source=x` con `x` gemello
  di un DXF scritto a mano risponde come `DXF source`; un DWG senza `twin` e
  un `twin` che non esiste sono errori; le risposte stampate saltano il DWG.
- `sorgenti_test.py`: i campi nuovi accettati e rifiutati come sopra.

## Fatto quando

- Le autoprove passano nella CI; un caso con `D = DWG source=` e domande
  dell'oracolo si controlla sul gemello.
