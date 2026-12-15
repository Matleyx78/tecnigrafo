# [0.8.3-PT32] Misura dei pacchetti della 0.8.3 (#442)

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: strumento del metodo e documento
- **Dipende da:** PT31, l'ultimo pacchetto della tappa: la misura conta tutte
  le pull request della 0.8.3, quindi parte quando le altre issue del
  milestone `v0.8.3` sono chiuse
- **Modulo:** documenti (lo script c'è già)
- **Da leggere:** [DECISIONI.md](../../DECISIONI.md), 2026-11-10, «Pacchetti
  medi», e 2026-12-12 (le perdite di tempo nella misura);
  [LAVORO-IN-PARALLELO.md](../../LAVORO-IN-PARALLELO.md), sezione 8; le misure
  della [0.8.1](../0.8.1/misura-pacchetti.md) e della
  [0.8.2](../0.8.2/misura-pacchetti.md); la scheda della 0.8.2
  [PT30](../0.8.2/PT30-misura-pacchetti.md); `scripts/misura_pacchetti.py`;
  il piano della 0.8.3, sezione 6

## File

- `docs/tappe/0.8.3/misura-pacchetti.md` (nuovo)
- `scripts/misura_pacchetti.py` solo se serve per leggere la 0.8.3, con i suoi
  test e senza cambiare i calcoli

## Cosa fare

1. Rifai la misura **con lo script e il metodo della 0.8.2**, con `--perdite`,
   **subito** dopo l'ultimo merge (GitHub tiene gli eventi delle issue solo per
   un po'), su tutte le pull request della 0.8.3: stesse tabelle, stesse
   definizioni.
2. Confrontala con le misure della 0.8.1 e della 0.8.2 e con il piano: per
   ogni pacchetto, difficoltà, fascia e impegno previsti contro quello che è
   successo (giri di revisione, arresti, righe); in particolare se i pacchetti
   dei tipi, tutti medi e con riferimenti leggeri, hanno retto, e quanto è
   costata la catena delle fondamenta (PT6 → PT8 → PT9 → PT10).
3. Le ore ferme per causa e le tre misure, come vuole la decisione del
   2026-12-12.

## Regole della tappa che valgono qui

- Nessuna.

## Test richiesti

- Quelli dello script, se lo tocchi.

## Fatto quando

- `misura-pacchetti.md` c'è, con il confronto; la CI è verde.
