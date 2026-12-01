# [0.8.2-PT30] Misura dei pacchetti della 0.8.2 (#442)

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: strumento del metodo e documento
- **Dipende da:** PT29, l'ultimo pacchetto della tappa: la misura conta tutte
  le pull request della 0.8.2, quindi parte quando le altre issue del
  milestone `v0.8.2` sono chiuse
- **Modulo:** documenti (lo script c'è già)
- **Da leggere:** [DECISIONI.md](../../DECISIONI.md), 2026-11-10, «Pacchetti
  medi»; le misure della [0.8](../0.8/misura-pacchetti.md) e della
  [0.8.1](../0.8.1/misura-pacchetti.md); la scheda della 0.8.1
  [PT39](../0.8.1/PT39-misura-pacchetti.md); `scripts/misura_pacchetti.py`; il
  piano della 0.8.2, sezione 6

## File

- `docs/tappe/0.8.2/misura-pacchetti.md` (nuovo)
- `scripts/misura_pacchetti.py` solo se serve per leggere la 0.8.2, con i suoi
  test e senza cambiare i calcoli

## Cosa fare

1. Rifai la misura **con lo script e il metodo della 0.8.1**, su tutte le pull
   request della 0.8.2: stesse tabelle, stesse definizioni.
2. Confrontala con le misure della 0.8 e della 0.8.1 e con il piano: per ogni
   pacchetto, difficoltà, fascia e impegno previsti contro quello che è
   successo; a parte i pacchetti scritti prima e dopo il contratto della
   gemella, perché il piano in due tempi si giudica da lì.
3. La velocità della catena, per Tecnigrafo soltanto, contro la 0.8.1.
4. Nessuna proposta nuova sulla #442.

## Regole della tappa che valgono qui

- Nessuna: il metodo non cambia.

## Test richiesti

- Solo quelli dello script, se lo tocchi.

## Fatto quando

- Il documento della misura è unito, con le cifre della 0.8.2 accanto a
  quelle della 0.8 e della 0.8.1.
