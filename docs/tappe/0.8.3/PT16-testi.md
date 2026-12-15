# [0.8.3-PT16] `io`: `TEXT`, `MTEXT`, `ATTDEF`, `ATTRIB`

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT16]` (#…), agente codex, fascia leggera
- **Dipende da:** PT13 (stili di testo), PT14, RT16
- **Modulo:** `io` (`io/src/dwg/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 2–4, 11 e 17; le schede [PT9](PT9-descrizione-unica.md) (la descrizione e i dati comuni) e [PT10](PT10-read-dwg.md) (il registro, gli ordini, i grezzi); in ACadSharp `DwgObjectReader.cs` (`readText`, `readMText`, `readAttributeDefinition`, `readAttribute`, gli attributi su più righe); in LibreDWG `dwg.spec`; l'analisi, § 2.3 (LibreDWG scrive in `MTEXT` e negli attributi su più righe la parte a colonne che AutoCAD omette); i gemelli `dwg-testi`, `dwg-entita-base`, `dwg-blocchi`, `dwg-simbolo`

## File

- `io/src/dwg/dwg_texts.hpp`, `io/src/dwg/dwg_texts.cpp` (nuovi)
- `tests/io/dwg_texts_test.cpp` (nuovo)
- `io/src/dwg/dwg_types.cpp` e `io/src/dwg/dwg_types.hpp` (file comuni: le righe dei tipi, in ordine alfabetico)
- `io/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)

## Cosa fare

1. Le descrizioni di `TEXT`, `MTEXT` (con le colonne statiche, i paragrafi,
   l'interlinea, lo sfondo), `ATTDEF` e `ATTRIB`, anche su più righe (con il
   loro `MTEXT` incorporato), con i dati comuni di PT9 e il nome dello stile
   dal risolutore.
2. Testi in UTF-16 dal DWG e in UTF-8 nel documento, con i caratteri fuori
   dall'ASCII scritti come li scrive AutoCAD nel DXF (`dwg-testi`).
3. Da guardare: la parte a colonne di `MTEXT` che AutoCAD **non** scrive nel
   DXF quando non serve (101 «Embedded Object»), la direzione 11/21 di
   `MTEXT`, gli allineamenti del `TEXT` (72, 73, 11/21), gli attributi su più
   righe.

## Regole della tappa che valgono qui

- Una descrizione per tipo, che legge, scrive ed elenca i gruppi (ADR 0062, punto 3); i campi dal lettore di ACadSharp e da LibreDWG, incrociati e controllati sui gemelli; le letture sbagliate delle due librerie (analisi, §§ 2.2, 2.3, 7, 9.2) non si copiano.
- Il riferimento è il gemello di AutoCAD: dove le due fonti e il gemello non tornano, fa testo il gemello (DECISIONI.md, 2026-12-02).
- Provenienza e avvisi nei file (ADR 0062, punto 17).
- File comuni: `dwg_types.cpp` e `.hpp`, `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- Un `TEXT`, un `MTEXT` con colonne e un `ATTRIB` su più righe dei gemelli:
  andata e ritorno nelle tre versioni e gruppi uguali al gemello.

## Fatto quando

- I casi di RT16 passano (`twin` e `recode` con `types=` sui tipi del pacchetto, nelle tre versioni); la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/dwg/testi/domande.tgq
; oracle: ezdxf
D = DWG source=dwg-testi-2018
T = DXF source=dwg-testi-2018-dxf
; cambia con #<issue di PT16>
? twin D T types=TEXT,MTEXT
? recode D types=TEXT,MTEXT
? count D
? entity D <handle di un MTEXT con colonne>
D10 = DWG source=dwg-testi-2010
T10 = DXF source=dwg-testi-2010-dxf
? twin D10 T10 types=TEXT,MTEXT
B = DWG source=dwg-blocchi-2013
C = DXF source=dwg-blocchi-2013-dxf
? twin B C types=ATTDEF
? recode B types=ATTDEF,ATTRIB
```

Righe da controllare: `twin` e `recode` `same` sui tipi del pacchetto in
2010, 2013 e 2018; `count` (tutti testi in `dwg-testi`) ed `entity`
dall'oracolo. **Gli `ATTRIB` solo in `recode`:** nel DXF stanno dopo il loro
`INSERT` (`E1`…`E6` e `1C0` di `dwg-blocchi-2013` dopo `DF`, con il `SEQEND`
`E0`), e la lista e l'ordine dei figli li dà la descrizione dell'`INSERT`
(PT17, punto 2), che qui è ancora grezzo. `recode` li prova oggetto per
oggetto sui bit; il loro posto nel DXF lo confronta `twin` in RT17.

- **Strumenti:** `twin`, `recode` e le definizioni `DWG` annunciate da PT33 (vere con PT4); le domande dell'oracolo su un disegno `DWG` dal gemello (PT5, strada **A**); le fonti da RT10. Tutto in «Dipende da» del RT.
- **Dipendenze:** PT16, con tabelle e blocchi (PT13, PT14).
- **Fonte:** i gemelli di AutoCAD di [dxf-di-prova.md](dxf-di-prova.md); i conteggi `not-in-dwg` e `dwg-only`, dove servono, dai risultati di dwg-analisi a `e8a419e` (oggetti `missing` ed `extra` di LibreDWG, che decodifica tutto).
- **Risposte condivise:** nessuna: le domande hanno `types=` sui tipi del pacchetto, e le domande dell'oracolo su un disegno `DWG` le risponde il gemello.
- **Regole già scritte:** ADR 0046 (stili di testo e testo multiriga); ADR 0045 (attributi); ADR 0018, punto 6; rapporto.md.
