# [0.8.4-PT25] Manuale, catalogo di parità e formato DWG

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** facile
- **Agente:** codex
- **Modello e impegno:** leggero; impegno basso
- **Riferimenti:** non servono: documentazione
- **Dipende da:** PT18, PT22, PT23, PT24, #1397
- **Modulo:** documenti
- **Da leggere:** [formati/dwg.md](../../formati/dwg.md); `docs/manuale/`; [parita/comandi.md](../../parita/comandi.md); le schede PT7, PT20 e PT22

## File

- `docs/manuale/` (i file dei comandi dei file e delle impostazioni)
- `docs/parita/comandi.md`
- `docs/formati/dwg.md`

## Cosa fare

1. **Manuale:** salvare in DWG, le versioni, l'avviso di perdita e che cosa significa,
   il formato dei disegni nuovi; che cosa succede a un vincolo di AutoCAD quando si
   cancella la linea che vincolava.
2. **Parità:** `SAVE`, `QSAVE`, `SAVEAS`.
3. **`dwg.md`:** la sezione sulla scrittura (oggetti copiati, modificati, nuovi; che cosa
   si omette verso un'altra versione), i tempi di scrittura misurati da PT17, i vincoli
   (`ACDBASSOC*`) nella lista dei completamenti, con l'errore di `AUDIT` che lasciano.

## Regole della tappa che valgono qui

- Solo documenti: non si compila in locale.

## Test richiesti

Nessuno.

## Fatto quando

- I collegamenti sono validi e la CI è verde.
