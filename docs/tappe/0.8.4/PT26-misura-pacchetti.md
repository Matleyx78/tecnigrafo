# [0.8.4-PT26] Misura dei pacchetti della 0.8.4 (#442)

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** facile
- **Agente:** claude
- **Modello e impegno:** leggero; impegno basso
- **Riferimenti:** non servono: strumento del metodo e documento
- **Dipende da:** PT25, #1398
- **Modulo:** documenti (più `scripts/misura_pacchetti.py`)
- **Da leggere:** [misura della 0.8.3](../0.8.3/misura-pacchetti.md); `scripts/misura_pacchetti.py`

## File

- `docs/tappe/0.8.4/misura-pacchetti.md` (nuovo)
- `scripts/misura_pacchetti.py` e il suo test, solo se una lettura va corretta

## Cosa fare

1. Lo stesso metodo della 0.8.3, con le stesse tabelle.
2. **Tre domande** a cui rispondere:
   - quanto è costato il percorso critico (PT1, PT7, PT17, PT20, PT19, PT21, PT24), contro
     la catena delle fondamenta della 0.8.3 (30 % del codice);
   - se due pacchetti di riferimenti per nove famiglie sono bastati: correzioni, attese,
     fermate;
   - quanto hanno aspettato le sedute con AutoCAD, e se qualcosa si è fermato per loro.

## Regole della tappa che valgono qui

- La issue #442 riceve solo il rimando al documento, senza proposte.

## Test richiesti

Quelli dello script, se cambia.

## Fatto quando

- Le tabelle si rifanno con il comando scritto nel documento.
