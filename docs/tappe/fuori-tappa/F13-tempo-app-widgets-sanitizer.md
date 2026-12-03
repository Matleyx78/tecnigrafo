# [F13] test: limite di tempo di `app_widgets` nelle build con i sanitizer

- **Tappa:** fuori tappa; corregge «main rosso» #1139 (decisione del
  2026-12-03, [DECISIONI.md](../../DECISIONI.md), «Limite di tempo di
  `app_widgets` con i sanitizer»)
- **Issue:** #1141
- **Difficoltà:** facile
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: cambia solo il limite di tempo di un test in
  ctest
- **Dipende da:** —
- **Modulo:** test (`tests/CMakeLists.txt`)

## Perché

`app_widgets` esegue tutta la suite `tg_app_tests` come un'unica voce di ctest
con `TIMEOUT 120`, un limite calcolato sulla CI di Windows (11,87 s, run
42464724166). Nel job **Linux (ASan, UBSan)**, in parallelo con gli altri test
(`ctest -j "$(nproc)"`), la suite durava già 101,25 s nell'ultima esecuzione
verde (377d45d, run 47079810088). Su e97bfe2 (run 47104890871, due tentativi)
è stata fermata a 120,15 s e 120,13 s mentre andava ancora avanti, e lo era già
su 9a55a2e (run 47036106211). Il codice in prova non ha difetti: il limite non
tiene conto delle build con i sanitizer.

## File

- `tests/CMakeLists.txt` (solo il limite di `app_widgets` e i commenti dei due
  test dell'interfaccia)

## Cosa fare

1. Applicare alle build con i sanitizer la regola già scritta nel commento di
   `app_widgets`: tre volte la durata misurata, arrotondata ai 30 s. Con una
   durata di circa 120 s il limite è **360 s**, solo quando
   `TG_SANITIZE OR TG_FUZZ` (la condizione già usata per
   `TG_CRASH_TEST_UNDER_SANITIZER`). Le altre build restano a 120 s.
2. Aggiornare il commento con la misura ASan e le due esecuzioni citate.
3. `app_gallery` cambia solo se la sua durata ASan supera la metà del limite
   (60 s). Misure dal log della CI, job Linux (ASan, UBSan): 4,65 s nella run
   47079810088, 8,43 s e 6,33 s nei due tentativi della run 47104890871.
   Resta a 120 s; il commento riporta la misura.
4. Il test non si disattiva e non si divide; non si toccano `.github/` né
   `cmake/`.

## Test richiesti

Nessun test nuovo: il test interessato è `app_widgets` stesso.

## Fatto quando

- Il job Linux (ASan, UBSan) della pull request è verde con `app_widgets`
  passato, e la sua durata è riportata nel riepilogo della pull request.
- Al merge la CI di `main` torna verde e chiude da sola la #1139.
