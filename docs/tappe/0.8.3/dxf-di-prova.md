# DWG di prova della tappa 0.8.3

I DWG di prova della [#1075](https://github.com/Matleyx78/tecnigrafo/issues/1075)
(«File di prova») e della [#1082](https://github.com/Matleyx78/tecnigrafo/issues/1082),
preparati da Claude Code sul PC del responsabile con `New-TestFile.ps1` e il
modello `acadiso-Tecnigrafo.dwt`, come vuole la decisione del 2026-11-28 «File
di prova preparati da Claude con AutoCAD 2021»
([DECISIONI.md](../../DECISIONI.md)). Stanno in
[Matleyx78/dxf-test-file](https://github.com/Matleyx78/dxf-test-file) (CC0),
cartella `dwg/`, al commit
[`7cd064d`](https://github.com/Matleyx78/dxf-test-file/tree/7cd064d/dwg), in
millimetri. Ogni disegno è in DWG **e** in DXF nella **stessa versione**,
salvati nella stessa sessione (il DXF è il **gemello**: stessi handle, salvo gli
oggetti di round-trip, sotto), con la ricetta (`.scr`) e il rapporto (`.txt`)
in inglese. Tutti i rapporti dicono `RESULT: PASS`: `AUDIT` a zero, nessun nome
né percorso personale, giro DXF → DWG → DXF senza differenze. I valori sono
unici e riconoscibili oggetto per oggetto (regola del 2026-11-29), così gli
stessi file servono al confronto dei bit.

Gli SHA-256 qui sotto sono quelli dei `.txt`, ricontrollati sui file del
commit `7cd064d` (196 su 196 uguali). Il programma lo dice il rapporto:
`AutoCAD core: R.47.0.0` è AutoCAD 2021 completo, `W.164.0.0` AutoCAD LT 2026.

## Come si usano

- **Il riferimento è il gemello di AutoCAD.** Il nostro DWG → DXF si confronta
  con il gemello per handle, con la domanda `twin` di PT4; il 2018 fa testo, il
  2010 e il 2013 si confrontano senza gli oggetti di round-trip
  ([DECISIONI.md](../../DECISIONI.md), 2026-12-02). Le domande su un'entità
  (`entity`, `count`, `unhandled`, `generated`…) su un disegno `D = DWG
  source=…` le risponde l'oracolo ezdxf leggendo il gemello (PT5). LibreDWG non
  è un riferimento (2026-12-02).
- **Nomi delle fonti.** Ogni file entra in `tests/verifica/sorgenti/` con il
  suo nome senza estensione: `dwg-spline-2018` è il DWG,
  `dwg-spline-2018-dxf` il suo gemello; la voce del DWG porta
  `"format": "dwg"` e `"twin": "dwg-spline-2018-dxf"` (PT5). Le fonti le
  aggiunge tutte RT10, in un file solo; `dwg-grande` entra solo in 2018 (DWG e
  gemello: i DXF pesano 15 MB l'uno).
- **Le liste dei grezzi e degli oggetti «non nel DWG»** si prendono dai
  risultati di `Matleyx78/dwg-analisi` al commit `e8a419e`
  (`risultati/lettura/dettagli/` e `risultati/aggiunte*/lettura/dettagli/`, i
  tipi `missing` e `extra` dei due lettori, che leggono il file in modo
  indipendente) e dai `.txt` («Handles DXF 2010 vs 2018»), mai da Tecnigrafo.

## I gruppi

| Gruppo | Programma | Versioni | Che cosa contiene | Per |
|---|---|---|---|---|
| `dwg-vuoto` | AutoCAD 2021 | 2010, 2013, 2018 | il modello senza niente disegnato: solo ciò che AutoCAD mette in ogni disegno, fra cui `ACDBDETAILVIEWSTYLE`, `ACDBSECTIONVIEWSTYLE` e, nel solo DXF, `CELLSTYLEMAP` | PT10–PT14, PT20–PT23 |
| `dwg-entita-base` | AutoCAD 2021 | 2010, 2013, 2018 | linee, cerchi, archi, polilinee con larghezze e archi, `TEXT` e `MTEXT`; layer, colori ACI e veri, tipi e spessori di linea, trasparenza | PT13, PT15, PT16 |
| `dwg-specchiati` | AutoCAD 2021 | 2010, 2013, 2018 | specchiati nel piano con `MIRROR` (anche `MIRRTEXT` 1), disegnati in un UCS girato di 180° intorno a Y (normale −Z), girati con `ROTATE3D` | PT15, PT16 |
| `dwg-quote-z` | AutoCAD 2021 | 2010, 2013, 2018 | Z, elevazione, spessore e normali inclinate | PT15, PT16 |
| `dwg-testi` | AutoCAD 2021 | 2010, 2013, 2018 | `TEXT` con ogni allineamento, `MTEXT` con formati, paragrafi e colonne statiche; stili TTF e SHX con big font; codici speciali e caratteri non ASCII | PT13, PT16 |
| `dwg-quote` | AutoCAD 2021 | 2010, 2013, 2018 | ogni tipo di quota, anche `ARC_DIMENSION` e `LARGE_RADIAL_DIMENSION`, catene, testi sostituiti, una sostituzione con XDATA; quote associative (`DIMASSOC`) | PT14, PT18, PT26 |
| `dwg-retini` | AutoCAD 2021 | 2010, 2013, 2018 | retini predefiniti, `SOLID` con colore vero e trasparenza, gradiente a due colori, doppio tratteggio, isole, contorni di linee, polilinee e cerchi, associativi e no | PT19 |
| `dwg-blocchi` | AutoCAD 2021 | 2010, 2013, 2018 | blocchi semplici, `ByBlock`, annidati su tre livelli, con attributi (tutti i modi, anche su più righe), ridefiniti; inserimenti con scale uniformi, non uniformi e specchiate; un `MINSERT` (`DE`) | PT14, PT16, PT17 |
| `dwg-solid` | AutoCAD 2021 | 2010, 2013, 2018 | `SOLID` di ogni forma, con spessore, in un UCS inclinato, specchiato; griglia, snap e icona dell'UCS del `*ACTIVE`; un UCS con nome (il solo record `UCS` dei file) | PT13, PT15 |
| `dwg-layout` | AutoCAD 2021 | 2010, 2013, 2018 | spazio carta con cinque finestre (rettangolare, poligonale, da un cerchio, bloccata con un layer congelato, spenta) | PT20, PT26 |
| `dwg-non-gestiti` | AutoCAD 2021 | 2010, 2013, 2018 | `POINT`, `XLINE`, `RAY`, `3DFACE`, `MLINE`, `LEADER` con il suo `MTEXT`, `MULTILEADER`, `ACAD_TABLE`, `WIPEOUT` con `DRAWORDER` (`SORTENTSTABLE`), `GROUP`, `FIELD` in `MTEXT` e `TEXT`, XDATA di un'applicazione, testo annotativo | PT15, PT16, PT19, PT20, PT25, PT26; grezzi (PT10) |
| `dwg-acis` | AutoCAD 2021 | 2010, 2013, 2018 | `REGION` e `3DSOLID` con la cronologia (`ACSH_*`, `ACAD_EVALUATION_GRAPH`) | grezzi (PT10) |
| `dwg-xref`, `dwg-xref-parte` | AutoCAD 2021 | 2010, 2013, 2018 | due riferimenti esterni e una sovrapposizione al disegno di `dwg-xref-parte` (pubblicato accanto), con il loro punto, scala e rotazione | PT14, PT17 |
| `dwg-simbolo`, `dwg-simbolo-contatto` | AutoCAD 2021 | 2010, 2013, 2018 | `dwg-simbolo-contatto-2018.dwg` inserito come file con `-INSERT` (con `nome=file` e con il solo nome), poi per nome; il simbolo ha un blocco annidato, un attributo, `INSBASE` 3,75,2,15 | PT28 |
| `dwg-grande` | AutoCAD 2021 | 2010, 2013, 2018 | 100.000 `LINE`, ognuna con il suo punto | PT10 (limiti), PT30 (tempo) |
| `dwg-versioni-rifiutate` | AutoCAD 2021 | 2000, 2004, 2007, 2018 | il disegno di `dwg-entita-base` nelle versioni che Tecnigrafo rifiuta, e in 2018 come controllo | PT10, PT27 |
| `dwg-polilinee` | AutoCAD LT 2026 | 2010, 2013, 2018 | dieci `POLYLINE` con 146 `VERTEX`: 2D con larghezze e archi, chiusa con elevazione e spessore, con estrusione −1, adattata, a spline quadratica e cubica, con la generazione continua del tipo di linea; 3D aperta, chiusa e a spline cubica | PT17 |
| `dwg-polilinee-reti` | AutoCAD 2021 | 2010, 2013, 2018 | due `PFACE` (un lato invisibile, una faccia con il suo colore) e quattro `3DMESH` (aperta, chiusa in M e in N, levigate) | PT17 |
| `dwg-ellissi` | AutoCAD 2021 | 2010, 2013, 2018 | 17 `ELLIPSE`: piene e archi, specchiate (normale −Z), in un UCS girato, a quota 6,85, esplosa da un blocco scalato, dentro un blocco inserito con scala e rotazione | PT15 |
| `dwg-spline` | AutoCAD 2021 | 2010, 2013, 2018 | 17 `SPLINE` (sotto, «Le spline») e un'`ELLIPSE` | PT24 |
| `dwg-stile-tabella-*` | AutoCAD LT 2026; `-cella` AutoCAD 2021 | base in 2010, 2013, 2018; varianti solo 2018 | lo stile `PROVA`, copia di `Standard`, e una variante per parametro: `allineamento`, `bordi-esterni`, `bordi-interni`, `direzione-su`, `formato`, `margini`, `riempimento`, `senza-intestazione`, `senza-titolo`, `testo-dati`, e `cella` con lo stile di cella `CELLA-PROVA` fatto a mano | PT23 |

**Nessun file manca.** Ogni tipo della D4 rivista ha almeno un oggetto nei file:
`MINSERT` (`dwg-blocchi`), `WIPEOUTVARIABLES`, `GROUP`, `FIELDLIST`,
`SORTENTSTABLE` e il testo annotativo (`dwg-non-gestiti`), `DIMASSOC`
(`dwg-quote`), `VIEWPORT` (`dwg-layout`), un record `UCS` (`dwg-solid`). Non ci
sono record `VIEW`, immagini, OLE né proxy: `VIEW` non è nella D4 e resta
grezzo, come gli altri, nella lista di lavoro dei completamenti (PT30).

## Da sapere per chi scrive schede e riferimenti

- **Oggetti di round-trip** ([analisi](https://github.com/Matleyx78/dwg-analisi/blob/e8a419e/docs/analisi.md), § 2.4):
  i DXF 2010 e 2013 hanno dizionari e xrecord che il DWG non ha con quegli
  handle (`ACAD_ROUNDTRIP_2008_*`, `ACDB_RECOMPOSE_DATA`…: 64 per file nei
  2010, 12–14 nei 2013), e il DWG ne ha di suoi con altri handle; nei 2010
  anche i dizionari d'estensione delle entità hanno altri handle. I `.txt`
  li contano («Handles DXF 2010 vs 2018»).
- **Oggetti solo del DXF:** `CELLSTYLEMAP` (in ogni file) e `TABLECONTENT`
  e `TABLEGEOMETRY` (la tabella di `dwg-non-gestiti`) non sono nei DWG
  2010–2018: AutoCAD li ricava salvando il DXF.
- **`$LASTSAVEDBY`** è vuoto nei DXF (ripuliti da `New-TestFile.ps1`) e nei
  DWG fatti con AutoCAD 2021 vale `tecnigrafo`, l'utente Windows della
  postazione: il confronto lo salta quando il gemello lo ha vuoto (PT4).
- **`MIRROR`** di AutoCAD 2021 dà alle ellissi la normale `0,0,-1`.
- **`ACAD_TABLE`** si lascia grezza (D4): scritta male, blocca il recupero di
  AutoCAD (analisi, § 8.5).

### Le spline

Le 17 `SPLINE` di `dwg-spline`, con il loro handle (uguale nelle tre versioni)
e il codice 70 del gemello. Le cinque fatte **a mano** in AutoCAD 2021 con
l'interfaccia in inglese sono `8C`, `8D`, `8E`, `90` e `91`. Nel DWG non tutte
hanno i punti di controllo che il DXF scrive (analisi, § 9.2; scheda PT24):

| Handle | Che cos'è | `70` | DWG 2010 | DWG 2013 e 2018 | DXF |
|---|---|---|---|---|---|
| `A5`, `A6`, `A8` | per punti di passaggio, `SPLINE` della console (nodi *Chord*; `A6` con le due tangenti, `A8` chiusa con una tangente) | 1064, 1064, 1067 | solo i punti di passaggio | solo i punti di passaggio | punti di controllo **calcolati** e di passaggio |
| `A7` | come `A5`, con tolleranza 0,65 | 1064 | solo i punti di passaggio | solo i punti di passaggio | punti di controllo **del metodo di AutoCAD** (D3 della 0.8.2: non tornano) |
| `8C`, `8D` | per punti di passaggio, nodi *Square root* e *Uniform* | 1096, 1160 | punti di controllo e XDATA `ACAD_SPLINE_DATA` | solo i punti di passaggio | solo i punti di controllo, **calcolati** dal 2013 (D7 della 0.8.2) |
| `91` | chiusa per punti di passaggio, `SPLINE` nuova, *Chord* | 3115 | punti di controllo e XDATA `ACAD_SPLINE_DATA` | solo i punti di passaggio | solo i punti di controllo, **calcolati** dal 2013 (D14 della 0.8.2) |
| `90` | chiusa per vertici di controllo, grado 3 | 2059 | 8 punti di controllo, 12 nodi | 5 punti di controllo, 6 nodi (forma periodica) | 8 punti di controllo, 12 nodi |
| `8E` | per vertici di controllo, grado 1 | 8 | come il DXF | come il DXF | — |
| `C9`, `E2`, `104`, `12F` | per vertici di grado 2, 3, 5 e 10 | 8 | come il DXF | come il DXF | — |
| `15F` | periodica | 11 | come il DXF | come il DXF | — |
| `178`, `1A8` | razionali, aperta e chiusa | 12, 13 | come il DXF | come il DXF | — |
| `1AA` | l'`OFFSET` di un'ellisse | 9 | come il DXF | come il DXF | — |

Il DXF 2010 non ha le due applicazioni registrate di `ACAD_SPLINE_DATA` che
il DWG 2010 ha (3 `APPID` invece di 5, analisi, § 9.2). Per i punti calcolati
vale la fascia delle spline di solid-space (scheda PT24): una prova fatta
preparando il piano, sui dati del gemello 2018, rifà i punti di controllo di
`A5` e `A6` entro 1,4e-13, contro una fascia di 4,2e-12 e 8,5e-12.

## File pubblicati

`Matleyx78/dxf-test-file` al commit `7cd064d`, cartella `dwg/`.

### `dwg-acis`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-acis.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-acis.scr` | `8cfd64794d7b85d2f4c27c62c1032fa910cb6ef9a6600dd6ba857623498056ce` |
| `dwg-acis-2010.dxf` | `3f91571cbb3e9656bd4e049156913e790b7268c02fb8f780199baec877fb5be5` |
| `dwg-acis-2010.dwg` | `440879e7b22bd8bff7794e23c9b9459017dd157523d8b340be7bb7c2b8a8531b` |
| `dwg-acis-2013.dxf` | `9c212e5fc3dda356f09642c04635e2368da988135334ed864dc73f07b5050c4a` |
| `dwg-acis-2013.dwg` | `94914121b4488135f5b434797bb440079d3e9fb3e540b3a028a55e5de7b850e7` |
| `dwg-acis-2018.dxf` | `7b2580a5ec578807dba8b71ffb59df6950460d91581ca513d717ad220a24f7a0` |
| `dwg-acis-2018.dwg` | `fe027409185e8a01f9fced87c927d7088fbfcfc0c1ebaae2f7e56a2da2810e3a` |

### `dwg-blocchi`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-blocchi.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-blocchi.scr` | `6e1680cc51637ac3860e481644d83cf47ee30d502241ff9d947eb3eac5a5d950` |
| `dwg-blocchi-2010.dxf` | `40e8b4f6144d7905ca5159c8cb3ab5cb9ce62109573bca4e60031c11748ee7a2` |
| `dwg-blocchi-2010.dwg` | `10d9c404100555773a9ef64598978f131cd81a9330e803b64950511dc1a5d1a8` |
| `dwg-blocchi-2013.dxf` | `242845c26b7624078bbb225e120f4857a1575e679efa6295527fe6ae5276f0fb` |
| `dwg-blocchi-2013.dwg` | `c795ba9ac36297a98a388c377c87c8049d84bc04eca4b26762102e233f9a21cf` |
| `dwg-blocchi-2018.dxf` | `7f97de26524e036cdcc010b8f85a5fd863d872749384ae77fc45044665ec0a62` |
| `dwg-blocchi-2018.dwg` | `7f4c021dfde19a21d9e9dec4b966e0a12b4cd744249ce749a2880af83249c026` |

### `dwg-ellissi`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-ellissi.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-ellissi.scr` | `0ee61204f86cbb1941a8b56b66535db01a1dcd37bed7d2253e3528465c328a8e` |
| `dwg-ellissi-2010.dxf` | `f500953ae53e7b9ed69afaf25396897bec7f27fa1bf1de20898674efca74db2c` |
| `dwg-ellissi-2010.dwg` | `2911a37c1ba82bd1f7b22d5f7568c3df4329c630d8fbd81b9dca3f1435ad471f` |
| `dwg-ellissi-2013.dxf` | `d51427ef166452692b327e2250d0e62d8de5525e3839e510b1bd4999a12c3868` |
| `dwg-ellissi-2013.dwg` | `e7b2a5e3fb72ea28947db2b6fd9aabe8c7047beddfac5e821bba816b2f54aa89` |
| `dwg-ellissi-2018.dxf` | `4396a252090bbb20e1c2d1a99cdc2a1a9cfe6186b340a679643cbb926fac93d5` |
| `dwg-ellissi-2018.dwg` | `2d786d8c2e00e407d2f4e279fd2013e3e8a07ca95e9fc2cb1816981383629a5b` |

### `dwg-entita-base`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-entita-base.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-entita-base.scr` | `3a29c0616815e496726154533f3b699d111dd93e12e9dbb91de7c9dfc5f43f7e` |
| `dwg-entita-base-2010.dxf` | `79f995760fb4242b4235890006e7a279aa187c4e4ba420998b9b63e3ab694f66` |
| `dwg-entita-base-2010.dwg` | `5d57f91c5f83f76ac73f3815d920e8562d5e77377aa483824376885157c3795e` |
| `dwg-entita-base-2013.dxf` | `0b3ed8c8a702be05e464162852fb6ac542c750c5eba567c0b9d39a7d72023935` |
| `dwg-entita-base-2013.dwg` | `5c0e825be858361b114c0ad69eb9eabd5d788aa36928c36e94a63643666dbfc6` |
| `dwg-entita-base-2018.dxf` | `9536b9d6b33c79bc4fa95aed12b0ecd9a1da01ebc14c58bbb61bb4d3e6412788` |
| `dwg-entita-base-2018.dwg` | `b3518e9140923d4023b14135ee376ba6fe63bac43b76c782ffa7809147c898bd` |

### `dwg-grande`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-grande.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-grande.scr` | `019a82b8f031f40dc30961a4aff002a0f4920f9097156de22ee8f82f82f9b503` |
| `dwg-grande-2010.dxf` | `8e077ffe3e60200a8d2b070dad5026cca59584ef8a0b7ec4a8368f8ee27095ae` |
| `dwg-grande-2010.dwg` | `7fbaee576b1c15bd2edbe17f247bd23dc031f4c2b70b7a442e675986b672f658` |
| `dwg-grande-2013.dxf` | `ee6e66cc26a92c6a45cd65d5f1238b90c36cd1a0ba3ac7cf3573a33a480b4c01` |
| `dwg-grande-2013.dwg` | `864769c5b6d93b80ed98878399ff8ff7237ff43652450b7cb97a194a22b0d126` |
| `dwg-grande-2018.dxf` | `2b7d9f6480dce83727971cee03d58955a1f4599a4859b43204226f753f1650cb` |
| `dwg-grande-2018.dwg` | `98f05d342c504f82715db025c3163ab0d8c3f3eec0dc7426a0ca8d4b5feb50bc` |

### `dwg-layout`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-layout.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-layout.scr` | `20b673f5a349a6b0424d97e9aa37492ab801c3ff86dc757d2805d7c27b3e8988` |
| `dwg-layout-2010.dxf` | `af1c91b2c0181630c1fcfeb24c16a10f0508a79a40a6f1c233d77430b5983395` |
| `dwg-layout-2010.dwg` | `e69e586780d5afe2ce6f0f5de7e154f8436db15afabddb96ce3b9bd5d1f83bc0` |
| `dwg-layout-2013.dxf` | `3cc6f9988b8ed0d251a05f04e30cf5dfcf00f873f2f8c38bcc056737d0c2e26e` |
| `dwg-layout-2013.dwg` | `17d7b557ce2d9d635e8668fe9daf52355c885c6e78385f5cf50834cb9746f1f5` |
| `dwg-layout-2018.dxf` | `5d79a9eb7b60c0269d51ae07fef7420da455dc2060fb52ee45e97be2ccf3441f` |
| `dwg-layout-2018.dwg` | `70758c387a18485b35cc9b29c370646f9a17b73bbb20aad412e25ea61ef602c6` |

### `dwg-non-gestiti`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-non-gestiti.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-non-gestiti.scr` | `eca6c0c7b337fe88826bbeebd1268da6470b4e2c0fbd7f2fe27ec7659b70a2a4` |
| `dwg-non-gestiti-2010.dxf` | `21d0a6608e3baae222f8aac32a5bc710f6bb7f8cd1bf34ca2e49f255d0e824c1` |
| `dwg-non-gestiti-2010.dwg` | `9fcfdf0f19776d72b967742416a0f4a17be67d85a629c598f752f412effeb8a1` |
| `dwg-non-gestiti-2013.dxf` | `d1fdf4a3feb5369a0bcb7837cf7d0201013d10e6ce55cda33642fecc2057154c` |
| `dwg-non-gestiti-2013.dwg` | `014d54901689c84c6fff6dd71cf0793141be5f980d34dc7288ea702ee895746d` |
| `dwg-non-gestiti-2018.dxf` | `f7a929c54fb9b34552fcd16179544ad788fc20f038d17a54b365887b6fab254a` |
| `dwg-non-gestiti-2018.dwg` | `34ba7b73624f0c9630c4afadc1c33c5a909ca829d71d4f0f29d87cf84a145363` |

### `dwg-polilinee-reti`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-polilinee-reti.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-polilinee-reti.scr` | `ca4b0b0203fbe23084c370b44de4b16e64abf6b138e5da976ec9794d20af5bb2` |
| `dwg-polilinee-reti-2010.dxf` | `13eceab39922728199857b2ce9d3d8e1ccbd19c35ea02136b7957308be111c37` |
| `dwg-polilinee-reti-2010.dwg` | `3092da77704754495ab184e5dc67831ae18c5e180059c614d2e9b43be93128b7` |
| `dwg-polilinee-reti-2013.dxf` | `dadbeb2a590f440cca5f03ca56bc8cd7fb07b0837f9a82736f452c58d6df0564` |
| `dwg-polilinee-reti-2013.dwg` | `8d2ce2ede35ff10037f7238e0f241a51c262a7e24b6b05fa16fd3501efe20a2b` |
| `dwg-polilinee-reti-2018.dxf` | `51045e73700246b8417733032e34af599a6a9f059586473f4167c9d23bba51eb` |
| `dwg-polilinee-reti-2018.dwg` | `3855a6a0c152f4ed5dad4b70a24d043676391f5c1a6fcc65bf92099e8e00e4e5` |

### `dwg-polilinee`

AutoCAD LT 2026, versioni 2010, 2013, 2018; `dwg-polilinee.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-polilinee.scr` | `0fde15f1e510aa974153573a77a8ef069484480140de97e9fed2fb9163e86607` |
| `dwg-polilinee-2010.dxf` | `7141a3c53c3d75895dcde3d6b1e79931392ff07760b6c2ce12818c9d785555fd` |
| `dwg-polilinee-2010.dwg` | `f876dc18f640e947e6eba6a0ca25ea90cd9e17bfca8d80c93c7e803f7fb6f747` |
| `dwg-polilinee-2013.dxf` | `55bdc1d2c6da4b910bba7d2f8ae0194f722ad7f788c6fa925b6e27ff1c83ce20` |
| `dwg-polilinee-2013.dwg` | `68141730710bf98064d25e82c9ba4067263becd791ceff6ce69e4ee09c8f482d` |
| `dwg-polilinee-2018.dxf` | `8162b5ec01c9c2f3c2c2377b6847c8138d05a9dc03fe717a47e4fb4ab24a9237` |
| `dwg-polilinee-2018.dwg` | `ae9ad899a3fea8082d16946770ce958a465800d3f279fee5c5d1d65b2b877b21` |

### `dwg-quote-z`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-quote-z.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-quote-z.scr` | `e911b141fca8831558606703835755c7aa47f5c942c829f923ef7109f8b446ce` |
| `dwg-quote-z-2010.dxf` | `fd0b1ae73fa6959955e464a93e6b4150b69921102be8f04e4778a61c3039ce53` |
| `dwg-quote-z-2010.dwg` | `99c83e582221d6709ea18c068c93900455181acb59ff343aae91870dd3b67e2b` |
| `dwg-quote-z-2013.dxf` | `bc6015132ececbc5694867bd132ab07cf971c24a26aa5c2999b54c6078bc94d4` |
| `dwg-quote-z-2013.dwg` | `e04865227d53e0a777f05cfb09a19b4b7e165139e1bdd7392c7331577de3d002` |
| `dwg-quote-z-2018.dxf` | `073a40d437e8e6c58f78601c4c7d734523ef69ddbbce4d4b403b9fb8b415cd84` |
| `dwg-quote-z-2018.dwg` | `e2a805b1c5f0c9cd946618aece4deb88ac7a7cbf90b88f1b0fec447c8b7faf7e` |

### `dwg-quote`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-quote.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-quote.scr` | `626a172c34d768b3f17e5f969a9abe71cfae0991233475630954295c88573399` |
| `dwg-quote-2010.dxf` | `dcfb5821faca4b79f24f1e2679eeff17d15450bafac92149d6d94fb8864b937e` |
| `dwg-quote-2010.dwg` | `c5eab9743c0a7ad40cd5bd8f5445df9c586b9be889eec8cd0bee455ff3e80267` |
| `dwg-quote-2013.dxf` | `e282f0fc5b7aeed4550043699978c2af9eb941ee32b6c26b4ea99e73f47a627a` |
| `dwg-quote-2013.dwg` | `07a13d5487fb48bcb8d28974f930537dc6a66fd24d5692c38b1050d716caf78e` |
| `dwg-quote-2018.dxf` | `e9c58981b4488139486475f4257522afbc65b9107247d7551147a64a6fb2f8c2` |
| `dwg-quote-2018.dwg` | `ac9cb6cde5d1661bb9d6fae18e3434030a2dfb478aa7ed40cdebd2d2ac8161d0` |

### `dwg-retini`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-retini.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-retini.scr` | `187e223b3cdc1a63152d271b5191baa4bfa977354969dca19c1c15265c0e7b6c` |
| `dwg-retini-2010.dxf` | `e28d3b04bab0a66b842f196e3b22b6ed0dc4ccf16d737365fdbafc53ac5962a3` |
| `dwg-retini-2010.dwg` | `e76fa8751f1d6e1f26b1489a769da838cb7028453f119ce1066030c8dea29e59` |
| `dwg-retini-2013.dxf` | `7768281914cc2058b3bad0f5e9f8307272abc634a4c5ce7b2fcec8aa3a2de10c` |
| `dwg-retini-2013.dwg` | `12dbec27af30c22956ee77055556f0a464a287801810ab53d98f46c4edfe71a0` |
| `dwg-retini-2018.dxf` | `96b989f8de1bc187b7e9d5c6ab7badc10c1610225f11424ae9561ef8a48409ee` |
| `dwg-retini-2018.dwg` | `688cf7e57a9cf6de3440525aaefda8a1d0fbff3f2c3b5dfb33efb7c8b396ea6a` |

### `dwg-simbolo-contatto`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-simbolo-contatto.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-simbolo-contatto.scr` | `67724bb464d782fd26ded1d9814ddca1899e52065407fadacc8a59ba1f9d391d` |
| `dwg-simbolo-contatto-2010.dxf` | `8c892766274ed629d9de08636efa1f0ceec3c80b89936fa8ff870cccc7f73aa2` |
| `dwg-simbolo-contatto-2010.dwg` | `545d535d441504ea28b590724daaca71db02c1e18a8c0d4b892fcff634645e5d` |
| `dwg-simbolo-contatto-2013.dxf` | `cea02c369123fae43d74d3c1734b3fd9dfca21ef220ca0263efa1e4c2ca80339` |
| `dwg-simbolo-contatto-2013.dwg` | `61dfc88ad4c139dd6c3d32c5e5312836b29f6cbb1bc981fcac65a8ba4e70d612` |
| `dwg-simbolo-contatto-2018.dxf` | `1be575b1548b9ec736631d233830164a1ce78928b828a01e4bc979c8b9e4becc` |
| `dwg-simbolo-contatto-2018.dwg` | `f0c5992d82068614f16d3db711abd6552932204ec96fceaf520fe41d501ef5c6` |

### `dwg-simbolo`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-simbolo.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-simbolo.scr` | `2e239511efd17df7919e1d82b8855ad05624ac4cce130b069b908746ea0d68a1` |
| `dwg-simbolo-2010.dxf` | `08b2da4b675b02f414e9416f7d9635e1f435e2057bb10b8d6f855adbfbe02496` |
| `dwg-simbolo-2010.dwg` | `245ae47f99a9593c296b336533668efa9520c07187b29db7cc077da34b6c7419` |
| `dwg-simbolo-2013.dxf` | `1bb14aef06dc112e5c67ba88cbe8408f80ca11bf69d6c2f335e93be3c9e43be8` |
| `dwg-simbolo-2013.dwg` | `84173d8a5693b9f86b43bbe9e20c6821aa73ab93e4ce4f2aaa11605bb9d01f66` |
| `dwg-simbolo-2018.dxf` | `c3f6b49a9c0091632080c7684598ae9215e85ea5ad66e6a06bc0b84bd26be39e` |
| `dwg-simbolo-2018.dwg` | `71d447b3be959d48377dcf857ce3c8e05ac4b9845545e931f452fbc4752ff1b7` |

### `dwg-solid`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-solid.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-solid.scr` | `04151700d29d86cb13e661e9563e5bc2c1b014ea2be28d87a56df2c836cbf444` |
| `dwg-solid-2010.dxf` | `9ff4ba6f1849c1004df201e22ccb226286650d007234501530e054de02c14811` |
| `dwg-solid-2010.dwg` | `2219369e217a269da346ada1e57a62e98b83d05d03a6ef793198bf93f4c54609` |
| `dwg-solid-2013.dxf` | `569e3978adf5e8d00dc1619c1adf7e04348c0b2ec732ef9cf2517d43995b0e2c` |
| `dwg-solid-2013.dwg` | `d985f3ffd8140741853c53bffc6841661d1adc49b7709c1cfce96211cc47eddb` |
| `dwg-solid-2018.dxf` | `c2493f0c3047b3a86daa9cb9ded63937c1e213299a7fc553d50f6c74f098540d` |
| `dwg-solid-2018.dwg` | `5e81f0f27b15239de9d5984817740ab817b17ff036d4926837f50e5700d7c337` |

### `dwg-specchiati`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-specchiati.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-specchiati.scr` | `8376ac671958303fa92c24798ad84cf9dfb61004a952032741dddc9551665042` |
| `dwg-specchiati-2010.dxf` | `6b12f6d630bf0144d6d483db48551adf9d37deab324c104138e986b91fe98c68` |
| `dwg-specchiati-2010.dwg` | `55bb34f26a6ef5ec71db9663e094860deb3d1cfd85487607ea1a9afaa6bf81bc` |
| `dwg-specchiati-2013.dxf` | `85cfb6da329e05d5fd9915e9599431e728f0fdcdad31ec6c48bb50fd058bfd62` |
| `dwg-specchiati-2013.dwg` | `c3db5526d20d0212c1fa16b4f23d69e07a1dbf10be1fe24bcb3dab9557dff268` |
| `dwg-specchiati-2018.dxf` | `02abfb0a620aaf64fd7ffcfaae66fb9eaf11ea4ada542633be260bc084195950` |
| `dwg-specchiati-2018.dwg` | `fc7aab90d9ce56db667c06d1e30a46ea67bd1e00cc633a891e2d1474bc1a24c4` |

### `dwg-spline`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-spline.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-spline.scr` | `db804db008372b6fe168ee14e8ce14e6b22d3746679c6a4a3028e743727f2802` |
| `dwg-spline-2010.dxf` | `773c4ccff6de657f4b3c0ee45f82ed7722e22f0e2af5f42c9b7c10f8f4b490cf` |
| `dwg-spline-2010.dwg` | `3ada78f153620d9d99c631a8e0299095e11b3cc10a0affbb406d2f49b8bb0aad` |
| `dwg-spline-2013.dxf` | `7e677ec18ba440a9acee2cde9ba1b719376e2a1d82cc5140add09e8f5eea3d79` |
| `dwg-spline-2013.dwg` | `3d7763521f8a0ac62d2a8cb84732b1fff7704e85dfc5c56483494c3ca4415d6d` |
| `dwg-spline-2018.dxf` | `4701edf9b17c92fb56e43590c998700d38f9343d12a612c67c7c6d6134fec04b` |
| `dwg-spline-2018.dwg` | `d84d48e78ee09dd0c5a0edb4f91c3e3ebc013692986c6caa718f1dc674fa7fac` |

### `dwg-stile-tabella-allineamento`

AutoCAD LT 2026, versioni 2018; `dwg-stile-tabella-allineamento.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-stile-tabella-allineamento.scr` | `e9d8f78cc8ff3e091b93f7466af6af8d4fd520a960d4c708bc70412e158975e0` |
| `dwg-stile-tabella-allineamento-2018.dxf` | `ae0302587dbb756f67505200ab488d155d8e0d482448dd16940ed46f01ef6ed0` |
| `dwg-stile-tabella-allineamento-2018.dwg` | `25b8abeb4637489a6944bf182d76c040a1aac0ccdfc2e4685ee11d36b93602b5` |

### `dwg-stile-tabella-base`

AutoCAD LT 2026, versioni 2010, 2013, 2018; `dwg-stile-tabella-base.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-stile-tabella-base.scr` | `349950af499f42716adda2209dc8987b00591660c496c8edfa9fe210d058ac33` |
| `dwg-stile-tabella-base-2010.dxf` | `3115e53c40d284523f2585ccf7bc354ae4953de05e630d68cb8b8a8e16f85755` |
| `dwg-stile-tabella-base-2010.dwg` | `2eba593569e61aef6286405815518018c689b5c27cd2ffd9c2d04c9c121f0e7d` |
| `dwg-stile-tabella-base-2013.dxf` | `6c2362015e2a0806ee765fa4a3295126f931906ebbf213698b2e34ef3f5a9f21` |
| `dwg-stile-tabella-base-2013.dwg` | `07e5b4b47c6edf3c7d0d225fb2c4aee429592d40b0b4cb95b409b530148071c4` |
| `dwg-stile-tabella-base-2018.dxf` | `74ddc1f0cdb25047a1fe66adcdc7276e17e7ef54c5ce5f85110443daa2af4c9b` |
| `dwg-stile-tabella-base-2018.dwg` | `672fb6c2af0239a08449ffcb54d0d0231c6c14e8943fe7b77b7355c5bc87b5e3` |

### `dwg-stile-tabella-bordi-esterni`

AutoCAD LT 2026, versioni 2018; `dwg-stile-tabella-bordi-esterni.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-stile-tabella-bordi-esterni.scr` | `6c13ad58f957c5324327f7ea81543b6d6d0341a0541804f8ace36e0ac51d9a54` |
| `dwg-stile-tabella-bordi-esterni-2018.dxf` | `58c5411d0c53a9db9c6280f3f1d78e97a525b58016c41856f8265e867cdd6475` |
| `dwg-stile-tabella-bordi-esterni-2018.dwg` | `8a21cb2712d6f74967a2f1536afbd02c833ccb3b3588736377edc058b204b702` |

### `dwg-stile-tabella-bordi-interni`

AutoCAD LT 2026, versioni 2018; `dwg-stile-tabella-bordi-interni.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-stile-tabella-bordi-interni.scr` | `892032e38d24fe72a58b15a2bd121103b5d86bcb24b94ed5b9689bf537511cda` |
| `dwg-stile-tabella-bordi-interni-2018.dxf` | `0de9dec7888684a3cc161657d62464cbacee9d0d0fefda86f86dcd2827071d4f` |
| `dwg-stile-tabella-bordi-interni-2018.dwg` | `1899dc18195f8e1054744aecc8eed79a7169af2623fc40004d9fd5c36f7d517e` |

### `dwg-stile-tabella-cella`

AutoCAD 2021, versioni 2018; `dwg-stile-tabella-cella.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-stile-tabella-cella.scr` | `f8554d2dce6fc492d0274425833ef69fa3147b72cfa602643e18dcc4b8fa146a` |
| `dwg-stile-tabella-cella-2018.dxf` | `dc0f1f95e953b861c49544366f0a6fe51ce98e78429bf3f551b8c28851070f83` |
| `dwg-stile-tabella-cella-2018.dwg` | `3d06e62a5492684bbe878ea0856cb14f23bee1fa4dea5e680e774a309af69841` |

### `dwg-stile-tabella-direzione-su`

AutoCAD LT 2026, versioni 2018; `dwg-stile-tabella-direzione-su.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-stile-tabella-direzione-su.scr` | `5f7394918191e8cd67286f30e833f612352a8dd4060a2cde9d36d0dae0cde6db` |
| `dwg-stile-tabella-direzione-su-2018.dxf` | `4af1775798391d1cca81fd0a68a882d543af6adf8cf164cd976fb45d8fa3fa69` |
| `dwg-stile-tabella-direzione-su-2018.dwg` | `71ed1b8f8ffbcfa603045e0cad58f5eacd017efca19bfe8caf5f40302cedb5b1` |

### `dwg-stile-tabella-formato`

AutoCAD LT 2026, versioni 2018; `dwg-stile-tabella-formato.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-stile-tabella-formato.scr` | `e0531d5942d00a475023093102febef9f56e33e5de6d6384bba8939dd5d8ec5a` |
| `dwg-stile-tabella-formato-2018.dxf` | `ca53254958b6f0a50a05873a88232c69d382a9cd03a4e4ba619ab1378ce4e469` |
| `dwg-stile-tabella-formato-2018.dwg` | `c146fbd48ffdec03fe1ef9d5c696d7cb1b463154f04feaca7c72425492b7ce69` |

### `dwg-stile-tabella-margini`

AutoCAD LT 2026, versioni 2018; `dwg-stile-tabella-margini.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-stile-tabella-margini.scr` | `b5fc73958ede74e2335a4011cac9fdd37eb443f87ce0fe9cfcbf835c7793ed73` |
| `dwg-stile-tabella-margini-2018.dxf` | `8b413bb662e1fe377ffc0c61e2acdd000df5ad1aca069fbe039f4e7a64e504c1` |
| `dwg-stile-tabella-margini-2018.dwg` | `7f444ef41ac2d0a5cd5dad81a836e114ae6e412e04def0618b18e8a5abb8d511` |

### `dwg-stile-tabella-riempimento`

AutoCAD LT 2026, versioni 2018; `dwg-stile-tabella-riempimento.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-stile-tabella-riempimento.scr` | `d41d9cbb24b163309b89b00a800ee8a22b8ae01924b1460474238f1c2190d400` |
| `dwg-stile-tabella-riempimento-2018.dxf` | `9ba22617502c29c3d16a4b22a6d203c0016365a6447294352d5fa1af7c914cf1` |
| `dwg-stile-tabella-riempimento-2018.dwg` | `6e82009686a128f273d0eb7e1972826f06b4395f425031c16f4d783e3e3a3934` |

### `dwg-stile-tabella-senza-intestazione`

AutoCAD LT 2026, versioni 2018; `dwg-stile-tabella-senza-intestazione.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-stile-tabella-senza-intestazione.scr` | `e0f71de5d73eb5d2853797cb8a2da7a0050721c453baf52f4dada2e64b286ec6` |
| `dwg-stile-tabella-senza-intestazione-2018.dxf` | `3faee7c693daa4afb1f74022dbdfbd39d06a678b700afe4fde100d500eea013e` |
| `dwg-stile-tabella-senza-intestazione-2018.dwg` | `93184ece0e541d3a27320eabffea869c83293508e2408168a64f1ada1c5d649a` |

### `dwg-stile-tabella-senza-titolo`

AutoCAD LT 2026, versioni 2018; `dwg-stile-tabella-senza-titolo.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-stile-tabella-senza-titolo.scr` | `1ba5f8e2293304d934e4c9d8a6873fc063eca2c16ff50c5b760dfdcdbc315274` |
| `dwg-stile-tabella-senza-titolo-2018.dxf` | `e4d4a910fc8085d7fe492a99747601804ad3a7b857dae4b105fdda9d4ba5b401` |
| `dwg-stile-tabella-senza-titolo-2018.dwg` | `0343e56e2e969c431153a73c08e238689bf6f46af966bc7d3a42aaf4f695f95e` |

### `dwg-stile-tabella-testo-dati`

AutoCAD LT 2026, versioni 2018; `dwg-stile-tabella-testo-dati.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-stile-tabella-testo-dati.scr` | `eb954f888ee451199e55b6dea1042391036e8e5786f2d82d7eeadf585d4a4009` |
| `dwg-stile-tabella-testo-dati-2018.dxf` | `ba037955b064f6713c8ee9ff21ab156ee8f63fcb5dc7a7f5576d60415b45d918` |
| `dwg-stile-tabella-testo-dati-2018.dwg` | `1ecd1aebbf9f334868255cf887a3a0712d6b0735c29439f53d3b432dea3d161f` |

### `dwg-testi`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-testi.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-testi.scr` | `95d6611f09057bbfd9c762f7e2cff92dad67bd7b2d3eece1c38d8485db7555a1` |
| `dwg-testi-2010.dxf` | `7fb877c725a0b9be960fd255bca393b370924b12f67cfd203c97df67f7241652` |
| `dwg-testi-2010.dwg` | `99069abeaf3a7be56560021d89d38d7754d46107c16857016f0ffd35f399bdca` |
| `dwg-testi-2013.dxf` | `9b290838cfc3621dbd7b6c49700b707cd26a86e4776895edbb235967a9e6fbac` |
| `dwg-testi-2013.dwg` | `f278531387ec1c5a97f70e5eb4881e5afdb7da08f2d52a79fc857cca7b1afdca` |
| `dwg-testi-2018.dxf` | `19cb43d1fcfc3f29d8a890646f1046cb14ad1672c5bc6d8fc204b0a5d5e8b781` |
| `dwg-testi-2018.dwg` | `faa4e58857209c876db7c149c39efe6df1ceb9983d826447216c02c1976c0f64` |

### `dwg-versioni-rifiutate`

AutoCAD 2021, versioni 2000, 2004, 2007, 2018; `dwg-versioni-rifiutate.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-versioni-rifiutate.scr` | `3a29c0616815e496726154533f3b699d111dd93e12e9dbb91de7c9dfc5f43f7e` |
| `dwg-versioni-rifiutate-2000.dxf` | `1251a29d3514a8cdbf7a4b2c272119b1064e7d70f9b027a13ddf7e71cfbe8025` |
| `dwg-versioni-rifiutate-2000.dwg` | `a7ccf3734434eb84b2de5919fab2bf33334fb71191979d15464a82fafd28acf3` |
| `dwg-versioni-rifiutate-2004.dxf` | `d45fccb0f056912d5c81efb9f3666cb723b6f9930f2b99b9375b39dd8ad21dd9` |
| `dwg-versioni-rifiutate-2004.dwg` | `a25f93ba256c4bb5584b1aed19c048600dda01bbdda4073a8b27dd75e03fa17b` |
| `dwg-versioni-rifiutate-2007.dxf` | `0845e589493c273c170331f99becfb4996461eac973bf16c38352df53c0d6441` |
| `dwg-versioni-rifiutate-2007.dwg` | `134ad344110c4ce142e64eebb85dce3f6f364301f59754198f2eb995fbb9fb1f` |
| `dwg-versioni-rifiutate-2018.dxf` | `a38882dda9c4d279fbd43b88c0a038ee99bf60d430b83b810591ce6322598073` |
| `dwg-versioni-rifiutate-2018.dwg` | `ed26b7e4638f94df4e4d349537ce16378cd9e5743bb19aa0988a134d86913d46` |

### `dwg-vuoto`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-vuoto.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-vuoto.scr` | `ad125348ee0ab9b5f1d93ccd5d9294d22fa854b48375dc6ef7789b71ab78cbef` |
| `dwg-vuoto-2010.dxf` | `e1524341a58143bac2c3f2229bb47e415df9225762107b10ef10b04ce46afd6f` |
| `dwg-vuoto-2010.dwg` | `433ade5d7967dac6d8470ddba519b604809dfb15a258b50c8afab5a9d99944ed` |
| `dwg-vuoto-2013.dxf` | `65a1523c3aa47898577cf546c66aded3150d2f5df622f7ffb4dc821575243392` |
| `dwg-vuoto-2013.dwg` | `2d8e5ecb39c4f7098858c1030bbe8a9c302b2f7f2efc8bf454b0f770034c2e8d` |
| `dwg-vuoto-2018.dxf` | `b33048ab16ebae8c2e4faa6936c76808432a5252a405c6789ba9b151cc4b1351` |
| `dwg-vuoto-2018.dwg` | `3da45bfd69f9b164d99a2aa5a1c364f48134a7d5a3d3ad18431ebe0d149397d9` |

### `dwg-xref-parte`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-xref-parte.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-xref-parte.scr` | `f8dcf4ea02cf3518913bae363d9236bbb51c91452b5c8165ca1c7659054f8de5` |
| `dwg-xref-parte-2010.dxf` | `c8f86399972a35bc538f9a7edf222a8585f1afac07cefce961357305a7b60719` |
| `dwg-xref-parte-2010.dwg` | `3e16d3e04d9e9472ee4513d5203ba374db07d5387496a77b04076ad375cf7d92` |
| `dwg-xref-parte-2013.dxf` | `9097a9c8c9451ec877c3f763fb37b80b03490a984dea7b41b5c420918ea0e5ed` |
| `dwg-xref-parte-2013.dwg` | `74238c1cd2c0797e39437483cfae8382754eb41a5e9bcfeafb6db20baa14c595` |
| `dwg-xref-parte-2018.dxf` | `2be504461761ecb275491d25ae1a2b7a2419ffa3f44750c17763a738be3673a7` |
| `dwg-xref-parte-2018.dwg` | `2beca19f08ce0345eb406cadabcd82b290bcae90e584e712917fc500c6cc68c5` |

### `dwg-xref`

AutoCAD 2021, versioni 2010, 2013, 2018; `dwg-xref.txt`: `RESULT: PASS`.

| File | SHA-256 |
|---|---|
| `dwg-xref.scr` | `9bc06f9ee4b1352c0d06e893353579aaec2750345d8c565864668a690d03649e` |
| `dwg-xref-2010.dxf` | `3c4010ea3906c19e1475506bb7911d9cbe17a8f6c058765f985ff913a18a0fbd` |
| `dwg-xref-2010.dwg` | `b10db5e734bbb020007745a509d47dac73daaad41aefa00bfaed1891508dc296` |
| `dwg-xref-2013.dxf` | `6b2f7d71c1f31eb1144df55841c807ff3ece104205924ade7216e435397ab38f` |
| `dwg-xref-2013.dwg` | `c93b04bad46b0c49e6b9c4662df123215e266bbf2d366600517e58d866163a5b` |
| `dwg-xref-2018.dxf` | `3943e18d66692a88c9171738b5d7c9de3aec9000d2bf98870e813b8b6dd6f213` |
| `dwg-xref-2018.dwg` | `4666f020558e296bb1731fba19e9f49d230d41b3506508df8828285cfc5238a6` |

