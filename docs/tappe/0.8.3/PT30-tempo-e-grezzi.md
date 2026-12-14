# [0.8.3-PT30] Tempo di `dwg-grande` e lista di lavoro dei grezzi

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: una misura e un documento (i casi finali con i
  gemelli interi sono di RT27, scritti da Codex)
- **Dipende da:** PT12, PT15–PT26 (tutti i tipi)
- **Modulo:** documenti (`docs/formati/`) e un banco in `tests/bench/`
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti
  11 e 18, e i rischi; la scheda della [1.0](../1.0-stabilita.md) (l'obiettivo
  di tempo: un milione di segmenti aperti in meno di 5 s);
  `tests/bench/selection_bench.cpp` (come è fatto un banco); l'analisi di
  dwg-analisi, §§ 2.1 e 6.3; [dxf-di-prova.md](dxf-di-prova.md)

## File

- `tests/bench/dwg_bench.cpp` (nuovo) e la sua riga in `tests/CMakeLists.txt`
  (file comune)
- `docs/formati/dwg.md` (nuovo)

## Cosa fare

1. **Tempo** (rischio dell'ADR 0062): un banco che legge `dwg-grande-2018` con
   `readDwg` (dalla cartella delle fonti, se c'è; altrimenti salta) e scrive il
   tempo, separato fra contenitore, decodifica, gruppi e assemblatore; come gli
   altri banchi, non è un controllo della CI. Il pacchetto lo fa girare in CI
   una volta (in Release, nel job dove gira la verifica) e scrive in
   `docs/formati/dwg.md` il tempo, la macchina e il confronto con l'obiettivo
   della 1.0 riportato a 100.000 linee (0,5 s). Se l'obiettivo non torna, lo
   scrive con la parte che pesa di più: è materiale per la 1.0, non un arresto.
2. **Lista di lavoro dei grezzi** (ADR 0062, punto 11): in
   `docs/formati/dwg.md` ogni tipo che resta grezzo, con il motivo (formato
   chiuso, nessuna fonte giusta, tipo raro) e la fonte che c'è per
   decodificarlo un giorno (ACadSharp, LibreDWG, nessuna), e dove compare nei
   file di prova; `VIEW`, `ACAD_TABLE`, `TABLECONTENT`, `TABLEGEOMETRY`,
   `3DSOLID`, `REGION`, `BODY`, `ACSH_*`, `ACAD_EVALUATION_GRAPH`,
   `ACDBASSOCPERSSUBENTMANAGER`, `ACDBPERSSUBENTMANAGER`, immagini, OLE,
   proxy, oggetti delle applicazioni verticali. Più la sezione «come si
   seguono le fonti» con la riga della prima pausa (ADR 0062, punto 18).

## Regole della tappa che valgono qui

- Il tempo è una misura, non un obiettivo della 0.8.3 (la 1.0 lo chiede).
- File comuni: `tests/CMakeLists.txt`.

## Test richiesti

- Il banco compila e salta senza la fonte.

## Fatto quando

- `docs/formati/dwg.md` ha il tempo e la lista; la CI è verde.
