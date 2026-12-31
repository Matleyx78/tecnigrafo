# [0.8.4-PT17] `io`: `writeDwg` di un disegno non modificato

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** impegnativa
- **Agente:** claude
- **Modello e impegno:** forte; impegno alto
- **Riferimenti:** issue `[0.8.4-RT17]` (#…), agente codex, fascia leggera
- **Dipende da:** PT2, PT3, PT4, PT7, RT17
- **Modulo:** `io` (più la risposta di `roundtrip` in `script/src/file_questions.cpp`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 4, 7, 8, 10, 13 e 14; [ADR 0018](../../adr/0018-conservazione-dati-non-gestiti.md), punti 4 e 6; `core/include/tg/core/dwg_source.hpp`; `io/src/dwg/dwg_read.cpp`; `io/src/dxf_write.cpp` (`writeDrawing`); le schede [PT3](PT3-contenitore-in-scrittura.md) e [PT4](PT4-sezioni-in-scrittura.md)

## File

- `io/src/dwg/dwg_write.hpp`, `io/src/dwg/dwg_write.cpp`

- `io/src/dxf_write.cpp`, con la dichiarazione interna che serve (punto 2)
- `script/src/file_questions.cpp` (`roundtrip` di un DWG)
- `tests/fuzz/fuzz_dwg.cpp`, `tests/bench/dwg_bench.cpp`
- `tests/io/dwg_write_test.cpp` (toglie la prova della risposta provvisoria)

## Cosa fare

1. **Il percorso** di un disegno con `raw().dwg` nella versione chiesta: si
   confrontano i gruppi, si riscrivono gli oggetti, si montano le sezioni (PT4) e il
   contenitore (PT3).
2. **I gruppi del documento.** Lo scrittore DXF li produce già: se ne separa la
   parte che dà un `GroupFile` dal testo, senza cambiare un byte dei DXF. Tutta la
   scrittura del DWG parte da lì, mai dai tipi di `core`: così i tipi che un'altra
   tappa aggiunge al documento non cambiano questo codice (decisione 3 del
   2026-12-31).
3. **Non modificato o modificato** (ADR 0062, punto 8). Per ogni oggetto decodificato
   si confrontano, per handle, i gruppi del documento con quelli che la descrizione
   dà dai bit originali:
   1. codici uguali, testi uguali o stesso `double`: non modificato;
   2. altrimenti si passa l'originale dal lettore e dallo scrittore DXF del suo tipo e
      si confronta di nuovo: ciò che cambia solo per come Tecnigrafo riscrive un DXF
      (gli spazi, un angolo ridotto, un gruppo aggiunto) non è una modifica;
   3. se resta una differenza, l'oggetto è modificato.
   Il confronto è esatto, senza tolleranze.
4. **La copia.** Ogni oggetto non modificato, e ogni grezzo, si scrive con i suoi byte;
   classi, intestazione e
   sezioni conservate con i loro, **anteprima con le sue immagini compresa**, secondo la
   tabella «Chi scrive che cosa» di PT4. Si rifanno solo gli oggetti con la loro mappa,
   `AcDb:AppInfo` e `AcDb:ObjFreeSpace`. Gli oggetti sono nell'ordine degli handle. I
   quattro metadati del contenitore sono quelli letti. Un `TooLarge` di `writeContainer`
   arriva al chiamante.
5. **Che cosa non fa ancora:** se un oggetto è modificato, nuovo o cancellato,
   `writeDwg` risponde `Unsupported`, `changed drawings are not written as DWG yet`
   (PT19 e PT21); se il disegno non viene da un DWG o la versione è un'altra,
   `this drawing is not written as DWG yet` (PT24).
6. **Un errore interno non dà mai un file:** prima di rispondere si controlla che ogni
   handle della mappa sia unico e che nessun oggetto, **nemmeno grezzo**, ne possieda
   uno che manca (codici 3 e 2 del flusso degli handle). AutoCAD non apre un file così
   (sonda del 2026-12-31). I riferimenti stanno in fondo a ogni oggetto, tutti nella
   stessa forma, quindi si leggono anche in un tipo sconosciuto. L'errore dice handle e
   tipo.
7. **`roundtrip`** risponde per i DWG come dice `domande.md` (PT2).
8. **Il fuzzing:** un DWG che si legge si scrive, e se si scrive si rilegge.
9. **Il tempo:** `tg_dwg_bench` misura anche la scrittura di `dwg-grande-2018`, per
   fasi. È una misura per `docs/formati/dwg.md`, non un controllo.

## Regole della tappa che valgono qui

- I byte escono uguali su Linux e Windows: nessuna data, nessun indirizzo di memoria,
  nessun ordine di una mappa non ordinata.
- La **prima seduta con AutoCAD** viene dopo PT18 (piano, sezione 7), sui DWG che questo
  pacchetto sa scrivere: la pull request dice quali sono.

## Test richiesti

- Ogni DWG di prova delle tre versioni, letto e scritto: stessi oggetti byte per byte,
  stesse classi, intestazione e sezioni, e un'anteprima con un'immagine conservata; riletto, nessun avviso nuovo.
- Il confronto dei gruppi non trova modifiche in nessun DWG di prova.
- Un layer rinominato, una linea spostata, una cancellata, una nuova: `Unsupported`.
- Un grezzo che possiede un handle mancante: l'errore, non un file.
- Due scritture: stessi byte.

## Fatto quando

- I casi di RT17 passano: `roundtrip` risponde `identical` per ogni DWG di prova nella
  sua versione.
- Il fuzzing in CI è verde; il tempo di scrittura è nel riepilogo.

## Prova a secco dei riferimenti

```text
# domande.tgq
A = DWG source=dwg-acis-2013
G = DWG source=dwg-grande-2018
; cambia con #<PT17>
? roundtrip A -> …
? roundtrip G -> …
```

- **Strumenti:** domande annunciate da PT2.
- **Dipendenze:** nessun comando.
- **Risposte condivise:** `roundtrip` di un DWG rispondeva con un errore: nessun caso
  unito lo usa (PT2, punto 4).
- **Confine:** `; cambia con #<PT17>` prima del primo `roundtrip`. `losses` è di RT7.
- **Regole già scritte:** la definizione di "identico" di un DWG in `domande.md`.
