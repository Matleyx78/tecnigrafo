# [0.8.4-PT19] `io`: scrivere gli oggetti modificati

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** forte; impegno alto
- **Riferimenti:** issue `[0.8.4-RT19]` (#…), agente codex, fascia forte: il blocco `RT19a`
- **Dipende da:** PT8, PT9, PT10, PT11, PT12, PT13, PT14, PT15, PT16, PT17, PT20, RT19
- **Modulo:** `io`
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punto 8; [PT5](PT5-quarto-adattatore.md), [PT17](PT17-write-dwg-copia.md); dwg-analisi, `risultati/autocad-sonde-0.8.4/esiti.md` (3b)

## File

- `io/src/dwg/dwg_write_modified.cpp`, `io/src/dwg/dwg_write.hpp`,
  `io/src/dwg/dwg_write.cpp`
- `tests/io/dwg_write_modified_test.cpp`

## Cosa fare

1. Un oggetto che PT17 trova **modificato** si decodifica dai suoi bit, si aggiorna con
   i gruppi del documento (`DecodedObject::update`) e si ricodifica (`encode`): i campi con un
   gruppo uguale tengono i loro bit, quelli solo-DWG restano dell'originale.
2. **I campi solo-DWG che dipendono dalla geometria** non restano dell'originale. Il
   pacchetto li elenca nel codice, uno per uno, con il motivo: almeno la grafica
   annotativa e proxy dell'entità, i punti di passaggio di una spline modificata (PT15),
   le misure di un `MTEXT` cambiato. Un dato di cui non si sa se dipende dalla geometria
   e che AutoCAD ricrea si toglie, e la scheda lo dice.
3. **L'intestazione:** `updateHeader` (PT16) sopra l'originale. Se nessuna variabile
   cambia, restano i byte della sezione.
4. **Un oggetto modificato di un tipo che cambia numero** (una quota che diventa di un
   altro tipo, una polilinea 2D che diventa curva) prende il tipo nuovo e lo stesso
   handle: `typeToWrite` dà una riga diversa da quella dei bit originali (PT5, punto 6).
5. Un errore di `update` (un nome che manca, un gruppo non valido) ferma il
   salvataggio con handle e tipo: mai un oggetto scritto a metà.

## Regole della tappa che valgono qui

- Oggetti nuovi e cancellati restano `Unsupported` fino a PT21.

## Test richiesti

- Per ogni tipo gestito: un oggetto di un DWG di prova modificato con l'editor,
  scritto, riletto; il documento riletto è uguale, e gli altri oggetti hanno gli stessi
  byte.
- Cambiato solo il layer di un `INSERT`: cambiano solo i bit del flusso degli handle.
- Una spline per punti spostata tutta insieme e una con un vertice mosso.
- Un'entità con dati estesi e un reattore grezzo: restano tutti e due.
- Modificato e poi riportato com'era: gli stessi byte del file originale.

## Fatto quando

- I casi di RT19a passano, nelle tre versioni.

## Prova a secco dei riferimenti

```text
# script.tgs
OPEN
dwg-entita-base-2018.dwg
MOVE
35.3,14.85

0,0
3.5,1.25
SAVE
uscita.dwg
OPEN
uscita.dwg
!report
```

- **Strumenti:** direttive di `main`; `SAVE` in DWG viene da PT20, da cui questo
  pacchetto dipende. `SAVE` con un altro nome scrive una copia, che `OPEN` rilegge
  davvero dal file (dopo `SAVEAS` direbbe che è già aperta).
- **Dipendenze:** PT20.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** il rapporto dopo `OPEN` è quello del disegno modificato, con
  gli stessi handle; i valori si calcolano dallo spostamento, non dal programma.
- **Confine:** il commento `; cambia con #<PT19>` (ADR 0037, punto 5) sta prima della riga
  `SAVE`: fino a questo pacchetto il programma rifiuta quel salvataggio.
