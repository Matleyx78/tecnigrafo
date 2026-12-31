# [0.8.4-PT10] `io`: dai gruppi al DWG, testi e attributi

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.4-RT8]` (#…), agente claude, fascia leggera: il blocco `RT8b`
- **Dipende da:** PT5, RT8
- **Modulo:** `io`
- **Da leggere:** [PT5](PT5-quarto-adattatore.md), punti 2–6 e l'esempio in fondo; [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 3, 8 e 9; `io/src/dxf_text.cpp`, `io/src/dxf_mtext.cpp`; [REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 1

## File

- `io/src/dwg/dwg_texts.hpp`
- `tests/io/dwg_rebuild_texts_test.cpp`

## Cosa fare

1. **`fromGroups`** per `TEXT`, `MTEXT`, `ATTRIB` e `ATTDEF`.
2. **I gruppi calcolati** (`dxfOnly`) hanno ciascuno la loro inversa, scritta accanto:
   - `TEXT`: il byte dei campi omessi si calcola dai valori; elevazione, inclinazione,
     rotazione, fattore di larghezza, generazione e allineamenti si omettono come fa
     AutoCAD;
   - `MTEXT`: il testo lungo in pezzi da 250 (1 e 3), la direzione dalla rotazione (50) o
     dal vettore (11), le colonne, lo sfondo, e nel 2018 i dati annotativi e lo stile di
     stampa del testo incorporato. Larghezza e altezza calcolate (42, 43) restano quelle
     dell'originale se il testo non cambia; altrimenti le misure del documento;
   - `ATTRIB` e `ATTDEF`: il tipo dell'attributo, la posizione bloccata, il testo multiriga
     incorporato.
3. **Senza originale** (oggetto nuovo o venuto da un DXF): ogni campo solo-DWG ha un
   valore predefinito che AutoCAD scrive in un oggetto uguale. Si prende dai DWG di
   prova, e il commento dice da quale.

## Regole della tappa che valgono qui

- Tocca solo l'intestazione della famiglia: non `dwg_types.cpp`, non `dwg_common.hpp`,
  non i `CMakeLists.txt`. Se serve un cambiamento in `GroupsIn`, dirlo prima nella
  issue, con il motivo: le altre famiglie lavorano in parallelo.
- `describe` non cambia: `recode` e `twin` dei casi uniti restano uguali.

## Test richiesti

- Per ogni tipo, nelle tre versioni: un valore cambiato per ogni gruppo calcolato, e
  i gruppi riletti dai bit scritti.
- Le liste con un elemento in più, uno in meno e vuote.
- Un oggetto costruito dai soli gruppi, senza originale: i campi solo-DWG hanno
  valori validi, mai 0 dove AutoCAD lo rifiuta (ADR 0062, punto 9).

## Fatto quando

- `rebuild` risponde `same` per i suoi tipi in tutti i DWG di prova che li contengono, nelle tre versioni (blocco `RT8b`).
- `recode` e `twin` invariati; CI verde.

## Prova a secco dei riferimenti

```text
# domande.tgq
T = DWG source=dwg-testi-2010
; cambia con #<PT10>
? rebuild T types=TEXT,MTEXT,ATTRIB,ATTDEF -> …
```

- **Strumenti:** `rebuild`, annunciata da PT2 e realizzata da PT5.
- **Confine:** il commento `; cambia con #<PT10>` (ADR 0037, punto 5) sta prima del primo `rebuild`: da PT5 in poi la
  risposta non è più «non ancora» ma `missing <TIPO> <n>`.
- **Copertura:** un caso scrive sempre `types=`, solo con tipi di questa famiglia. `same`
  vuol dire che ogni tipo chiesto ha almeno un oggetto (altrimenti è `none <TIPO>`), e chi
  scrive il caso lo controlla nel DXF gemello, contando i gruppi 0. Ogni tipo della
  famiglia sta in almeno un caso, nelle tre versioni se il file di prova c'è; un tipo che
  nessun file di prova contiene si elenca nella pull request.
- **Dipendenze:** nessun comando.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** la definizione di `rebuild` in `domande.md`.
