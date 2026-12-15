# [0.8.3-PT23] `io`: `TABLESTYLE` e il `CELLSTYLEMAP` del DXF

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.3-RT23]` (#…), agente claude, fascia leggera
- **Dipende da:** PT10 (oggetti solo del DXF), PT13 (il nome dello stile di
  testo, il gruppo 7, per esempio `TESTO-PROVA` di `8D` nella variante
  `testo-dati`), PT20 (i dizionari e l'ordine di `OBJECTS`), RT23
- **Modulo:** `io` (`io/src/dwg/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti 2–4, 11 e 17; le schede [PT9](PT9-descrizione-unica.md) (la descrizione e i dati comuni) e [PT10](PT10-read-dwg.md) (il registro, gli ordini, i grezzi); [`bench/holes/tablestyle.py`](https://github.com/Matleyx78/dwg-analisi/blob/e8a419e/bench/holes/tablestyle.py) di dwg-analisi al commit `e8a419e`, **il riferimento del pacchetto** (disposizione dei campi, `legacy_codes`, `cellstylemap_codes`, `legacy_aci`, `map_aci`; GPL-3.0-or-later, degli autori di Tecnigrafo), con [`risultati/buchi/tablestyle.md`](https://github.com/Matleyx78/dwg-analisi/blob/e8a419e/risultati/buchi/tablestyle.md); l'analisi, § 9.3; in ACadSharp `DwgObjectReader.cs` righe 5579–5661 e `DwgObjectReader.Objects.cs` righe 601–771, in LibreDWG `dwg2.spec` righe 228–296 e 1048–1119 (la disposizione su cui le due concordano; non la loro traduzione nel DXF, che è sbagliata); [DECISIONI.md](../../DECISIONI.md), 2026-12-14 (nessun'altra variante, il limite dei colori); i gemelli `dwg-stile-tabella-*` e `dwg-vuoto`

## File

- `io/src/dwg/dwg_table_style.hpp`, `io/src/dwg/dwg_table_style.cpp` (nuovi)
- `tests/io/dwg_table_style_test.cpp` (nuovo)
- `io/src/dwg/dwg_types.cpp` e `io/src/dwg/dwg_types.hpp` (file comuni: le righe dei tipi, in ordine alfabetico)
- `io/CMakeLists.txt`, `tests/CMakeLists.txt` (file comuni)

## Cosa fare

1. **La descrizione di `TABLESTYLE`** con la disposizione di
   `tablestyle.py`: un byte, la descrizione (3), due interi, un handle nullo,
   lo stile di cella `Table` (id 4), il numero degli stili e ognuno con i suoi
   campi (tipo, *override*, unione 92, riempimento, disposizione, formato del
   contenuto, margini, sei bordi, id, classe, nome). Nessun bit resta non
   letto.
2. **I codici vecchi di `TABLESTYLE` nel DXF** (valori calcolati, ADR 0062,
   punto 4), come `legacy_codes`: 280 0, 3, 70 dal bit 0x10000 dell'unione di
   `Table`, 71 0, 40 e 41 dai margini orizzontale e verticale di `Table`, 280 0
   e 281 0 (titolo e intestazione soppressi non sono nel DWG); poi per gli
   stili con id 3, 1 e 2 (dati, titolo, intestazione) i gruppi 7 (nome dello
   stile di testo), 140, 170, 62, 63 e 283, 90, 91, 1 e i bordi nell'ordine
   dei lati 1, 2, 4, 8, 16, 32 (274–279, 284–289 = 1 − invisibile, 64–69).
3. **L'oggetto `CELLSTYLEMAP` del DXF** (oggetto solo del DXF, PT10): uno per
   `TABLESTYLE`, nel suo dizionario d'estensione con la voce
   `ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP`, con i gruppi di
   `cellstylemap_codes` (tutti gli stili salvo `Table`), handle nuovo dal seme.
4. **Colori**: dal metodo del colore come `legacy_aci` e `map_aci` (0xC0 =
   256, 0xC1 = 0, 0xC3 = indice ACI, 0xC8 = nessun colore: 257 in
   `CELLSTYLEMAP`, 63 = 7 e 283 = 0 nella riga vecchia). Un colore vero (0xC2)
   o con nome, mai esercitato dai file, si traduce con la regola dei colori di
   PT9 e il limite noto della decisione del 2026-12-14 (non fa rifiutare il
   file): un commento nel codice lo dice.
5. **Tolleranza e riferimento esatto** (i gruppi calcolati, piano, sezione
   5): i codici vecchi e il `CELLSTYLEMAP` sono copie dei campi del DWG o loro
   traduzioni intere, quindi si confrontano con la tolleranza dell'ADR 0018,
   punto 6 (1e-9) e le stringhe uguali; il riferimento è il gemello di AutoCAD,
   e `tablestyle.py` dice come si ottiene (i suoi confronti hanno dato tutti i
   28 oggetti uguali al gemello, salvo 280 e 281 delle varianti
   `senza-titolo` e `senza-intestazione`).

## Regole della tappa che valgono qui

- Una descrizione per tipo, che legge, scrive ed elenca i gruppi (ADR 0062, punto 3); i campi dal lettore di ACadSharp e da LibreDWG, incrociati e controllati sui gemelli; le letture sbagliate delle due librerie (analisi, §§ 2.2, 2.3, 7, 9.2) non si copiano.
- Il riferimento è il gemello di AutoCAD: dove le due fonti e il gemello non tornano, fa testo il gemello (DECISIONI.md, 2026-12-02).
- Provenienza e avvisi nei file (ADR 0062, punto 17).
- Nessun'altra variante dei file di prova (DECISIONI.md, 2026-12-14).
- File comuni: `dwg_types.cpp` e `.hpp`, `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- `PROVA` e `Standard` di `dwg-stile-tabella-base-2018` e lo stile di
  `dwg-stile-tabella-cella-2018` (con lo stile di cella nuovo, id 101): andata
  e ritorno, codici vecchi e `CELLSTYLEMAP` uguali al gemello, codice per
  codice; i quattro metodi del colore.

## Fatto quando

- I casi di RT23 passano (`twin` e `recode` con `types=` sui tipi del pacchetto, nelle tre versioni); la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/dwg/stili-di-tabella/domande.tgq
B = DWG source=dwg-stile-tabella-base-2018
C = DXF source=dwg-stile-tabella-base-2018-dxf
; cambia con #<issue di PT23>
? twin B C types=TABLESTYLE,CELLSTYLEMAP
? recode B types=TABLESTYLE
B10 = DWG source=dwg-stile-tabella-base-2010
C10 = DXF source=dwg-stile-tabella-base-2010-dxf
? twin B10 C10 types=TABLESTYLE,CELLSTYLEMAP
E = DWG source=dwg-stile-tabella-cella-2018
F = DXF source=dwg-stile-tabella-cella-2018-dxf
? twin E F types=TABLESTYLE,CELLSTYLEMAP
S = DWG source=dwg-stile-tabella-senza-titolo-2018
U = DXF source=dwg-stile-tabella-senza-titolo-2018-dxf
? twin S U types=TABLESTYLE
```

Righe da controllare: `twin` `same` per la base nelle tre versioni e per le
dieci varianti 2018, `cella` compresa; per `senza-titolo` e
`senza-intestazione` l'eccezione dichiarata `different 8D TABLESTYLE 280` (e
`281`): il DWG non ha quel valore, che AutoCAD stesso perde riaprendo il file
(analisi, § 9.3); `recode` `same`. Niente oracolo.

- **Strumenti:** `twin`, `recode` e le definizioni `DWG` annunciate da PT33 (vere con PT4); le domande dell'oracolo su un disegno `DWG` dal gemello (PT5, strada **A**); le fonti da RT10. Tutto in «Dipende da» del RT.
- **Dipendenze:** PT23, con gli oggetti solo del DXF (PT10), i nomi degli stili di testo (PT13) e i dizionari che contengono `TABLESTYLE` e `CELLSTYLEMAP` (PT20), in «Dipende da» di PT23.
- **Fonte:** i gemelli di AutoCAD; `tablestyle.py` e `risultati/buchi/tablestyle.md` di dwg-analisi a `e8a419e` per le eccezioni 280 e 281.
- **Risposte condivise:** nessuna: le domande hanno `types=` sui tipi del pacchetto, e le domande dell'oracolo su un disegno `DWG` le risponde il gemello.
- **Regole già scritte:** ADR 0062, punti 4 e 9; PT4 (`CELLSTYLEMAP` abbinato per proprietario e nome); DECISIONI.md, 2026-12-14 (il limite dei colori).
