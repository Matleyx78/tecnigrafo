# [0.8.3-PT2] CI: LibreDWG nella CI Linux

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: infrastruttura della CI; la prova è il passo
  stesso, sui DWG di prova
- **Dipende da:** —
- **Modulo:** `.github/workflows/ci.yml` (la scheda lo permette) e uno script
  Python in `tests/verifica/libredwg/`
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti
  1, 16 e 17; [ADR 0038](../../adr/0038-ci-dei-due-progetti.md);
  `.github/workflows/ci.yml` (job `verifica`, la cache di
  `build/verifica-sorgenti`); il banco di `Matleyx78/dwg-analisi`
  ([`bench/build.sh`](https://github.com/Matleyx78/dwg-analisi/blob/e8a419e/bench/build.sh)
  e [`bench/versions.env`](https://github.com/Matleyx78/dwg-analisi/blob/e8a419e/bench/versions.env)),
  che costruisce LibreDWG 0.15 con CMake senza le parti facoltative

## File

- `.github/workflows/ci.yml` (solo il job `verifica`: costruzione in cache e
  il passo nuovo)
- `tests/verifica/libredwg/leggi.py` (nuovo) e `tests/verifica/libredwg/leggi_test.py`
  (nuovo)
- `tests/verifica/libredwg/README.md` (nuovo)

## Cosa fare

1. **LibreDWG come programma separato**, mai come dipendenza del programma né
   dei test C++ (ADR 0062, punto 1): nel job `verifica` (Ubuntu 24.04) si
   scarica il sorgente della release **0.15** da GitHub
   (`LibreDWG/libredwg`, commit `a8f182c`, controllato con lo SHA-256
   dell'archivio scritto nel workflow), si costruiscono con CMake solo
   `dwgread` e `dwg2dxf`, senza le parti facoltative, e si tengono in
   `actions/cache` con la chiave della release. Una cache trovata si usa solo
   dopo aver controllato che i due programmi rispondano a `--version` con
   `0.15`.
2. **`leggi.py <cartella delle fonti> <dwgread>`**: legge
   `tests/verifica/sorgenti.json` e `tests/verifica/sorgenti/*.json` e, per
   ogni fonte con `"format": "dwg"` (PT5), esegue `dwgread -O JSON` sul file,
   con un tempo massimo di 60 s. Esito per file: `ok` se esce con 0 e lo
   standard error non ha righe `ERROR`; altrimenti `error` con le prime righe.
   Stampa un riepilogo ed esce con 1 se un file non va. È il controllo «legge
   senza errori» delle decisioni del 2026-12-02: nella 0.8.3 gira sui DWG di
   AutoCAD (deve passare su tutti, salvo gli
   [errori noti](../../../tests/verifica/libredwg/README.md#errori-noti-di-libredwg)
   dichiarati nello script), nella 0.8.4 girerà anche su quelli scritti
   da Tecnigrafo. **Niente confronti di uguaglianza** con LibreDWG.
3. Il passo `LibreDWG reads the DWG sources` nel job `verifica`, dopo il
   download delle fonti; se non ci sono fonti DWG (prima di RT10) stampa che
   non ce ne sono ed esce con 0.
4. Il README dice a che cosa serve, la release fissata, che non è mai un
   riferimento e come si cambia la release (ADR 0062, punto 18).

## Regole della tappa che valgono qui

- LibreDWG non entra nel repository: si scarica alla release fissata (come il
  banco di dwg-analisi).
- Niente controlli d'uguaglianza con LibreDWG (DECISIONI.md, 2026-12-02).

## Test richiesti

- `leggi_test.py`: fonti finte con un `dwgread` finto (uno script che esce con
  0, con 1, con `ERROR` su standard error, che non finisce in tempo); una fonte
  senza `format` non si legge; nessuna fonte DWG dà 0.

## Fatto quando

- Il passo gira nel job `verifica` ed è verde e, senza fonti DWG, il log lo
  dice; i test di `leggi_test.py` passano. La CI è verde.
- La lettura dei DWG di prova veri non si verifica qui: quando questo
  pacchetto si unisce le fonti DWG non ci sono ancora. La verifica la fa la
  pull request di RT10, che le aggiunge e controlla nel log del passo un `ok`
  per ogni DWG ([PT10](PT10-read-dwg.md), «LibreDWG sui file veri»).
