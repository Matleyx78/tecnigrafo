# [0.8.4-PT18] `script` e CI: il sigillo dei DWG e LibreDWG sui nostri file

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: infrastruttura di verifica, provata dai suoi test
- **Dipende da:** PT17
- **Modulo:** `script` (più `scripts/` e `tests/verifica/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 13 e 16; `script/tool/main.cpp`; `tests/verifica/libredwg/leggi.py` e il suo README; [verifica/casi.md](../../verifica/casi.md); piano, sezione 7

## File

- `script/tool/main.cpp` (il comando `convert`)
- `scripts/sigillo.py`, `scripts/sigillo_test.py` (nuovi)
- `tests/verifica/sigillo/elenco.json`, `tests/verifica/sigillo/README.md` (nuovi)
- `tests/verifica/libredwg/leggi.py`, `tests/verifica/libredwg/leggi_test.py`
- `docs/verifica/sigillo.md` (nuovo)
- `.github/workflows/ci.yml`: **i passi li aggiunge a mano il responsabile** (punto 5)

## Cosa fare

1. **`tecnigrafo-script convert <ingresso> <uscita.dwg> [--version 2010|2013|2018]`:**
   legge un DWG, un DXF o un `.cadx` e scrive un DWG con `io::writeDwg`; per un DWG la
   versione è quella letta. Codici d'uscita: 0 fatto, 1 errore di `io`, 2 argomenti.
2. **L'elenco** `elenco.json`, una voce per DWG:

   ```json
   {"nome": "copia-dwg-quote-2018", "da": "dwg-quote-2018", "versione": "2018",
    "sha256": "…", "autocad": "2021", "seduta": "2027-01-04", "audit": 0}
   ```

   Un disegno che esce da uno script ha `"script": "<caso>"` al posto di `"da"`:
   `tecnigrafo-script run` esegue lo script, che finisce con `SAVEAS` in DWG (da PT20).
   `audit` diverso da 0 vuole anche `"motivo"`: è ammesso solo per un oggetto grezzo che
   punta a un oggetto cancellato (decisione 4 del 2026-12-31).
3. **`scripts/sigillo.py`:**
   - `scrivi <cartella>`: scrive tutti i DWG dell'elenco e `da-provare.txt`, con quelli
     senza hash o con l'hash cambiato: è la cartella che va sul PC;
   - `controlla`: li riscrive e confronta gli hash. Una voce **senza** hash è in attesa e
     dà un avviso; una con l'hash **cambiato** è un errore, salvo che il suo nome sia in
     `tests/verifica/sigillo/in-attesa.txt`, con il pacchetto che l'ha cambiata;
   - `registra <esiti.json>`: mette gli hash accettati, legge il file che lo script di
     AutoCAD scrive sul PC (`nome`, `sha256`, `aperto`, `recupero`, `audit`, `prodotto`).
4. **LibreDWG** legge anche la cartella scritta da `sigillo.py`, con gli stessi errori
   noti dichiarati di oggi (`dwg-blocchi-2018`): un errore che ha già l'originale non è
   nostro, uno nuovo fa fallire il controllo.
5. **La CI.** Il token della macchina non può pubblicare modifiche a
   `.github/workflows` (0.8.3-PT30, #1255). Il pacchetto si consegna **senza** toccare
   `ci.yml` e scrive nella pull request i passi, pronti da incollare, con il punto
   esatto: `scripts/sigillo.py controlla` nei job di Linux release e di Windows release,
   e la lettura di LibreDWG nel suo job. Il responsabile li aggiunge al ramo della pull
   request; **sono gli unici di tutta la tappa**.
6. L'elenco parte con i DWG di prova nelle tre versioni, copie non modificate, senza
   hash: li mette la prima seduta.

## Regole della tappa che valgono qui

- Non si toccano `script/src/case_check.cpp` né `tests/verifica/CMakeLists.txt`: il
  sigillo è un controllo a parte.
- Nessun nome, percorso o dato personale negli esiti: lo script del PC li ripulisce, e
  `registra` rifiuta un campo che non conosce. Gli script di AutoCAD restano sul PC.

## Test richiesti

- `sigillo_test.py`: hash uguale, cambiato, mancante, cambiato ma in attesa; `registra`
  con un file rifiutato, con `audit` 1 senza motivo, con un campo sconosciuto.
- `convert`: un DWG di prova, una versione sbagliata, un ingresso che manca.
- `leggi_test.py`: un errore noto e uno nuovo su un DWG nostro.

## Fatto quando

- `scripts/sigillo.py controlla` dà solo avvisi su Linux e Windows, con gli stessi hash
  sui due sistemi (stampati nel log).
- LibreDWG legge le copie senza errori nuovi.
- I passi di `ci.yml` sono aggiunti dal responsabile e verdi.
