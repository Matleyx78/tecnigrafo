<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 The Tecnigrafo authors -->

# Il DWG in Tecnigrafo

Che cosa resta da fare nella lettura dei DWG: quanto tempo richiede, quali tipi
restano grezzi, come si seguono le due librerie da cui viene. Le regole del
codec sono nell'[ADR 0062](../adr/0062-dwg-lettura-e-scrittura.md); si leggono i
DWG 2010, 2013 e 2018 (AC1024, AC1027, AC1032).

## Tempo di lettura

Si misura su `dwg-grande-2018`: 100.000 `LINE`, 2,3 MB. Il banco
`tg_dwg_bench` legge il file cinque volte con `readDwgFull` e scrive i quattro
tempi della lettura mediana (quella con il totale mediano, quindi i quattro
tempi si sommano nel totale):

| Parte | Che cosa comprende |
|---|---|
| *Container* | contenitore, classi, mappa degli handle, oggetti |
| *Decoding* | i bit degli oggetti |
| *Groups* | i gruppi DXF, nel loro ordine |
| *Assembly* | dai gruppi al documento |

Ogni CI lo esegue nel job *Linux (GCC, Release)*, passo *DWG read time
(measure)*. È una misura, non un controllo: non fa mai fallire la CI. In locale,
con le fonti già scaricate dalla verifica:

```sh
cmake --build --preset ci-release --target tg_dwg_bench
build/ci-release/tests/tg_dwg_bench build/verifica-sorgenti
```

**L'obiettivo.** La [1.0](../tappe/1.0-stabilita.md) chiede di aprire un disegno
di 1.000.000 di segmenti in meno di 5 s. Riportato a 100.000 linee è **0,5 s**.
Nella 0.8.3 è un termine di confronto, non un criterio.

