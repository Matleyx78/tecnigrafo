# ADR 0066: Il modello degli schemi

- **Stato:** Accettato
- **Data:** 2026-12-31
- **Completa:** [ADR 0041](0041-documenti-e-ambienti.md), punto 10 (un modulo
  nuovo fra le dipendenze), e [ADR 0011](0011-modalita-di-controllo.md), punto 3
  (domande al modello scritte fuori da `script`)

## Contesto

**tecnischema** è l'ambiente degli schemi elettrici, pneumatici e idraulici
([#868](https://github.com/Matleyx78/tecnigrafo/issues/868)). La sua prima tappa,
la [3.0](../tappe/3.0-modello-degli-schemi.md), ricava da un disegno componenti,
collegamenti, sigle, distinta e lista dei fili. Prima del piano serve il modello
generico, provato su un caso elettrico e uno pneumatico.

Punti fermi, già decisi:

- **la verità è nel disegno** ([#634](https://github.com/Matleyx78/tecnigrafo/issues/634)):
  il modello si calcola dal documento e non lo modifica;
- un motore solo, con i **domini come dati** (#868);
- il CAD 2D si compila senza il modulo, che resta spento nel programma
  rilasciato ([DECISIONI.md](../DECISIONI.md), 2026-12-29);
- la semantica (tipo, parametri, grandezza di ogni porta) c'è dal primo giorno;
  simulazione e diagnosi restano porte aperte.

I simboli esistono già: le librerie CC0 del responsabile, blocchi DXF normali con
i dati negli attributi ([ADR 0045](0045-blocchi-e-attributi.md)). Le loro
specifiche sono bozze nate fuori da Tecnigrafo, e non dicono tutto: che cosa è un
filo, che cosa è un foglio, dove stanno potenziali e numeri. Questo ADR fissa ciò
che il modello legge, cioè il **contratto fra disegno e modello**.

## Decisione

### 1. Il modulo

- Il modulo si chiama **`schematic`** (`tg::schematic`), in una cartella sua.
- **Dipende solo da `core`.** Nessun modulo del CAD 2D dipende da lui. Al grafo
  dell'ADR 0041, punto 10, si aggiunge `schematic → core`.
- Lo compila l'opzione CMake **`TG_BUILD_SCHEMATIC`**, spenta per difetto: il
  programma rilasciato non lo contiene. In CI almeno un job compila e prova il
  modulo, e almeno uno compila `app` senza.
- **Ingresso:** un elenco di documenti in sola lettura (`const core::Document&`),
  ciascuno con un nome, e i dati dei domini. **Uscita:** il modello e l'elenco
  degli avvisi. Stesso ingresso, stessa uscita, nello stesso ordine.
- Un problema del disegno è sempre un **avviso** con il punto e le entità, mai un
  arresto e mai una correzione.

### 2. I concetti

| Concetto | Che cos'è |
|---|---|
| **Dominio** | elettrico, pneumatico, idraulico: una tabella di dati (punto 3) |
| **Simbolo** | un inserimento con gli attributi `TG_…`: una *rappresentazione* sul foglio |
| **Porta** | un punto di collegamento di un simbolo, con dominio, nome, funzione e direzione |
| **Collegamento** | l'insieme delle porte unite da fili, punti e contatti diretti |
| **Potenziale** | i collegamenti uniti dai morsetti, dai rimandi e dallo stesso nome |
| **Sigla** | impianto `=`, posizione `+`, prodotto `-` |
| **Componente** | l'oggetto reale: una sigla, uno o più simboli, le sue parti |
| **Parte** | un pezzo del componente con una sigla propria, come la bobina di una valvola |
| **Foglio** | l'area di un cartiglio, con numero, `=`, `+` e colonne |

Ogni componente porta il suo **tipo** (`TG_CLASS`) e, come **parametri**, tutti gli
altri attributi, anche quelli che il modello non usa. Il tipo si legge dal
simbolo, mai dalla sigla.

### 3. I domini sono dati

Un dominio è una tabella, senza codice proprio nel motore:

- identificatore e lettera del fluido (ISO 1219-2:2012: `P` pneumatica, `H`
  idraulica);
- grandezza delle sue porte (potenziale, pressione) e funzione di ogni nome di
  porta: in pneumatica 1 è alimentazione, 2 e 4 utilizzi, 3 e 5 scarichi, 12 e 14
  pilotaggi (ISO 11727); in idraulica `P`, `T`, `A`, `B`, `X`, `Y`, `L` (ISO
  9461). Una porta senza nome, o con un nome fuori tabella, ha funzione generica;
- layer dei collegamenti (punto 6);
- tipi che lasciano passare il potenziale (il morsetto) e tipi ripetibili
  (punto 8);
- le famiglie (`TG_CATEGORY`) che riconosce quando il simbolo non dichiara altro.

Un **dominio di prova**, solo nei test, dimostra che se ne aggiunge uno senza
toccare il motore.

**Il dominio di una porta** lo dichiara il simbolo, nell'ordine:

1. `TG_DOMAIN<n>`, per la sola porta `n` (simboli misti);
2. `TG_DOMAIN`, per tutto il simbolo: `electrical`, `pneumatic`, `hydraulic`;
3. senza, `TG_MEDIUM` (`air`, `oil`), poi `TG_CATEGORY`.

Un simbolo di cui non si ricava il dominio (GRAFCET, logica, ladder) resta fuori
da componenti e collegamenti, ed è elencato a parte.

### 4. Porte e simboli

- Un simbolo è un inserimento con almeno `TG_CLASS`. Una porta è un attributo
  costante `TG_PIN<n>`: la posizione è il punto di collegamento, il valore è la
  direzione. Il nome è `TG_TERM<n>`, o `TG_TERMINAL` per un morsetto.
- Le posizioni vengono da `core::attributesOf`, che le dà già nelle coordinate del
  disegno, con scala, rotazione e specchiatura dell'inserimento.
- Si leggono solo gli inserimenti del disegno, non quelli annidati in un altro
  blocco.

### 5. Le sigle

Una sigla ha tre parti: `=`, `+` e `-`. Si confrontano senza distinguere
maiuscole e minuscole, come i nomi delle tabelle. Il testo scritto resta com'è: si
confronta la forma letta.

**Forme lette:**

| Forma | Esempio | Lettura |
|---|---|---|
| IEC 81346 (comincia con `=`, `+` o `-`) | `=A1+Q1-K1` | le parti scritte |
| ISO 1219-2:1995, solo in un dominio fluidico | `4-2A1`, `2A1`, `2A` | impianto `=4`, prodotto `2A1` |
| ISO 1219-2:2012, solo in un dominio fluidico | `A-H1.2`, `H1.2`, `1.2` | impianto `=A`, fluido `H`, prodotto `1.2` |
| altro testo | `K1` | prodotto `-K1` |

- **Il fluido** di un codice ISO, se non è scritto, è quello del simbolo: `1.1` su
  un simbolo pneumatico e `P1.1` sono la stessa sigla. Se è scritto e contraddice
  il simbolo, è un avviso.
- **Fluidi diversi, componenti diversi:** `1V1` dell'aria e `1V1` dell'olio sono
  due componenti, con un avviso perché avrebbero la stessa targhetta.
- **Nessuna conversione fra edizioni:** `1V1` e `P1.1` non sono mai uguali.
- **Da fuori**, `-1V1` senza dominio trova il componente se è uno solo;
  altrimenti è un avviso.

**Le parti `=` e `+` che mancano** si prendono, nell'ordine, da: la sigla scritta
per intero sul simbolo; i suoi `TG_PLANT` e `TG_LOCATION`; la cornice di posizione
che lo contiene; il foglio. In `TG_PLANT` e `TG_LOCATION` il segno si può
omettere: `A1` e `=A1` sono lo stesso impianto.

### 6. I fili

- È un filo ogni `LINE`, polilinea aperta o `ARC` che sta su un **layer di
  collegamento**. L'elenco è del dominio: `TG_EL_WIRES`, `TG_PN_LINES` e
  `TG_HY_LINES` per difetto; chi chiama ne può aggiungere. Il layer dà al filo il
  suo dominio.
- Un layer spento o congelato non cambia niente. Le linee dentro i blocchi non
  sono mai fili.
- Il tipo di linea `TG_PILOT` si legge come funzione della linea (pilotaggio o
  drenaggio) e non cambia che cosa è collegato.

### 7. I collegamenti

| Situazione | Collegati? |
|---|---|
| estremo di un filo su un estremo di un altro | sì |
| estremo di un filo in mezzo a un altro (T) | sì, con o senza punto |
| due fili che si attraversano | solo con un punto sull'incrocio |
| porta su un filo, in qualunque posizione | sì |
| porta su porta, senza filo | sì |

- **Il punto** è una piccola forma piena su un layer di collegamento, che contiene
  l'incrocio: `SOLID`, ciambella, retino pieno.
- «Sullo stesso punto» usa la regola delle tolleranze del documento
  ([ADR 0036](0036-tolleranze-di-tecnigrafo.md)). Un estremo libero a non più di
  **1 mm** da un altro estremo, da una porta o dal corpo di un altro filo non è
  collegato, ma dà l'avviso «quasi collegati». Vale quindi anche per la T che non
  arriva o che passa di poco: sembra un collegamento, o un incrocio, e non lo è.
- **Domini diversi** (porta con porta, filo con porta, filo con filo) non si
  uniscono mai, nemmeno aria e olio: è un avviso.
- **Porte dello stesso simbolo sullo stesso filo non interrotto**: avviso
  «scavalcato».
- Un filo che non raggiunge nessuna porta è un avviso.

### 8. I componenti

**Simboli con la stessa sigla completa**, nello stesso dominio o no:

| Caso | Risultato |
|---|---|
| `TG_ROLE` = `slave` | si lega al `master` con la stessa sigla; senza, è un avviso, con la sigla completa del candidato se ce n'è uno solo |
| `slave` con più `master` della sua sigla, in componenti distinti | non si lega a nessuno: un avviso li nomina tutti, e i loro rimandi non danno altri avvisi |
| stesso tipo, porte con nomi diversi (pulsante con 13-14 e 11-12, morsetti di `-X1`) | un componente con più contatti o morsetti |
| tipo ripetibile (serbatoio, segno di un sensore) | un componente; le porte con lo stesso nome sono la stessa porta, quindi i loro fili sono collegati |
| ogni altro caso | componenti distinti, con un avviso |

**Le parti.** Un simbolo può dichiarare le sigle delle sue parti: `TG_SOL_A` e
`TG_SOL_B` per i solenoidi, **`TG_PART<n>`** per ogni altro caso.

- La sigla di una parte si legge nel dominio della parte, che per i solenoidi è
  l'elettrico, e si completa come le altre (punto 5).
- Un simbolo con quella sigla, in qualunque dominio e foglio, **rappresenta la
  parte**: le sue porte sono porte del componente intero.
- Una parte nominata da due componenti è un avviso. Una parte che nessun simbolo
  disegna non lo è, perché lo schema elettrico può mancare: lo diventa solo se c'è
  un unico candidato, lo stesso prodotto con `=` o `+` diversi.

**Simboli senza sigla** (silenziatore, scarico, terra): entrano nei collegamenti;
non sono componenti e non vanno in distinta.

### 9. I fogli

- Un foglio è un inserimento con `TG_CLASS` = `sheet`, nello spazio modello. Gli
  attributi invisibili `TG_AREA1` e `TG_AREA2` stanno sui suoi angoli.
- Porta `TG_SHEET` (il numero), `TG_PLANT`, `TG_LOCATION`, e le costanti
  `TG_COLUMNS` e `TG_FIRST_COLUMN` (10 colonne, da 0, nel cartiglio A3). Se mancano
  valgono 10 e 0; se il valore c'è ma non è valido, per esempio zero colonne, valgono
  10 e 0 con un avviso, e il foglio resta.
- Un simbolo sta nel foglio che contiene il suo punto base. La **colonna** è quella
  del punto base; sul confine fra due vale quella a destra.
- Un documento può avere più fogli. Senza cartigli è un foglio solo, senza numero
  né colonne: i collegamenti ci sono, i rimandi no.
- Due fogli con lo stesso numero, `=` e `+` sono un avviso. Un simbolo fuori da
  ogni foglio, in un documento che ne ha, anche.
- **Cornice di posizione:** una polilinea chiusa sul layer `TG_LOCATIONS`, con
  dentro un'etichetta `TG_CLASS` = `location_label` che porta `TG_LOCATION` e, se
  serve, `TG_PLANT`. Fra cornici una dentro l'altra vale la più interna.
- **I rimandi** si scrivono `/foglio.colonna`, preceduti da `=` e `+` se sono
  diversi. Il modello li calcola, li confronta con `TG_XREF` e segnala le
  differenze.

### 10. Potenziali e numeri

- **Etichette con un pin** appoggiate sul filo: `TG_CLASS` = `potential_label` con
  `TG_SIGNAL`, e `TG_CLASS` = `wire_label` con `TG_WIRE`. Un testo libero non conta
  mai. Un'etichetta che non tocca un filo è un avviso.
- **Un'etichetta non unisce niente da sola:** se il pin cade sull'incrocio senza punto
  di due fili non collegati, non vale per nessuno dei due, ed è un avviso.
- **Stesso nome, stesso potenziale**, in tutti i fogli dell'insieme.
- **Rimandi di foglio** (`folio_reference`): uscita ed entrata con lo stesso
  `TG_SIGNAL` sono collegate. Un'uscita senza entrata, o il contrario, è un avviso.
- **Le terre** non hanno un potenziale proprio: dove serve si mette un'etichetta
  `PE`. Due simboli di terra senza etichetta non risultano collegati fra loro.
- **Il morsetto** lascia passare il potenziale e separa i collegamenti: ai suoi
  lati i numeri possono essere diversi. Ogni altro componente interrompe.
- Avvisi: collegamento senza numero né potenziale; due numeri sullo stesso
  collegamento; lo stesso numero su collegamenti di potenziale diverso; due nomi
  di potenziale uniti.
- Nei fluidi la stessa etichetta porta il codice del tubo (`2-Ø20`).

### 11. Le liste

Sono viste calcolate dal modello, in un ordine fissato:

- **distinta:** una riga per componente, con tipo, descrizione, costruttore e
  codice. Una parte ha una riga sua solo se ha un codice articolo suo;
- **lista dei fili:** una riga per collegamento, con numero, potenziale e tutte le
  porte che unisce. Con tre o più porte il disegno non dice quali fili reali le
  uniscono, e il modello non lo inventa;
- **piano dei morsetti:** per ogni morsettiera, i morsetti in ordine con ciò che
  hanno ai due lati;
- **rimandi:** per ogni componente con più simboli, dove sta ciascuno.

### 12. Domande al modello

- `script` impara, **una volta sola**, ad accettare definizioni e domande
  registrate da fuori. Le domande degli schemi stanno nella cartella di
  `schematic`, in un target separato che dipende da `schematic` e `script`; il
  modulo resta con la sola dipendenza da `core`.
- `tecnigrafo-script` le registra solo quando il modulo è compilato.
- Stesso formato, stesso catalogo e stesse regole di stabilità delle altre
  ([verifica/domande.md](../verifica/domande.md)). Lo stesso aggancio serve al 3D.

## Prova a tavolino

### Caso elettrico: `avviamento-diretto.dxf`

Dai campioni pubblici ([0.8/dxf-di-prova.md](../tappe/0.8/dxf-di-prova.md)): 11
simboli, 35 porte, 26 linee, quattro punti.

| Regola | Risultato |
|---|---|
| dominio (3) | nessun `TG_DOMAIN` né `TG_MEDIUM`: lo dà `TG_CATEGORY` |
| componenti (8) | 7: `-Q1`, `-K1`, `-F2`, `-M1`, `-S0`, `-S1`, `-P1` |
| `-K1` | una bobina `master` e tre contatti `slave` (1-2/3-4/5-6, 13-14, 23-24) |
| `-F2` | il relè termico `master` e il suo contatto 95-96 `slave` |
| collegamenti (7) | 18; per esempio `-F2:96, -S1:13, -K1:13`, unito da una T |
| numeri (10) | nessuno: 18 avvisi, perché `L1` e `+24 V DC` sono testi liberi |
| rimandi (9) | nessuno: manca il cartiglio, e `/1.9` non è verificabile |

Regge, ma mostra che cosa manca all'esempio: cartiglio, etichette, morsetti, un
secondo foglio.

### Caso pneumatico: `cilindro-doppio-effetto.dxf`

Dalla libreria del responsabile: 8 simboli, 16 porte, 12 linee.

| Regola | Risultato |
|---|---|
| dominio (3) | `TG_MEDIUM` = `air` |
| sigle (5) | `1V1` è ISO 1995: prodotto `-1V1`, fluido aria |
| componenti (8) | 6: `1A1`, `1V1`, `1V2`, `1V3`, `0Z1`, `0Z2`; i due silenziatori non hanno sigla |
| collegamenti (7) | 8, di cui **due senza filo**: `1V1:3` e `1V1:5` con i silenziatori |
| funzioni (3) | `1V1:1` alimentazione, `1V1:3` e `1V1:5` scarichi |

Il motore è lo stesso del caso elettrico: cambiano solo i dati del dominio.

### L'elettrovalvola

Due fogli: il 2, elettrico (`=A1`, `+Q1`), e il 3, pneumatico (`=A1`, `+M1`).

| Passo | Risultato |
|---|---|
| Foglio 3: valvola `1V1`, `TG_SOL_A` = `-Y1` | componente `=A1+M1-1V1` (aria), con la parte `=A1+M1-Y1`, letta nel dominio elettrico |
| Foglio 2: simbolo della bobina, `TG_REF` = `-Y1`, senza altro | sigla `=A1+Q1-Y1`: **non** è la stessa, perché il foglio la mette nel quadro |
| Foglio 2: la bobina dentro una cornice `+M1` | sigla `=A1+M1-Y1`: rappresenta la parte |
| Risultato | un componente, `1V1`: porte 1–5 in aria, `A1` e `A2` elettriche; una riga in distinta |
| Rimandi | dalla valvola `+Q1/2.c` e dalla bobina `+M1/3.c`, con la colonna `c` di ciascuna: il `+` c'è perché i due fogli l'hanno diverso, e la cornice non conta |
| Bistabile, `TG_SOL_B` = `-Y2` | la stessa regola, con due parti |

Il secondo passo è il caso che capiterà più spesso: senza cornice il legame non
scatta. È giusto così, perché la bobina non è nel quadro, ma l'avviso dice qual è
la sigla dell'unico candidato, e basta la cornice o la sigla intera sul simbolo.

### Un controllo in più: `centralina-cilindro.dxf`

Oleodinamica, 9 simboli. Il serbatoio `0Z1` compare tre volte: senza i tipi
ripetibili sarebbero avvisi e 7 collegamenti; con la regola è un componente solo e
i collegamenti sono 5.

## Che cosa chiede alle librerie di simboli

I simboli di oggi funzionano senza modifiche. Il responsabile aggiunge, quando
rigenera le librerie:

- il cartiglio `TG_SHEET_A3` e le etichette `TG_LABEL_POTENTIAL`, `TG_LABEL_WIRE`
  e `TG_LABEL_LOCATION`, già preparati;
- `TG_DOMAIN` su tutti i simboli;
- `TG_PART1` sui pressostati fluidici, per nominare il contatto elettrico;
- la ISO 11727 al posto della ISO 5599-3, ritirata, nella specifica fluidica.

## Alternative considerate

- **La stessa sigla per valvola e bobina:** regola più semplice, ma `-Y1`
  sparirebbe dallo schema elettrico, e una bistabile avrebbe due bobine distinte
  solo dai morsetti.
- **Valvola e bobina come due componenti legati:** due righe in distinta per un
  oggetto solo.
- **Un formato di sigla per dominio:** `1V1` nello schema e `-1V1` nell'assieme
  sarebbero cose diverse, contro la #868.
- **Solo la ISO 1219-2:2012:** gli schemi e i simboli di oggi usano la forma del
  1995.
- **Il dominio dalla linea collegata:** un filo su una bocca dell'aria non sarebbe
  più un errore.
- **È un filo ciò che tocca una porta:** le cornici diventerebbero fili, e un filo
  staccato non si vedrebbe.
- **Dati nascosti (XDATA) sui fili:** una linea disegnata in AutoCAD non li
  avrebbe.
- **Il punto obbligatorio sulle T:** molti disegni non lo mettono.
- **Un file o un layout per foglio:** nel primo caso `=`, `+` e colonne
  starebbero fuori dal disegno; i layout arrivano dopo la 1.0.
- **Il testo più vicino come numero di filo:** con fili a 5 mm sbaglia, e una nota
  diventerebbe un numero.
- **Numeri assegnati dal modello:** non sarebbero nel disegno. Li scriveranno i
  comandi, in un'altra tappa.
- **Un potenziale fisso sulle terre:** lo `0V` di un alimentatore è di solito
  collegato a terra, e ogni schema normale darebbe l'avviso dei due nomi uniti.
- **Domande degli schemi dentro `script`:** ogni pacchetto toccherebbe la tabella
  comune, insieme alle altre linee. **Uno strumento separato:** si riscriverebbero
  lettura, confronto e CI.

## Conseguenze

- Il contratto fra disegno e modello sta qui. Le specifiche delle librerie lo
  seguono, e un attributo nuovo che il modello deve leggere passa da un ADR.
- I disegni con testi liberi al posto delle etichette danno i collegamenti, ma non
  potenziali né numeri.
- Un layer di collegamento con un altro nome va indicato da chi chiama, finché non
  c'è il file di progetto.
- La soglia di 1 mm entra in [REGOLE-NUMERICHE.md](../REGOLE-NUMERICHE.md) con il
  piano della tappa.
- La ISO 1219-2:2012 e la IEC 81346 sono state lette da fonti pubbliche, non dal
  testo integrale. Se il testo smentisce una forma del punto 5, si corregge la
  lettura della sigla, non il modello.
- La simulazione e la diagnosi trovano già tipo, parametri, dominio e funzione di
  ogni porta.
