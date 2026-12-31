# DXF di prova della tappa 0.8.6

Otto disegni preparati da Claude Code sul PC del responsabile con AutoCAD 2021
completo (`accoreconsole` in inglese) e il modello `acadiso-Tecnigrafo.dwt`
([DECISIONI.md](../../DECISIONI.md), 2026-11-28, «File di prova preparati da Claude
con AutoCAD 2021»). Stanno in
[Matleyx78/dxf-test-file](https://github.com/Matleyx78/dxf-test-file) (CC0), in DXF
2018, in millimetri. Accanto a ogni disegno la ricetta (`.scr`) e la **cronologia**
(`.txt`), **in inglese**: richieste e messaggi si prendono da lì.

Un nono disegno, `autocad-revcloud-a-mano`, lo ha fatto il responsabile con
l'interfaccia, in inglese.

Il decimo, `autocad-086-integrazioni`, è della console e chiude le due decisioni rimaste
dopo la revisione del piano. L'undicesimo, `autocad-punto-normale`, anche lui della console,
ha i `POINT` con la normale −Z.

**Stato: pubblicati il 2026-12-30, gli ultimi due il 2026-12-31. Tutte le prove sono
fatte**, comprese quelle a mano (in fondo): non aspettano più niente né l'apertura né i
pacchetti.

Per chi scrive i riferimenti:

- la posizione di ogni prova è nei commenti della ricetta e nella pull request del
  disegno; dove serve il confronto, l'oggetto di partenza resta accanto a quello
  modificato, alla distanza scritta qui sotto;
- i valori si leggono con l'oracolo ezdxf; `POINT`, `XLINE` e `RAY` dal pacchetto
  PT13;
- `'_RESUME` nella cronologia è la ripresa dello script dopo un messaggio che lo
  ferma: non è una risposta al comando;
- gli **angoli scritti nella cronologia sono interi** (`AUPREC` 0), le lunghezze
  hanno quattro decimali;
- quello che segue è letto nei DXF, e corregge le descrizioni delle pull request dove
  dicono altro («Correzioni alle pull request»).

## File pubblicati

| Disegno | Pull request | Commit in `main` |
|---|---|---|
| `autocad-misure` | [40](https://github.com/Matleyx78/dxf-test-file/pull/40) | [`6e2b9af`](https://github.com/Matleyx78/dxf-test-file/tree/6e2b9af8f4d1e646415a92867af8316ae15b02b6) |
| `autocad-viste` | [41](https://github.com/Matleyx78/dxf-test-file/pull/41) | [`7eae5c1`](https://github.com/Matleyx78/dxf-test-file/tree/7eae5c1368f44d2ead02ac5e8ae787068b976e80) |
| `autocad-stretch` | [42](https://github.com/Matleyx78/dxf-test-file/pull/42) | [`d583730`](https://github.com/Matleyx78/dxf-test-file/tree/d583730ed8f1f1a5d37159b2bb4bbcddeb85df6f) |
| `autocad-array` | [43](https://github.com/Matleyx78/dxf-test-file/pull/43) | [`0d65242`](https://github.com/Matleyx78/dxf-test-file/tree/0d65242575e6ec411d94858af1b55697275f583f) |
| `autocad-matchprop-align` | [44](https://github.com/Matleyx78/dxf-test-file/pull/44) | [`5789f63`](https://github.com/Matleyx78/dxf-test-file/tree/5789f6391060732a811856816fdfa21f3797b5f5) |
| `autocad-ciambelle-nuvole` | [45](https://github.com/Matleyx78/dxf-test-file/pull/45) | [`11c0382`](https://github.com/Matleyx78/dxf-test-file/tree/11c0382d47a5df84e8211a14d1989ca64a9eef3d) |
| `autocad-punti` | [46](https://github.com/Matleyx78/dxf-test-file/pull/46) | [`76a7399`](https://github.com/Matleyx78/dxf-test-file/tree/76a73992b54d5d481b0813bc3089e5e4924576ed) |
| `autocad-rette` | [47](https://github.com/Matleyx78/dxf-test-file/pull/47) | [`a513991`](https://github.com/Matleyx78/dxf-test-file/tree/a5139912dc6278886841d693220af47ae6b866ed) |
| `autocad-revcloud-a-mano` | [49](https://github.com/Matleyx78/dxf-test-file/pull/49) | [`20caa3c`](https://github.com/Matleyx78/dxf-test-file/tree/20caa3c71ea9f41b25d972dfb7a1d5d0cf6e3628) |
| `autocad-086-integrazioni` | [50](https://github.com/Matleyx78/dxf-test-file/pull/50) | [`e9149e8`](https://github.com/Matleyx78/dxf-test-file/tree/e9149e847a9158c3529e70cdeaa40b5ff08004a4) |
| `autocad-punto-normale` | [51](https://github.com/Matleyx78/dxf-test-file/pull/51) | [`ed2162e`](https://github.com/Matleyx78/dxf-test-file/tree/ed2162e73b63cacaf4e683507e4c447872df6ff7) |

Hash ricalcolati sui file dei commit, uguali a quelli delle pull request:

| File | SHA-256 |
|---|---|
| `autocad-misure.dxf` | `c3f44f85e2d1e0436e2056af0aa1a259dc77faeb74181c7e849913e2a965773b` |
| `autocad-misure.scr` | `ad45f97dd6b5dc073d18fca1f4fe541be3c410b051951956e3ff50249771a9a3` |
| `autocad-misure.txt` | `21d915bb0c296d386a520348b094e28579229cce767392fc1ac7592f0ae8fe95` |
| `autocad-viste.dxf` | `677d12ab97aa8831f43f4222bf6b25d8438b07e41e8c4e4b61bef0c2398bd2dc` |
| `autocad-viste.scr` | `e8ca231e56138adb4cdc3cb5c1f0331a24fa1829ca58cf7adb5cfef15bc2461f` |
| `autocad-viste.txt` | `58f1117ef0a49ed299c7dbcd58b9cb5146731bd7c036d1f6151de9b829ef88f2` |
| `autocad-stretch.dxf` | `609cd4ce2b82813c073e3815040cbc0dcb0819311edce358557fe09a67d42e55` |
| `autocad-stretch.scr` | `075642818b3f8bbd342bf6b5701513f10090484c424d8ab28959badf56d43699` |
| `autocad-stretch.txt` | `14781175c464ef04436930933dd94346b36708cec5a6e414299888876939eacd` |
| `autocad-array.dxf` | `cdbfb481e400f0315dede6fe95cc1a1cac102961eafee0a789ca8cbc5c25a3b3` |
| `autocad-array.scr` | `cd63de3f136ba88705dddd15f50f7b760205c00c24a9c39b4f2680b87a32ca22` |
| `autocad-array.txt` | `5280c64a416817e82f9bfc6b724f8765ff3e8a8c454dcdaa770b0c313d527c4c` |
| `autocad-matchprop-align.dxf` | `d3bb4202b67a77719d448e11d2174985eb6526529f1e91741ea9accb9c01ee1e` |
| `autocad-matchprop-align.scr` | `10996b10ff34ef17eb30d293062578e07ed556128ac889bc795a1955551b9f25` |
| `autocad-matchprop-align.txt` | `2f83760aa2a9537a13ee957db67726c770259cc8625a7bd28690836cf779130b` |
| `autocad-ciambelle-nuvole.dxf` | `fa8a735108f8241140de78849095132e82e1c85d44efa2fd98d52b9d748f1aa0` |
| `autocad-ciambelle-nuvole.scr` | `6a8b797ed17cdc59f9edf9c614f88063871b826bdfc529b5280369b199912642` |
| `autocad-ciambelle-nuvole.txt` | `d8c62bccfa3f695490b3553b7e91999ab12d6c7e9d27e7e57fec67e117c8255c` |
| `autocad-punti.dxf` | `bb215b35cf5e18ccac76c38c691ba1d714b0c1b965768e864c888d6f534a4169` |
| `autocad-punti.scr` | `f1e02ee50197a060cadf7ec7a6a5c08ad9eef6065707b02ff385cae9892da5eb` |
| `autocad-punti.txt` | `920e6ea2138975407c5e20a51eb322698d6b52afc3e588c61be63a567066b68f` |
| `autocad-rette.dxf` | `f5cf83a12e74ec266ef7ee85a2605d670a91c0ae7ea86e7522196e35c7461b78` |
| `autocad-rette.scr` | `2bf01780afdbbc838d821924ed842026538dfc0c10415feccea01aba08c051c0` |
| `autocad-rette.txt` | `fa1c0f9cc56514956c94d6b1def87f912232f9befebc2466eb3279dfb02e41a4` |
| `autocad-revcloud-a-mano.dxf` | `0f0236f28046f9cde14e961349ae3af814ec98d172ac2f1e045455ed2f1266e1` |
| `autocad-revcloud-a-mano.scr` | `7ee624b330a45b3bbdb625f0e38692566a6218c56733d6b2a9d491ec9b6dad39` |
| `autocad-revcloud-a-mano.txt` | `317314a800bbee4e40768a1c51651723d8a420e21a579fa1aa053d68323b3903` |
| `autocad-086-integrazioni.dxf` | `7deca83795024f7a7f46332b53495d92bb4b19e52c8f7d584cd644acbfddced8` |
| `autocad-086-integrazioni.scr` | `e736a95494e539fb8caf18529976a7610fcaaaa2646c11dc45876d03a4c7d65c` |
| `autocad-086-integrazioni.txt` | `d01f840ad26c8aa12516c082bdf451a79c51838270a5d0ec163e700f10943059` |
| `autocad-punto-normale.dxf` | `806e772683dda4b593616ce06fa437ecb20e8e267750cc74ab181ed3c0e981d5` |
| `autocad-punto-normale.scr` | `c6b37b5fec2b8fb5ab26ce48ccc3d287ada00eb15522e55c12de3244747f702f` |
| `autocad-punto-normale.txt` | `e0c9bf99de2ae015c737c9f1a1804359f447e404c388fe03b00d5cb1979e820a` |

## `autocad-misure` (PT5, PT6)

`ID` di tre punti; `DIST` fra due punti, fra due uguali e *Multiple points*; `AREA`
per punti e *Object* su undici oggetti, *Add* e *Subtract*, Esc; `LIST` di un oggetto
per tipo.

- **`AREA` di una figura che si incrocia:** la polilinea a otto dà `285.1800`, la
  **somma** delle aree dei due triangoli (142,59 l'uno). La somma con segno farebbe 0.
- **`AREA`** per punti dà lo stesso valore nei due versi (`836.2500`). Invio con due
  punti si rifiuta (`Point or option keyword required.`). Polilinea e spline aperte
  sono chiuse dalla corda, con `Length` al posto di `Perimeter`; il cerchio ha
  `Circumference`; il perimetro del retino conta anche l'isola (`129.3858`). Linea,
  arco e testo: `Selected object does not have an area`, e la domanda si ripete.
- **`AREA` *Add* e *Subtract*:** dopo ogni oggetto l'area e `Total area`; Invio alla
  domanda dell'oggetto ripete le due righe, poi alla domanda del punto scrive il
  totale e finisce.
- **`DIST`:** due punti uguali danno 0 e angolo 0; *Multiple points* scrive il totale
  a ogni punto, *Total* lo ripete.
- **`LIST`:** handle in minuscolo; due oggetti nell'ordine in cui sono stati scelti;
  le spline senza i nodi; la quota radiale con `dimension style overrides:`; per
  colore, tipo, spessore di linea, scala e *Thickness* le righe ci sono solo quando
  non sono quelle predefinite.
- **Non c'è:** `LIST` di una polilinea chiusa o con larghezza costante, e di una
  spline razionale; `AREA` di un arco d'ellisse.

## `autocad-viste` (PT7)

`ZOOM` con tutte le opzioni, `-PAN`, `REGEN`; dopo ogni comando `VIEWCTR` e
`VIEWSIZE`. `SCREENSIZE` è 942 × 534: centro e altezza valgono per quel rapporto.

- **Disegno vuoto:** *Extents* e *All* mostrano i limiti (centro `210,148.5`).
- ***All*** con i limiti più grandi del disegno mostra i limiti, con quelli più
  piccoli l'ingombro. Il margine di *Extents* e *All* è circa l'1,1%.
- ***Previous*** torna indietro di una vista alla volta, contando anche due viste
  uguali di fila; quando sono finite, `No previous view saved.`
- **Un numero** è riferito ai limiti, senza margine: `0.5` con i limiti alti 40,6 dà
  `VIEWSIZE` 81,2, e il centro non cambia. `0.5X` raddoppia l'altezza della vista;
  *Center* con `2X` la dimezza. `0` e `-1`: `Value must be positive and nonzero.`, e
  la domanda si ripete.
- `XLINE` e `RAY` non cambiano `EXTMIN`, `EXTMAX` né le viste.

## `autocad-stretch` (PT8)

`STRETCH` con spostamento `(23,7, 11,3)`. Ogni originale sta **347,5 sotto** la sua
copia stirata; `XLINE` e `RAY` stirati stanno 90 più a destra.

- **Archi** (B1, B2) e **segmenti curvi** (C5): la distanza fra corda e punto medio
  **non cambia**. B1 ha freccia 13,507 prima e dopo; in C5 il bulge passa da 1 a
  `0,518364`, il rapporto fra le due corde. Con i due estremi dentro l'arco si sposta
  intero (B3, C6).
- **Arco d'ellisse** (B4): è l'affinità che porta la corda vecchia sulla nuova e
  lascia uguali le distanze dalla corda. Ricalcolata a parte dà lo stesso centro e lo
  stesso rapporto del DXF (`189,95358; 415,92791` e `0,2930339`).
- **Spline:** per passaggi si sposta il punto e la curva si ricalcola (B5); per
  vertici si sposta il solo vertice (B6).
- **Il bordo della finestra conta come dentro** (A4). Una linea i cui estremi vanno a
  coincidere resta, lunga zero (A5).
- **Testo *Fit*** con dentro il solo secondo punto (D7): si sposta intero. Il
  risultato nel file è a `(+47,4, +22,6)` perché la finestra della prova dopo, D8, lo
  ha preso un'altra volta: **D7 non è un riferimento** per lo spostamento.
- **Quote:** si muovono i punti dentro la finestra e la quota si rigenera. In E1 ed E3
  la linea di quota passa ancora per il suo punto di prima, che è fuori; in E4 l'arco
  tiene il raggio. La radiale (E5), con dentro il punto sul cerchio e il testo, si
  sposta intera, centro compreso, e il cerchio resta: `Dimension disassociated.` Con il
  solo testo dentro (E2, E6) si sposta anche la linea di quota: **non sono
  riferimenti** (decisione D11).
- **Retini:** quello associativo segue il contorno (F1), quello no resta fermo (F2):
  **F2 non è un riferimento** (decisione D10). L'origine del motivo non cambia.
- **Ogni oggetto ha la sua finestra, la prima che lo prende.** Con due finestre sulla
  stessa linea si muove solo l'estremo della prima (G1); un oggetto aggiunto con un
  clic si sposta intero, mentre l'altro si stira (G2). Tolto con *Remove* resta fermo
  (G3b); preso con una finestra da sinistra a destra si sposta intero (G4).
- **Selezione fatta prima** (G5): `STRETCH` non chiede gli oggetti e li sposta interi.
- `XLINE` e `RAY` si spostano se il punto base è dentro.

## `autocad-array` (PT9)

`-ARRAY` rettangolare (R1–R6), polare (P1–P11) e oltre il limite (M1). L'originale è
il primo elemento della sua serie.

- **L'ordine delle copie:** una colonna dopo l'altra, e in ogni colonna le righe (R1,
  dagli handle); con due oggetti, tutti e due a ogni elemento (R6).
- Con una riga sola si chiede solo la distanza fra le colonne (R3). 1 × 1:
  `One-element array, nothing to do.`
- Con Invio al numero di elementi si chiedono l'angolo da riempire e `Angle between
  items:`; 150° ogni 37,5° danno 5 elementi (P6).
- **Senza rotazione** gira intorno al centro l'inizio della linea (P2), l'inserimento
  di testo e blocco (P5, P7), l'origine della prima linea d'estensione della quota
  (P11), il punto di *Base* (P9).
- **Oltre `MaxArray`** (100000, un'impostazione del registro): con 317 × 317 il
  comando finisce dopo il numero delle colonne, senza messaggio e senza oggetti. Il
  messaggio c'è con l'interfaccia («Prove a mano»).

## `autocad-matchprop-align` (PT10, PT11)

Ogni oggetto cambiato ha il suo gemello intatto **237,5 più in alto**.

- **Da linea** a cerchio, testo e quota: layer, colore, tipo, scala, spessore di linea
  e *Thickness* (non alla quota).
- **Da testo a testo:** stile, altezza, rotazione, larghezza e obliquo. **Da testo a
  `MTEXT`:** stile, altezza **e rotazione** (D5 ha la direzione a 12°). **Da `MTEXT` a
  testo:** stile e altezza; la larghezza resta 1 anche se lo stile ha 1,1.
- **Quote:** le variabili sovrascritte. **Polilinee:** la larghezza costante.
  **Retini:** motivo, scala e colore nei due versi, da pieno a righe e viceversa;
  angolo, isole e origine sono uguali in tutti, quindi il disegno non dice se passano.
- Partenza su un layer bloccato: funziona, e la destinazione finisce lì. Destinazione
  su un layer bloccato: `Destination object on a locked layer. Cannot be updated.`
- **`ALIGN`** con tre coppie non chiede la scala e dà il risultato di due coppie senza
  scala. Due punti di partenza, o due arrivi, uguali: il messaggio, e **la stessa
  domanda si ripete** (AL5, AL6).
- `MATCHPROP` nella console si carica con `(arxload "acmatch.crx")`: con l'interfaccia
  non serve.

## `autocad-ciambelle-nuvole` (PT12, PT21)

`DONUT` (N1–N6), `REVCLOUD` *Object* (C1–C6, con il gemello intatto **60 più in
alto**) e le polilinee larghe W1–W5.

- **`DONUT`:** due vertici, prima a sinistra e poi a destra del centro, bulge 1. 10/5
  dà 5/10, e la volta dopo i valori proposti sono già scambiati; 6/6 ha larghezza 0. −4
  interno: `Value must be positive.`; −9 esterno: `Value must be positive and
  nonzero.`
- **La regola di `REVCLOUD`**, con minima e massima uguali, si legge per intero: i
  vertici stanno a distanza esattamente uguale all'arco dato, **misurata lungo il
  contorno** dal suo inizio, e l'ultimo arco prende il resto. Gli archi sono il
  contorno diviso l'arco, arrotondato: 11,04 → 11; 11,31 → 11; 16,23 → 16; 7,79 → 8;
  7,04 → 7; 9,64 → 10 (la soglia sta fra 0,31 e 0,64: prendiamo la metà). Gli spigoli
  si tagliano. Il bulge è `0,52056705` = `tan(27,5°)`, archi di 110°; *Reverse
  direction* ne cambia il segno.
- La polilinea aperta è accettata e resta aperta (C4). Tutti i contorni chiusi sono
  antiorari: il verso su uno orario non è registrato.
- La massima non può superare tre volte la minima.
- **Non ci sono:** *Rectangular* e *Polygonal*, che la console rifiuta e che stanno in
  `autocad-revcloud-a-mano`, e l'aspetto di W1–W5, che è una prova a mano.

## `autocad-revcloud-a-mano` (PT12)

`REVCLOUD` *Rectangular* (R1–R4) e *Polygonal* (P1), arco 7, in AutoCAD 2021 con
l'interfaccia. R1 ha la variazione degli archi accesa, com'è di fabbrica; le altre
l'hanno spenta (`REVCLOUDARCVARIANCE` 0).

- **Con la variazione spenta vale la regola di *Object*:** vertici ogni 7 esatti lungo
  il contorno, spigoli tagliati, l'ultimo arco con il resto. R2–R4 hanno 16 archi (113,6
  / 7 = 16,23) e l'ultimo di 8,6; P1 ne ha 22 (153,81 / 7 = 21,97) e l'ultimo di 6,81.
  Il bulge è sempre `0,52056705`, con la gobba all'esterno.
- **Con la variazione accesa** gli archi sono irregolari: R1 ne ha 18, da 4,81 a 8,73
  lungo il contorno. **R1 non è un riferimento.**
- ***Rectangular*** parte dal primo spigolo e percorre prima il lato verticale: R1–R3
  girano in senso orario con il bulge negativo, R4 antiorario con il bulge positivo.
- ***Polygonal*** segue i punti nell'ordine dato; Invio chiude.
- La lunghezza è una domanda sola: `Specify approximate length of arc <…>:`. Nessuna
  domanda del verso e nessun messaggio alla fine.
- **Non c'è:** *Polygonal* con i punti in senso orario.

## `autocad-086-integrazioni` (PT12, PT17)

Dieci blocchi e quattro nuvole. Riletto nel DXF: rotazioni, bulge, vertici e aree sono
quelli della pull request.

- **Blocco allineato su un vertice** (D1, D2, M1–M4, y 0): la direzione del **tratto che
  comincia lì**, nel verso della polilinea, con `DIVIDE` e con `MEASURE`, anche misurando
  dalla fine. Sull'ultimo vertice quella dell'ultimo tratto, sull'inizio quella del primo
  (decisione D15; i valori sono in [PT17](PT17-divide-measure.md)).
- **`REVCLOUD` *Object* su una polilinea che si incrocia** (X1–X4, y 60, il gemello 60 più
  in alto): la converte senza messaggi, con i vertici ogni 7 lungo il contorno come sempre
  e **un bulge solo per tutta la nuvola**.
- **Il segno del bulge** è quello dell'area del contorno (X4: 300). Con due lobi uguali
  l'area è 0, e il segno è quello dell'area dei vertici della nuvola: −3,6, +2,4 e +3,6 in
  X1, X2 e X3. AutoCAD non dice quale regola usa: questa dà il risultato giusto anche in
  C1–C6, R1–R4 e P1 (decisione D14; [PT12](PT12-donut-revcloud.md)).
- **Non c'è:** un contorno con tutte e due le aree zero; *Polygonal* su un contorno che si
  incrocia; un blocco su un vertice fra un segmento dritto e un arco.

## `autocad-punti` (PT13, PT14, PT17)

`POINT` con i venti valori di `PDMODE` e i tre di `PDSIZE`, `_nod`; `DIVIDE` in 5 (y
70), `MEASURE` 7,3 scegliendo verso l'inizio (y 130) e verso la fine (y 190) di nove
oggetti; i rifiuti; *Block*.

- **`PDMODE`** scrive `Regenerating model.` dopo ogni valore accettato, `PDSIZE` no.
  5: `Cannot set PDMODE to that value.`, `*Invalid*`, e il comando finisce. 101:
  `Requires an integer between 0 and 100.`, e la domanda si ripete.
- Un punto disegnato con l'UCS ruotato di 30° (`A5`) ha il gruppo 50 a **330**, e il
  trattino di `PDMODE` 4 sta a 120°: la figura è girata di +30°, l'opposto del gruppo 50.
- **`DIVIDE`:** 4 punti sugli oggetti aperti, 5 su quelli chiusi, il primo sull'inizio.
- **`MEASURE` su una curva chiusa:** il clic nella seconda metà fa misurare
  **all'indietro** dallo stesso inizio (polilinea, 13 punti in tutti e due i casi;
  ellisse; spline); a metà esatta, all'indietro. Il cerchio no: sempre da 0°
  antiorario.
- **L'ordine dei punti** nel file è quello della curva, dal suo inizio, anche quando si
  misura dalla fine; e con *Block* allineato la rotazione è la tangente nel verso della
  curva.
- `MEASURE` 10 su una linea lunga 30: tre punti, l'ultimo sull'estremo. Un tratto più
  lungo: `Object isn't that long.` `DIVIDE` di un testo: `Cannot divide that object.`
- L'aspetto dei simboli di `PDMODE` si vede solo a schermo («Prove a mano»).

## `autocad-punto-normale` (PT13, PT22)

Tre `POINT`, i primi due con la normale `(0,0,−1)` e una `LINE` accanto nello stesso UCS.
Riletto nel DXF; il gruppo 50 e il trattino ricalcolati dalle rotazioni dell'UCS sono gli
stessi.

| | UCS | 10, 20 | 50 | Trattino di `PDMODE` 4 | Rotazione della figura |
|---|---|---|---|---|---|
| A (`8C`) | 180° intorno a X, poi 30° intorno a Z | `8.352112, -10.133717` | 150 | 240° | 150° |
| B (`8E`) | 180° intorno a X | `51.7, -8.9` | 180 | 270° | 180° |
| C (`90`) | globale | `91.8, 6.3` | assente | 90° | 0° |

- **10 e 20 sono globali**, come nella `LINE` (decisione D13).
- **Il gruppo 50 non lo è:** è l'opposto dell'angolo dell'asse X dell'UCS, misurato nel
  sistema dell'oggetto. La figura è girata di `−g50` con la normale +Z e di `+g50` con la −Z.
  Il modello tiene la rotazione della figura, e converte solo `io`
  ([PT13](PT13-lettura-scrittura.md), punto 1).
- In 30 e in 220 ci sono resti di arrotondamento (`1E-15` e `−1E-16`): la normale vale
  comunque −Z.
- **Non c'è:** un `POINT` ruotato o specchiato con `ROTATE` e `MIRROR`.

## `autocad-rette` (PT13, PT15, PT16)

Una prova per cella: la cella *n* parte da x = 150 · *n*. Il gemello intatto è **55 più
a destra**.

- **`XLINE`:** *Bisect* di un angolo piatto dà la perpendicolare (250° con i punti a
  160° e 340°), di uno nullo la retta lungo i due punti. *Offset* con una distanza ha
  la base spostata di lato, con *Through* ha per base il punto dato. Un punto di
  passaggio uguale alla base: `*Invalid*`, e la domanda si ripete. *Undo* non c'è.
- **Snap:** `_mid` di una `XLINE` è la base, `_end` di un `RAY` il suo inizio; gli altri
  due non trovano niente.
- **`TRIM`:** una `XLINE` diventa un `RAY`, e tagliata fra due limiti due `RAY`; un
  `RAY` tagliato oltre il limite diventa una `LINE`, prima del limite un `RAY` più
  corto. Con il limite sull'inizio: `No intersections in the interior of the curve.`
- **L'identità** (gli handle): quando i pezzi sono due, la tiene quello che viene prima
  nel verso della direzione, sia in `TRIM` sia in `BREAK`. Il `RAY` all'indietro ha la
  direzione girata.
- **`EXTEND`** di una `XLINE`: `Cannot EXTEND this object.`; di un `RAY` che attraversa
  già il confine: `Object does not intersect an edge.` Un confine dietro il suo inizio
  non è provato.
- **`FILLET`** e **`CHAMFER`** danno due `RAY`, più l'`ARC` o la `LINE`; una linea o un
  arco dall'altra parte si allunga o si accorcia.
- **Rifiuti:** `JOIN` `Line, open polyline, arc, elliptical arc, or open spline
  expected.`; `LENGTHEN` `This object has no length definition.` e `Cannot LENGTHEN
  this object.`; `EXPLODE` `Cannot explode XLINE` e `Cannot explode RAY`.
- `MOVE`, `ROTATE`, `SCALE`, `MIRROR` e il blocco a scala non uniforme esploso (75° →
  61,8°) fanno ciò che dice l'[ADR 0064](../../adr/0064-punti-e-rette-illimitate.md),
  e così le estensioni.

## Correzioni alle pull request

Le descrizioni su dxf-test-file non si toccano. Dove dicono altro vale il DXF:

| Pull request | Dice | Nel DXF |
|---|---|---|
| 42 | il testo *Fit* (D7) si sposta di due volte lo spostamento | si sposta di uno; la finestra di D8 lo ha ripreso |
| 44 | da testo a `MTEXT` passano stile e altezza | passa anche la rotazione |
| 46 | `MEASURE` 7,3 sulla polilinea chiusa dà 11 e 12 punti | 13 e 13, nei due versi |

## Prove a mano

Quelle che servono all'interfaccia di AutoCAD, perché la console non può farle. **Sono
tutte fatte.**

1. **`REVCLOUD` *Rectangular* e *Polygonal*: fatta** il 2026-12-30. È il disegno
   `autocad-revcloud-a-mano`, qui sopra.
2. **I grip di `XLINE` e `RAY`: fatta** il 2026-12-30, in AutoCAD 2021. Nessun file: si
   vedono solo a schermo.
   - La `XLINE` ne ha tre, la base e uno per parte; il `RAY` due, l'inizio e uno davanti.
   - Quelli esterni della `XLINE` stanno a un decimo dell'altezza della vista dalla base:
     10 con la vista alta 100, 5 con la vista alta 50. La distanza si calcola alla
     selezione, e girando la rotella restano fermi sul disegno. Sul `RAY` non è stata
     misurata.
   - La base sposta senza girare; gli altri girano intorno alla base ferma. La direzione
     va sempre dalla base al punto dato, anche dal grip opposto.
3. **Le polilinee larghe: fatta** il 2026-12-31, su `autocad-ciambelle-nuvole` (W1–W5).
   Le schermate le allega il responsabile alla issue di PT21, quando esiste.
   - I bordi si prolungano se `1 / sin(angolo / 2) ≤ 4`, cioè da circa 28,955° in su;
     sotto, taglio dritto sul vertice.
   - Con larghezze diverse nel vertice, taglio dritto.
   - Con un tipo di linea tratteggiato (W4) gli angoli non si prolungano e il motivo
     ricomincia a ogni segmento.
4. **Il messaggio oltre `MaxArray`: fatta** il 2026-12-31, con 317 righe e 317 colonne.
   Dopo il numero delle colonne e prima delle distanze: `Request rejected.`, poi `This would
   create approximately 100488 objects, exceeding the limit of 100000 objects imposed by
   the MaxArray setting.` Il numero conta le copie senza l'originale (317 × 317 − 1).
5. **La schermata di `PDMODE` 4: fatta** il 2026-12-31, su `autocad-punti`. Il trattino del
   punto `A5` (gruppo 50 a 330) sta a 120°. In `autocad-punto-normale` la stessa cosa l'ha
   stampata la console: 240° in A, 270° in B, 90° in C.