**Il risultato.** Dal log del passo della pull request che lo aggiunge (#1356):
esecuzione della CI
[52696494207](https://github.com/Matleyx78/tecnigrafo/actions/runs/52696494207),
commit `1db480d`, macchina `ubuntu-24.04` di GitHub con 4 processori, build
Release.

| Parte | Millisecondi |
|---|---|
| *Container* | 46,8 |
| *Decoding* | 53,6 |
| *Groups* | 988,0 |
| *Assembly* | 1922,5 |
| **Totale** | **3010,9** |

L'obiettivo **non è raggiunto**: 3,0 s contro 0,5 s, circa sei volte tanto. La
parte che pesa di più è *Assembly*, dai gruppi al documento, con quasi due terzi
del tempo; segue *Groups*, che da sola supera già 0,5 s. Leggere il contenitore
e decodificare i bit richiede in tutto 0,1 s. È materiale per la 1.0: per
arrivare all'obiettivo vanno ridotte tutte e due le parti dei gruppi DXF.

## Tipi che restano grezzi

Un oggetto **grezzo** non diventa disegno, ma non si perde: il documento ne
conserva i bit originali, legati alla versione letta (ADR 0062, punti 4 e 10).
`OPEN` li conta nel suo rapporto e la domanda `raw`
([domande.md](../verifica/domande.md#i-dwg)) li elenca per tipo.

Restano grezzi i tipi che `objectTypes()` (`io/src/dwg/dwg_types.cpp`) non
elenca. Questa è la lista di lavoro per i completamenti: perché ogni tipo è
grezzo, da dove si può partire per decodificarlo, in quali file di prova c'è. Un
tipo decodificato può restare grezzo in un singolo file, se i suoi bit non si
leggono o se nomina un record grezzo: lo dice un avviso, e non è lavoro di
questa lista.

Le fonti sono quelle fissate dall'ADR 0062, punto 17. «Sì» vuol dire che la
libreria ha un lettore per quel tipo, non che legga giusto: dove i file di prova
hanno mostrato errori, è scritto. LibreDWG dichiara nel suo `classes.inc` quanto
si fida di ogni classe; qui «instabile» e «incompleta» sono le sue *unstable* e
*debugging*.

### Nei file di prova

I numeri sono gli stessi nelle tre versioni di ogni file.

| Tipo | Motivo | ACadSharp | LibreDWG | Dove compare |
|---|---|---|---|---|
| `3DSOLID` | formato chiuso: la geometria è un blocco di dati ACIS, che dal 2013 sta nella sezione `AcDb:AcDsPrototype_1b` | sì, i dati ACIS come blocco; nei 2010 li perde | sì, i dati ACIS come blocco | `dwg-acis`, 8 |
| `REGION` | come `3DSOLID` | come `3DSOLID` | come `3DSOLID` | `dwg-acis`, 3 |
| `ACSH_HISTORY_CLASS` | cronologia dei solidi: senza i dati ACIS non serve a niente | no, lo perde | sì | `dwg-acis`, 8 |
| `ACSH_BOX_CLASS`, `ACSH_CONE_CLASS`, `ACSH_CYLINDER_CLASS`, `ACSH_SPHERE_CLASS` | come `ACSH_HISTORY_CLASS` | no, li perde | sì | `dwg-acis`, 1 ciascuno |
| `ACSH_EXTRUSION_CLASS`, `ACSH_REVOLVE_CLASS` | come `ACSH_HISTORY_CLASS` | no, li perde | instabile | `dwg-acis`, 1 ciascuno |
| `ACAD_EVALUATION_GRAPH` | tipo raro in 2D: qui lega la cronologia dei solidi; serve anche ai blocchi dinamici | ha un lettore, ma nell'analisi li perde tutti | sì, ma lascia dei bit non letti | `dwg-acis`, 8 |
| `ACDBASSOCPERSSUBENTMANAGER` | nessuna fonte giusta | no | incompleta: nell'analisi è l'unico tipo che non conosce | `dwg-acis`, 1 |
| `ACDBPERSSUBENTMANAGER` | tipo raro, con campi dal significato ignoto | no | instabile | `dwg-acis`, 1 |
| `ACAD_TABLE` | nessuna fonte giusta: tutte e due sbagliano; scritta male, blocca anche il recupero di AutoCAD | sì, con numeri e flag delle celle a 0 | sì, con numeri e grafica diversi | `dwg-non-gestiti`, 1 |
| `TABLECONTENT` | il contenuto di `ACAD_TABLE`: si decodifica con lei | no, non come oggetto | instabile | `dwg-non-gestiti`, 1 |
| `TABLEGEOMETRY` | la geometria di `ACAD_TABLE`: si decodifica con lei | no | sì | `dwg-non-gestiti`, 1 |

Il `TABLECONTENT` e la `TABLEGEOMETRY` del DWG hanno handle diversi da quelli
del DXF gemello, che AutoCAD ricava da `ACAD_TABLE` quando lo salva: `twin` conta
i secondi come `not-in-dwg`.

### Assenti dai file di prova

Per questi serve prima un file di prova con il suo gemello, da ricetta: senza,
nessuna lettura si può verificare. È il motivo comune, oltre a quello scritto.

| Tipo | Motivo | ACadSharp | LibreDWG |
|---|---|---|---|
| `VIEW` (viste con nome) | tipo raro; la sua tabella, invece, è decodificata | sì | sì |
| `BODY` | formato chiuso, come `3DSOLID` | sì, i dati ACIS come blocco | sì, i dati ACIS come blocco |
| `ACSH_BOOLEAN_CLASS`, `ACSH_FILLET_CLASS`, `ACSH_TORUS_CLASS`, `ACSH_WEDGE_CLASS` | cronologia dei solidi | no | sì |
| `ACSH_BREP_CLASS`, `ACSH_CHAMFER_CLASS`, `ACSH_LOFT_CLASS`, `ACSH_PYRAMID_CLASS`, `ACSH_SWEEP_CLASS` | cronologia dei solidi | no | instabile |
| Immagini: `IMAGE`, `IMAGEDEF`, `IMAGEDEF_REACTOR`, `RASTERVARIABLES` | Tecnigrafo non gestisce le immagini | sì | sì |
| OLE: `OLE2FRAME` | formato chiuso: il contenuto è dell'applicazione che lo ha creato | sì, i dati come blocco | sì |
| OLE: `OLEFRAME` | formato chiuso, e tipo raro (vecchi disegni) | no | sì |
| Proxy: `ACAD_PROXY_ENTITY` | dati di un'applicazione che manca | sì | sì |
| Proxy: `ACAD_PROXY_OBJECT` | dati di un'applicazione che manca | sì | instabile |
| Applicazioni verticali: `AEC_*` (Architecture), `AECC_*` (Civil 3D), `ACM*` e `AM*` (Mechanical) | formati chiusi | solo pochi: muri e loro stili di Architecture; bollature e distinte di Mechanical | no, solo i nomi |
| `TRACE`, `SHAPE`, `TOLERANCE` | tipi rari | sì | sì |
| `VBA_PROJECT` | formato chiuso: il progetto VBA del disegno; dal 2004 i suoi dati stanno in una sezione a parte (`VBAProject`) | no | sì, i dati come blocco |
| `LONG_TRANSACTION` | nessuna fonte giusta, e tipo raro | no | no: ne conserva i bit senza campi |
| `DUMMY` | nessuna fonte giusta: nessuna delle due ne conosce i campi | no | no: solo il nome |
| `VX` (le intestazioni delle finestre) e il suo record di controllo, un `TABLE` | tipi rari: le due librerie cercano questa tabella solo nei DWG fino al 2000, che Tecnigrafo non legge | sì | sì |
| Superfici e reti: `SURFACE` e le sue varianti, `MESH` | 3D, che Tecnigrafo oggi non gestisce; le superfici hanno anche dati ACIS | sì | `MESH` sì; superfici instabili o incomplete |
| Sfondi: `PDFUNDERLAY` | tipo raro | sì | sì |
| Sfondi: `DWFUNDERLAY`, `DGNUNDERLAY` | tipi rari | no | sì |
| Blocchi dinamici: `BLOCK…PARAMETER`, `BLOCK…ACTION`, `BLOCK…GRIP` | Tecnigrafo non gestisce i blocchi dinamici | sì, i più comuni | in parte instabili o incomplete |
| Altri tipi a classe (`LIGHT`, `SUN`, `GEODATA`, `SPATIAL_FILTER`, `DBCOLOR`, il contesto annotativo diverso da quello dei testi…) | tipi rari | alcuni | quasi tutti, con stabilità diversa |

Dei 79 tipi a numero fisso (`FixedType` in `io/src/dwg/dwg_fixed_types.hpp`) 63
hanno un decodificatore; gli altri 16 sono tutti in queste due tabelle:
`3DSOLID`, `REGION`, `BODY`, `VIEW`, `TRACE`, `SHAPE`, `TOLERANCE`, `OLEFRAME`,
`OLE2FRAME`, `ACAD_PROXY_ENTITY`, `ACAD_PROXY_OBJECT`, `VBA_PROJECT`,
`LONG_TRANSACTION`, `DUMMY`, `VX` e il suo record di controllo. I tipi a classe
invece non hanno un elenco chiuso: ogni tipo che né questa lista né le due
librerie conoscono resta grezzo allo stesso modo.

**Da dove vengono questi dati.** I numeri sono le risposte dei casi
`dwg/gemelli-*` (`raw`). Gli errori delle librerie vengono
dall'[analisi](https://github.com/Matleyx78/dwg-analisi/blob/e8a419e/docs/analisi.md)
(§§ 2.2, 2.3, 6.3 e 8.5). Che cosa ha un lettore si vede in `DwgObjectReader.cs`
di ACadSharp e in `dwg.spec`, `dwg2.spec` e `classes.inc` di LibreDWG, ai commit
qui sotto.

## Come si seguono le fonti

I campi dei tipi vengono da due librerie libere, fissate a un commit (ADR 0062,
punti 17 e 18):

| Fonte | Licenza | Commit fissato |
|---|---|---|
| [ACadSharp](https://github.com/DomCR/ACadSharp) | MIT | `4ef6c6a` (v3.8.59); `53abe12` (v3.8.67) per il solo contenitore in scrittura |
| [LibreDWG](https://github.com/LibreDWG/libredwg) | GPL-3.0-or-later | `a8f182c` (0.15) |

A ogni pausa fra tappe (GUIDA-RESPONSABILE.md, B13) chi la prepara guarda le
release uscite dopo quelle fissate. L'esito è una riga nella issue «Proposte di
metodo» della tappa chiusa, e qui:

- «nessuna novità che ci riguarda», oppure che cosa cambia;
- una issue si apre solo se c'è qualcosa da riprendere: la correzione di un
  campo che usiamo, o un tipo nuovo della lista qui sopra;
- il commit fissato cambia solo con un pacchetto che riprende la novità, insieme
  alla riga di provenienza dei file.

| Pausa | ACadSharp | LibreDWG | Esito |
|---|---|---|---|
| dopo la 0.8.3 (la prima), 2026-12-31 | v3.8.67 | 0.15, nessuna release dopo | ACadSharp ha corretto lo scrittore del contenitore, con numeri e ordine delle sezioni come AutoCAD (`53abe12`): la 0.8.4 prende da lì **solo quello** ([PT3](../tappe/0.8.4/PT3-contenitore-in-scrittura.md)), il resto resta al commit fissato. LibreDWG, dopo la 0.15, ha corretto le forme della `SPLINE` dal 2013 (`5009c76c`): il nostro lettore le gestiva già |
