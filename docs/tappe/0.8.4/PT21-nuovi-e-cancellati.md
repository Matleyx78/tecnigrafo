# [0.8.4-PT21] `io`: oggetti nuovi e cancellati

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** impegnativa
- **Agente:** claude
- **Modello e impegno:** forte; impegno alto
- **Riferimenti:** issue `[0.8.4-RT19]` (#…), agente codex, fascia forte: il blocco `RT19b`
- **Dipende da:** PT18, PT19, RT19

- **Modulo:** `io`
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 7, 8 e 10; [ADR 0018](../../adr/0018-conservazione-dati-non-gestiti.md), punto 4; le schede [PT17](PT17-write-dwg-copia.md) e [PT19](PT19-oggetti-modificati.md); analisi della #1082, § 4.4

## File

- `io/src/dwg/dwg_write_lists.cpp`, `io/src/dwg/dwg_write.hpp`,
  `io/src/dwg/dwg_write.cpp`
- `tests/verifica/sigillo/elenco.json` (i disegni della seconda seduta; il file lo crea
  PT18)
- `tests/io/dwg_write_lists_test.cpp`

## Cosa fare

1. **Un oggetto nuovo** (il documento ne dà i gruppi, i bit non ci sono) si costruisce
   dai gruppi con `typeToWrite`, `create` e `update` (PT5), con i campi solo-DWG predefiniti, e il suo handle è quello del documento.
   `$HANDSEED` è sopra ogni handle del file.
2. **Gli elenchi** si rifanno dal documento, mai a mano:
   - le entità di ogni `BLOCK_RECORD`, nell'ordine del disegno, **con le grezze al loro
     posto**;
   - i record di ogni controllo di tabella; `ByBlock` e `ByLayer` a parte nel controllo
     dei tipi di linea;
   - attributi e termine di un `INSERT`, vertici e termine di una `POLYLINE`;
   - le voci dei dizionari e gli inserimenti elencati in un `BLOCK_RECORD`.
   Un elenco uguale lascia i bit com'erano.
3. **Un oggetto cancellato** sparisce dalla mappa e da ogni oggetto **decodificato** che
   lo nomina: proprietario, dizionario, gruppo, `SORTENTSTABLE`, lista. I reattori
   restano (ADR 0062, punto 10). Se un oggetto decodificato non ha senso senza quello
   cancellato (un `DIMASSOC`, il dizionario d'estensione di un'entità), si cancella
   anche lui, a catena.
4. **I grezzi non si correggono.** Un grezzo che **punta** a un oggetto cancellato resta
   com'è: AutoCAD apre il file, e `AUDIT` trova un errore che ripara (decisione 4 del
   2026-12-31). Un grezzo che **possiede** un oggetto cancellato non si può scrivere: il
   controllo di PT17 dà l'errore, e il salvataggio dice quale oggetto è.
5. **Le classi nuove** vanno in coda, con il numero successivo e le versioni che AutoCAD
   scrive; il conteggio degli oggetti di ogni classe si aggiorna.
6. **Una quota nuova o modificata** ha il suo blocco `*D` con la grafica, come nel DXF.

## Regole della tappa che valgono qui

- Dopo questo pacchetto c'è la **seconda seduta con AutoCAD** (piano, sezione 7), con i
  disegni di PT19 e PT21 insieme: la pull request li aggiunge a
  `tests/verifica/sigillo/elenco.json`, senza hash.

## Test richiesti

- Per ogni tipo gestito, uno nuovo in un DWG di prova di ogni versione: riletto è uguale.
- Un layer, un tipo di linea, uno stile, uno stile di quota e un blocco nuovi, e un
  layer cancellato.
- La prima, l'ultima e l'unica entità del disegno cancellate; una linea fra due grezze.
- Cancellata la linea di `dwg-vincoli`: il file si scrive e il vincolo ha gli stessi byte.
- Cancellato un `INSERT` con attributi, una `POLYLINE`, un blocco con un `SORTENTSTABLE`.
- Aggiunto e tolto lo stesso oggetto: il file di partenza, tranne `$HANDSEED`.

## Fatto quando

- I casi di RT19b passano, nelle tre versioni.
- LibreDWG legge i file nuovi senza errori nuovi.

## Prova a secco dei riferimenti

Come [PT19](PT19-oggetti-modificati.md): i casi sono nello stesso pacchetto di
riferimenti, con un file in attesa a parte.

```text
# script.tgs
OPEN
dwg-vincoli-2018.dwg
ERASE
35,23.65

SAVE
uscita.dwg
OPEN
uscita.dwg
!report
```

- **Strumenti:** `dwg-vincoli` è in dxf-test-file dalla pull request 54 e non è ancora
  fra le fonti: lo aggiunge RT19 nel suo manifest.
- **Dipendenze, risposte condivise e regole:** come PT19.
- **Confine:** il commento `; cambia con #<PT21>` (ADR 0037, punto 5) sta prima della riga
  `SAVE`: fino a questo pacchetto il programma rifiuta quel salvataggio.
