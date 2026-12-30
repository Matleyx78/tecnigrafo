<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 The Tecnigrafo authors -->

# Misura dei pacchetti della 0.8.3 (#442)

- **Pacchetto:** [0.8.3-PT32](PT32-misura-pacchetti.md), issue #1262
- **Autore:** Claude (Claude Code), claude-opus-5-6, impegno medium
- **Data:** 2026-12-30
- **Dati:** API REST di GitHub, lette dallo script il 2026-12-30 alle 12:41
  UTC, e `main` al commit `f4f5ae2`, dopo l'unione di PT31 (#1358), l'ultima
  della tappa (08:35 UTC)
- **Stato:** misura per il responsabile. **Nessuna proposta nuova** sulla #442.

È la quinta misura con lo stesso script, dopo quelle della
[0.7.5](../0.7.5/misura-pacchetti.md), della [0.8](../0.8/misura-pacchetti.md),
della [0.8.1](../0.8.1/misura-pacchetti.md) e della
[0.8.2](../0.8.2/misura-pacchetti.md), e la prima con `--perdite`. Le tabelle
delle sezioni 2, 6 e 8 sono l'uscita di `scripts/misura_pacchetti.py`; quelle
delle sezioni 2.8, 3, 4, 5 e 7 le ho contate a mano da lì e dai commenti, con le
regole della sezione 1. Dove il testo stima, lo dice.

## In breve

Lo script trova 53 pull request principali unite: 33 pacchetti di lavoro (25
medi, 4 impegnativi, 4 facili) e 20 di riferimenti.

1. **I pacchetti dei tipi hanno retto.** Quattordici medi (PT13–PT26), 13 dei
   quali con riferimenti leggeri: tutti uniti, nessuna correzione del codice
   dopo l'unione, 3 con una run fallita, 4 fermate in 3 pacchetti (sezione 5.1).
2. **La catena delle fondamenta è costata il 30 % del codice della tappa**
   (6492 righe su 21 351) e 9 giri di revisione, senza fermate per il
   responsabile. Dalla presa di PT6 all'unione di PT10 passano 256 ore, ma
   quasi tutte sono attesa: con la macchina accesa, dalla ripresa a PT10 unito
   ne passano 20 (sezione 5.2).
3. **Il tempo perso sta in un buco solo.** Fra il 18 dicembre alle 17:36 e il
   26 alle 11:33 la catena è rimasta ferma, circa 186 ore delle 280 ferme: le
   menzioni a Codex restavano senza risposta. Dopo, con la macchina della
   catena, 48 delle 53 pull request principali si sono unite in 93 ore
   (sezioni 6 e 7).
4. **Le run fallite di Codex sono crollate**: 2 medi su 12 (17 %), contro il
   73 % della 0.8.2; Claude 2 su 13 (15 %). I giri di revisione invece
   crescono per Claude: 11 medi su 13 ne hanno almeno due (0.8.2: 3 su 12).
5. **Una correzione del codice dopo l'unione**, la prima di queste misure: la
   #1280 al controllo di LibreDWG in CI (PT2). Il codice del programma non ne ha
   avute.
6. **L'impegno usato non è quello del piano**: la macchina ha avviato Codex
   con impegno alto anche dove il piano diceva medio (sezione 4).

## 1. Metodo e limiti

Metodo e definizioni sono quelli della [misura della 0.8](../0.8/misura-pacchetti.md),
sezione 1, e della [0.8.2](../0.8.2/misura-pacchetti.md). I calcoli non
cambiano.

**Lo script cambia in tre punti di lettura**, con i loro test, perché la 0.8.3
si legga giusta:

- **Correzioni delle schede prese per il pacchetto.** La #1302 (PT13) e la
  #1303 (PT20) correggono la scheda e portano il codice nel titolo; sono unite
  prima del codice, e lo script le prendeva come principali al posto della
  #1311 e della #1322, che contava come «correzioni del codice». È il caso di
  PT19 della 0.8.1, corretto allora nei dati; qui le due pull request entrano
  in `MANUAL_CARD_FIX`, la tabella che lo script ha già per questo, e la
  misura si rifà con un comando solo. Nelle tabelle sono «documenti».
- **Modello e impegno come li scrive la macchina.** `claude-opus-5-6` si legge
  «Claude Opus 5.6» (prima «Claude Opus»), e `impegno high` si legge «alto»
  (prima «non dichiarato»). Conta il primo impegno scritto, in italiano o in
  inglese.
- **Una correzione che non porta il codice del pacchetto.** La #1280 corregge
  `leggi.py`, il controllo di LibreDWG di PT2, dieci giorni dopo l'unione della
  #1264; nomina PT2 senza la tappa, e lo script non la vedeva. Entra in
  `MANUAL_FIX`, la tabella delle attribuzioni a mano.

Prima di questi cambi lo script dava 2 correzioni del codice, tutte e due false
(#1311 e #1322), e 25 pacchetti di lavoro senza impegno dichiarato; ora 1, la
#1280, e 1. L'unico senza impegno è PT2, che scrive «impegno **Alto**» in
grassetto: a mano è alto.

**Correzioni del codice.** Ho guardato anche i file delle altre pull request
unite dalla #1264 che lo script non attribuisce: CI e script della catena,
documenti, schede e un test di `cmd` (#1275). Oltre alla #1280 nessuna corregge
il codice di un pacchetto della 0.8.3 dopo la sua unione. La #1280 tocca solo il
controllo in CI e i documenti, non il programma; è «codice» per la definizione
dello script, perché non sta tutta in `tests/verifica/` né tutta nei documenti.

**Giri di revisione.** I commenti con «Giro di revisione:» nella pull request
principale. I giri delle correzioni delle schede (#1297: 3, #1302: 3, #1303: 2)
non contano.

**Fermate.** Nelle misure precedenti erano i commenti che cominciano con «Serve
una decisione del responsabile», senza i rimandi. Con la macchina alcune fermate
hanno un'altra forma: il verbale del giro 3 (PT24, PT28), uno smistamento che
lascia un punto al responsabile (PT1, PT13). Conto **tutte le fermate arrivate
al responsabile**: 13. Con la regola alla lettera sarebbero 9, quindi il
confronto con la 0.8.2 (15) è prudente. Gli smistamenti chiusi fra gli agenti
sono a parte.

**Correzioni delle schede durante il lavoro** (la scheda di un pacchetto in
lavoro, o i cui riferimenti sono in lavoro): #1280 (PT10, oltre al codice di PT2), #1294 (PT12), #1297
(PT15), #1302 (PT13), #1303 (PT20). Le #1316 e #1320 correggono PT14, PT17 e
PT25 prima che comincino, e non contano.

**Limiti**, oltre a quelli delle misure precedenti:

- **Due motori nella stessa tappa.** Fino al 18 dicembre la catena andava con le
  menzioni, dal 26 con la macchina ([ADR 0063](../../adr/0063-macchina-della-catena.md)).
  PT1, PT2, PT5, PT33 e PT6 sono uniti prima; PT3, PT7 e PT9 sono scritti prima
  e uniti dopo; gli altri 45 (25 di lavoro, 20 di riferimenti) sono tutti della
  macchina.
- **Regole e CI cambiate a tappa aperta.** Tolto macOS (#1323, 27 dicembre);
  merge alla `pronta` e revisione senza aspettare la CI (#1340, 29 dicembre);
  sanitizer in due job (#1345, 29 dicembre).
- **`--perdite` finisce al momento della lettura**, perché PT32 è ancora aperta:
  le ultime 4 ore, dopo PT31, sono di questa misura.
- **Una sola lettura della quota** (26 dicembre): l'uso settimanale degli
  abbonamenti non si misura.
- **Finestra corta**, e la prova manuale della tappa non è fatta.

## 2. Dati

### 2.1 Tappa 0.8.3

| Tipo | Difficoltà | PR | Commit (med.) | Run CI (med.; tot.) | Run fallite (tot.) | Run annullate (tot.) | PR con ≥1 giro | Ore aperta→unita (med.) | Ore presa→unita (med.) | File (med.) | Righe (med.) | Righe di codice (med.) | Correzioni dei riferimenti (tot.) | Correzioni del codice (tot.) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| pacchetto | facile | 4 | 1,5 | 1,5; 7 | 0 | 0 | 0 | 2,2 | 11,0 | 4 | 121 | 20 | 0 | 0 |
| pacchetto | media | 25 | 4 | 3; 83 | 5 | 7 | 4 | 6,7 | 10,5 | 11 | 992 | 618 | 0 | 1 |
| pacchetto | impegnativa | 4 | 4,5 | 4,5; 16 | 2 | 1 | 2 | 28,9 | 40,3 | 14,5 | 3390 | 1820 | 0 | 0 |
| riferimenti | facile | 1 | 3 | 3; 3 | 0 | 1 | 0 | 2,8 | 2,8 | 6 | 397 | 0 | 1 | 0 |
| riferimenti | media | 19 | 2 | 2; 30 | 3 | 1 | 3 | 3,0 | 3,4 | 4 | 73 | 0 | 9 | 0 |

### 2.2 Per difficoltà e autore, pacchetti di lavoro

| Pacchetti di lavoro | PR | Run fallite | PR con ≥1 giro | Quota con ≥1 giro | Run (med.) | Righe (med.) | Run fallite per 1000 righe |
|---|---|---|---|---|---|---|---|
| facile, claude | 1 | 0 | 0 | 0 % | 3 | 163 | 0 |
| facile, codex | 3 | 0 | 0 | 0 % | 1 | 88 | 0 |
| media, claude | 13 | 2 | 2 | 15 % | 3 | 1694 | 0,11 |
| media, codex | 12 | 3 | 2 | 17 % | 3 | 842 | 0,31 |
| impegnativa, claude | 3 | 2 | 2 | 67 % | 5 | 3763 | 0,19 |
| impegnativa, codex | 1 | 0 | 0 | 0 % | 2 | 426 | 0 |

Pacchetti di lavoro che toccano `app/` o `tests/app/` (Qt): 2, con almeno un giro 0.
Pacchetti di lavoro che non toccano `app/` o `tests/app/` (Qt): 31, con almeno un giro 6 (0.8.3-PT9, 0.8.3-PT10, 0.8.3-PT20, 0.8.3-PT21, 0.8.3-PT23, 0.8.3-PT28).
Spearman tra righe e run fallite prima del verde, pacchetti di lavoro tutti (33): 0,33; con le righe di codice: 0,34.
Spearman tra righe e run fallite prima del verde, pacchetti di lavoro medi (25): 0,09; con le righe di codice: 0,11.

### 2.3 Per fascia e impegno, previsti e dichiarati

**Previsti dal piano**

| Difficoltà | Fascia prevista | Impegno previsto | PR | PR con ≥1 giro | Run fallite (tot.) | Righe (med.) | Correzioni del codice (tot.) |
|---|---|---|---|---|---|---|---|
| facile | leggero | basso | 3 | 0 | 0 | 154 | 0 |
| facile | leggero | medio | 1 | 0 | 0 | 84 | 0 |
| impegnativa | forte | alto | 4 | 2 | 2 | 3390 | 0 |
| media | medio | alto | 5 | 0 | 0 | 1764 | 0 |
| media | medio | medio | 20 | 4 | 5 | 956 | 1 |

**Dichiarati**

| Autore | Modello dichiarato | Impegno | Fonte dell'impegno | PR | PR con ≥1 giro | Run fallite (tot.) | Righe (med.) | Correzioni del codice (tot.) |
|---|---|---|---|---|---|---|---|---|
| claude | Claude Opus 5.5 + Claude Opus | alto | pull request | 2 | 0 | 0 | 1296 | 0 |
| claude | Claude Opus 5.5 + Claude Opus | medio | pull request | 1 | 0 | 0 | 163 | 0 |
| claude | Claude Opus 5.5 + Claude Opus 5.6 | alto | pull request | 1 | 1 | 1 | 3763 | 0 |
| claude | Claude Opus 5.6 | alto | pull request | 6 | 1 | 1 | 1948 | 0 |
| claude | Claude Opus 5.6 | medio | pull request | 7 | 2 | 2 | 1694 | 0 |
| codex | Codex astra | alto | pull request | 1 | 0 | 0 | 426 | 0 |
| codex | Codex sol | alto | pull request | 2 | 0 | 0 | 886 | 0 |
| codex | Codex sol | non dichiarato | non dichiarato | 1 | 0 | 0 | 276 | 1 |
| codex | GPT-6.2 sol | alto | pull request | 10 | 2 | 3 | 842 | 0 |
| codex | GPT-6.2 sol | medio | pull request | 2 | 0 | 0 | 121 | 0 |

«Claude Opus 5.5 + Claude Opus» è lo stesso modello nominato due volte. «Codex
sol» senza impegno è PT2, che a mano è alto (sezione 1).

### 2.4 Misura dei pacchetti (condizione 2)

Pacchetti di lavoro uniti: 33; con più di 15 file (test e documenti compresi): 7; con più di 600 righe di codice: 16; con meno di 150 righe di codice: 9; righe di codice, mediana 560.

Dei 16 oltre le 600 righe, 4 hanno avuto una run fallita (25 %: PT9, PT10,
PT20, PT28); degli altri 17, 2 (12 %: PT21, PT23). Sette superano le 1000 righe
di codice (PT4, PT6, PT7, PT9, PT10, PT11, PT20), contro nessuno nella 0.8.2.

### 2.5 Costi fissi

- Run verde, durata mediana: 36,7 minuti (138 run verdi delle pull request principali, di correzione e dei tentativi).
- Vita della pull request principale: apertura→ultimo verde 3,17 ore, verde→unione 0,02 ore (mediane su 52).
- Pull request principali unite: 53; correzioni dei riferimenti 10, del codice 1, di documenti 2; tentativi non uniti 0.
- Run delle pull request principali: 139, di cui 10 fallite e 10 annullate.

### 2.6 Tempi

Definizioni della misura della 0.7.5, sezione 2.6. Orari UTC.

| Pacchetto | Difficoltà | Ultima dipendenza unita | Prima presa | Ultima presa prima della PR | Unito | Fermo (h) | Ultimo lavoro (h) | Attesa da pronto a presa (h) |
|---|---|---|---|---|---|---|---|---|
| PT1 | impegnativa | — | 15/12 16:36 | 16/12 14:22 | 18/12 15:25 | 21,8 | 49,0 | 0,3 |
| PT2 | media | — | 15/12 16:39 | 15/12 16:48 | 16/12 22:46 | 0,1 | 30,0 | 0,3 |
| PT5 | media | — | 15/12 16:40 | 15/12 16:48 | 16/12 03:10 | 0,1 | 10,4 | 0,3 |
| PT33 | facile | — | 15/12 16:41 | 15/12 16:41 | 18/12 07:43 | 0 | 63,0 | 0,3 |
| PT6 | media | — | 16/12 15:26 | 18/12 05:31 | 18/12 08:25 | 38,1 | 2,9 | 23,1 |
| PT7 | media | — | 15/12 16:48 | 15/12 16:48 | 26/12 13:38 | 0 | 260,8 | 0,5 |
| PT3 | media | PT1 18/12 15:25 | 18/12 15:26 | 18/12 15:26 | 26/12 14:47 | 0 | 191,3 | 0 |
| PT8 | media | PT7 26/12 13:38 | 26/12 13:39 | 26/12 13:39 | 26/12 17:40 | 0 | 4,0 | 0 |
| PT9 | impegnativa | PT1 18/12 15:25 | 18/12 15:26 | 18/12 15:26 | 26/12 13:51 | 0 | 190,4 | 0 |
| PT4 | impegnativa | PT3 26/12 14:47 | 26/12 14:49 | 26/12 14:49 | 27/12 00:37 | 0 | 9,8 | 0 |
| PT10 | impegnativa | PT4 27/12 00:37 | 27/12 00:38 | 27/12 00:38 | 27/12 07:07 | 0 | 6,5 | 0 |
| PT11 | media | PT10 27/12 07:07 | 27/12 07:09 | 27/12 07:09 | 27/12 12:01 | 0 | 4,9 | 0 |
| PT13 | media | PT10 27/12 07:07 | 27/12 07:09 | 27/12 12:04 | 27/12 17:42 | 4,9 | 5,6 | 0 |
| PT20 | media | PT13 27/12 17:42 | 27/12 08:00 | 27/12 17:43 | 28/12 03:54 | 9,7 | 10,2 | -9,7 |
| PT14 | media | PT13 27/12 17:42 | 27/12 19:09 | 27/12 19:09 | 28/12 11:59 | 0 | 16,8 | 1,5 |
| PT21 | media | PT20 28/12 03:54 | 28/12 03:55 | 28/12 03:55 | 28/12 12:35 | 0 | 8,7 | 0 |
| PT22 | media | PT20 28/12 03:54 | 28/12 04:19 | 28/12 04:19 | 28/12 22:58 | 0 | 18,6 | 0,4 |
| PT23 | media | PT20 28/12 03:54 | 28/12 04:47 | 28/12 04:47 | 29/12 09:33 | 0 | 28,8 | 0,9 |
| PT12 | media | PT22 28/12 22:58 | 29/12 00:28 | 29/12 00:28 | 29/12 05:36 | 0 | 5,1 | 1,5 |
| PT15 | media | PT14 28/12 11:59 | 28/12 12:00 | 28/12 12:00 | 28/12 18:27 | 0 | 6,5 | 0 |
| PT16 | media | PT14 28/12 11:59 | 28/12 12:01 | 28/12 12:01 | 28/12 20:16 | 0 | 8,3 | 0 |
| PT18 | media | PT14 28/12 11:59 | 28/12 12:02 | 28/12 12:02 | 29/12 08:27 | 0 | 20,4 | 0,1 |
| PT19 | media | PT14 28/12 11:59 | 28/12 17:48 | 28/12 17:48 | 28/12 23:43 | 0 | 5,9 | 5,8 |
| PT24 | media | PT14 28/12 11:59 | 28/12 17:43 | 28/12 17:43 | 29/12 12:09 | 0 | 18,4 | 5,7 |
| PT26 | media | PT14 28/12 11:59 | 28/12 22:45 | 28/12 22:55 | 29/12 04:40 | 0,2 | 5,8 | 10,8 |
| PT17 | media | PT16 28/12 20:16 | 28/12 20:18 | 29/12 10:45 | 29/12 13:48 | 14,4 | 3,0 | 0 |
| PT25 | media | PT17 29/12 13:48 | 29/12 13:49 | 29/12 16:13 | 29/12 19:12 | 2,4 | 3,0 | 0 |
| PT30 | media | PT25 29/12 19:12 | 29/12 19:14 | 30/12 06:19 | 30/12 08:26 | 11,1 | 2,1 | 0 |
| PT34 | facile | RT34 27/12 20:33 | 27/12 20:35 | 28/12 13:30 | 28/12 17:41 | 16,9 | 4,2 | 0 |
| PT27 | media | PT25 29/12 19:12 | 29/12 19:14 | 29/12 21:24 | 29/12 22:21 | 2,2 | 0,9 | 0 |
| PT28 | media | PT17 29/12 13:48 | 29/12 13:49 | 29/12 13:49 | 29/12 21:14 | 0 | 7,4 | 0 |
| PT29 | facile | PT27 29/12 22:21 | 29/12 22:22 | 29/12 22:22 | 29/12 23:20 | 0 | 1,0 | 0 |
| PT31 | facile | PT30 30/12 08:26 | 30/12 08:27 | 30/12 08:27 | 30/12 08:35 | 0 | 0,1 | 0 |

Percorso critico realizzato: PT1 → PT3 → PT4 → PT10 → PT13 → PT14 → PT16 → PT17 → PT25 → PT30 → PT31; dall'unione di PT1 all'ultima unione 281,2 ore, ultimo lavoro dei nodi dopo il primo 246,7 ore; fermi di tutti i pacchetti 125,4 ore; attesa da pronto a presa, mediana 0 ore su 33 pacchetti di lavoro; dalla prima issue all'ultima unione 352,3 ore.

**Come leggerla.** L'«ultimo lavoro» di PT3, PT7 e PT9 (191, 261 e 190 ore) non
è lavoro: le tre pull request erano aperte il 18 dicembre e la revisione è
arrivata il 26. Lo script vede un fermo solo fra due prese prima della pull
request. L'attesa negativa di PT20 è la sua presa prima della correzione
#1303, che lo lega a PT13.

### 2.7 Riferimenti

| Riferimenti | Chi li ha scritti (modello dichiarato) | Domande (fini) | Script (fini) | Correzioni dei riferimenti | Righe |
|---|---|---|---|---|---|
| 0.8.3-RT10 | codex (GPT-6.2 sol) | 22 (0) | 0 (0) | — | 1484 |
| 0.8.3-RT30 | codex (GPT-6.2 sol) | 194 (1) | 0 (0) | #1293, #1298, #1304, #1349 | 566 |
| 0.8.3-RT13 | codex (GPT-6.2 sol) | 19 (2) | 0 (0) | #1305 | 54 |
| 0.8.3-RT20 | codex (GPT-6.2 sol) | 15 (0) | 0 (0) | — | 62 |
| 0.8.3-RT14 | codex (GPT-6.2 sol) | 18 (0) | 0 (0) | #1319 | 73 |
| 0.8.3-RT21 | claude (Claude Opus 5.6) | 18 (0) | 0 (0) | — | 52 |
| 0.8.3-RT22 | claude (Claude Opus 5.6) | 12 (0) | 0 (0) | — | 51 |
| 0.8.3-RT23 | claude (Claude Opus 5.6) | 34 (0) | 0 (0) | — | 125 |
| 0.8.3-RT12 | claude (Claude Opus 5.6) | 12 (0) | 0 (0) | — | 44 |
| 0.8.3-RT15 | claude (Claude Opus 5.6) | 87 (12) | 0 (0) | — | 235 |
| 0.8.3-RT16 | codex (GPT-6.2 sol) | 14 (0) | 0 (0) | — | 54 |
| 0.8.3-RT18 | codex (GPT-6.2 sol) | 6 (0) | 0 (0) | — | 31 |
| 0.8.3-RT19 | claude (Claude Opus 5.6) | 38 (0) | 0 (0) | — | 101 |
| 0.8.3-RT24 | codex (GPT-6.2 sol) | 10 (2) | 0 (0) | — | 36 |
| 0.8.3-RT25 | claude (Claude Opus 5.6) | 6 (0) | 0 (0) | — | 32 |
| 0.8.3-RT26 | claude (Claude Opus 5.6) | 18 (0) | 0 (0) | — | 76 |
| 0.8.3-RT17 | claude (Claude Opus 5.6) | 60 (9) | 0 (0) | #1339, #1341 | 164 |
| 0.8.3-RT27 | codex (GPT-6.2 sol) | 0 (0) | 3 (1) | #1352 | 626 |
| 0.8.3-RT28 | codex (GPT-6.2 sol) | 19 (2) | 1 (1) | — | 294 |
| 0.8.3-RT34 | claude (Claude Opus 5.6) | 58 (29) | 0 (0) | #1328 | 397 |

Per fascia prevista e autore:

| Fascia prevista | Autore | Pacchetti | Correzioni | Per pacchetto | 0.8.2 |
|---|---|---|---|---|---|
| forte | codex | 1 (RT24) | 0 | 0 | 1,0 |
| medio | codex | 1 (RT30) | 4 | 4,0 | — |
| leggero | claude | 10 | 3 | 0,3 | 0,75 |
| leggero | codex | 8 | 3 | 0,4 | 1,0 |

La #1319 (RT14) è il secondo giro che la scheda PT14 prevedeva. Le quattro di
RT30 riguardano i gemelli interi, i casi con più risposte (194 domande).

### 2.8 Giri di revisione, fermate e correzioni delle schede

| Gruppo | Pacchetti | Con ≥1 run fallita | Run fallite | Giri di revisione (med.; tot.) | Con ≥2 giri di revisione | Fermate (pacchetti) | Correzioni delle schede | Correzioni del codice dopo l'unione | Ore presa→unione (med.) | Fermi (h) | Righe di codice (med.) |
|---|---|---|---|---|---|---|---|---|---|---|---|
| A. Medi di Claude con impegno alto previsto | 4 | 0 | 0 | 3; 12 | 3 | 1 (1) | 0 | 0 | 104,9 | 0 | 899 |
| B. Medi di Claude con impegno medio previsto | 9 | 2 | 2 | 3; 25 | 8 | 5 (4) | 2 | 0 | 10,5 | 27,9 | 797 |
| C. Medi di Codex | 12 | 2 | 3 | 2; 22 | 8 | 2 (1) | 2 | 1 (PT2) | 9,6 | 55,3 | 542 |
| D. Impegnativi di codice (PT4, PT9, PT10) | 3 | 2 | 2 | 3; 8 | 3 | 0 | 1 | 0 | 9,8 | 0 | 2004 |
| E. Revisione delle interfacce (PT1) | 1 | 0 | 0 | 2; 2 | 1 | 1 (1) | 0 | 0 | 70,8 | 21,8 | 0 |
| F. Facili (PT29, PT31, PT33, PT34) | 4 | 0 | 0 | 1,5; 6 | 2 | 1 (1) | 0 | 0 | 11,0 | 16,9 | 20 |

A: PT3, PT7, PT8, PT24. B: PT11, PT13, PT14, PT16, PT18, PT20, PT27, PT28,
PT30. C: PT2, PT5, PT6, PT12, PT15, PT17, PT19, PT21, PT22, PT23, PT25, PT26.

Le 13 fermate sono 10 nei pacchetti di lavoro (PT1, PT13, PT17 due, PT24, PT27,
PT28, PT30 due, PT34) e 3 nei riferimenti (RT10, RT15, RT17). Per causa:

- **5 casi di riferimento che sembravano sbagliati:** PT17 due (RT17), PT27
  (RT27), PT30 (RT30), PT34 (RT34);
- **3 buchi di una scheda o di una regola:** PT1 (il nome di un record grezzo),
  PT13 (il 70 di `VIEW`), RT15 (`ELLIPSE` con normale −Z);
- **3 strumenti:** RT10 (LibreDWG su `dwg-blocchi-2018`), RT17 (l'oracolo che
  scriveva `owner` in esadecimale), PT30 (il token della macchina non può
  pubblicare un workflow);
- **2 arresti al giro 3 di revisione:** PT24 (*Open* di `SPLINEDIT`), PT28 (due
  [bloccante] sulla grafica delle quote).

**Smistamenti: 11.** Otto li hanno chiusi gli agenti fra loro (PT6, PT20, PT26,
RT12, RT18, RT27, RT30 e la #1278 di PT4); tre hanno lasciato un punto al
responsabile (PT1, PT13, RT15).

Fuori dal conto, perché non sono domande sul lavoro: il responsabile ha dovuto
chiedere a mano di aggiornare con `main` quattro pull request in conflitto
(#1324, #1326, #1330, #1331). Dal 29 dicembre lo fa il comando del merge
(#1340, #1343).

## 3. Confronto con la 0.8.1 e con la 0.8.2

Le colonne 0.8.1 e 0.8.2 sono quelle delle loro misure.

| Che cosa | 0.8.1 | 0.8.2 | 0.8.3 | Giudizio |
|---|---|---|---|---|
| Pull request principali (lavoro + riferimenti) | 56 (36 + 20) | 40 (26 + 14) | 53 (33 + 20) | — |
| Durata (prima issue → ultima unione) | 135 h | 218 h | 352 h | 186 h sono il buco del 18–26 dicembre |
| Fermi di tutti i pacchetti | 184 h | 133 h | 125 h | in calo, ma il buco qui non c'è (2.6) |
| Fermate per una decisione (nei pacchetti di lavoro) | 20 (16) | 15 (13) | 13 (10) | in lieve calo, con una regola più larga |
| Di cui su casi di riferimento | 13 | 9 | 5 | in calo |
| Correzioni delle schede durante il lavoro | 5 | 4 | 5 | uguale |
| Medi con almeno un giro di CI | 44 % (15 su 34) | 39 % (9 su 23) | 16 % (4 su 25) | grande |
| Medi di Claude / di Codex con almeno un giro | 25 % / 61 % | 8 % (1 su 12) / 73 % (8 su 11) | 15 % (2 su 13) / 17 % (2 su 12) | la distanza sparisce |
| Medi con ≥2 giri di revisione, di Claude / di Codex | 7 su 16 / 16 su 18 | 3 su 12 / 10 su 11 | 11 su 13 / 8 su 12 | si inverte |
| Righe di codice per pacchetto di lavoro (mediana) | 318 | 314 | 560 | grande |
| Pacchetti oltre le 600 righe di codice | 12 su 36 | 3 su 26 | 16 su 33 | grande |
| Spearman righe di codice / run fallite, medi | −0,09 | 0,21 | 0,11 | debole, come prima |
| Correzioni dei riferimenti per pacchetto di riferimenti | 0,65 (13 su 20) | 0,79 (11 su 14) | 0,50 (10 su 20) | meno |
| Correzioni del codice dopo l'unione | 0 | 0 | 1 (#1280, PT2) | la prima, nel controllo in CI; finestre corte |
| Run annullate delle pull request principali | 82 su 215 | 40 su 142 | 10 su 139 | grande |
| Durata mediana di una run verde | 22,3 min | 25,3 min | 36,7 min | continua a crescere |
| Apertura → ultimo verde (mediana) | 1,98 h | 2,41 h | 3,17 h | in crescita |
| Verde → unione (mediana) | 2,50 h | 0,26 h | 0,02 h | quasi zero |

**Le run fallite.** Il calo di Codex coincide con la macchina, che chiede
`scripts/controlla.sh --tidy` prima di ogni pubblicazione, in un ambiente con
gli strumenti della CI, e che avvia Codex con impegno alto. Quale delle due cose
conti di più la misura non lo dice. Vanno nella stessa direzione le run
annullate, da 40 a 10: si pubblica meno spesso.

**Le revisioni.** Per la prima volta Claude ha più giri di Codex. I suoi
pacchetti sono più grandi (797 e 899 righe contro 542), e il revisore, Codex,
con la macchina lavora sempre con impegno alto. Le due cause non si separano.

**La misura dei pacchetti.** I pacchetti sono quasi raddoppiati senza più run
fallite né correzioni del programma dopo l'unione. È codice di decodifica, con
una fonte per ogni campo e un gemello che lo verifica: non dice che 600 righe
siano poche anche altrove.

**Verde → unione.** La mediana quasi zero non vuol dire che non si aspetti il
merge. Il comando del merge aggiorna la pull request con `main`, riaspetta la CI
e unisce appena è verde: l'attesa cade prima dell'ultimo verde, dentro «apertura
→ ultimo verde». Quanto valga lo dicono le 72 ore ferme con una pull request
pronta (sezione 6) e la #1329, `pronta` e ferma per 21 ore
([DECISIONI.md](../../DECISIONI.md), 2026-12-29).

## 4. Pacchetto per pacchetto: previsto e successo

«Previsti» sono le colonne del piano, sezione 6; «Dichiarato» viene dalla pull
request principale; «Primo avvio» è l'impegno del commento di avvio
dell'esecutore («—» se l'avvio non lo scrive). Ogni «Correzione della scheda» è
una pull request della sezione 1.

| Pacchetto | Diff. | Agente | Previsti (fascia, impegno) | Dichiarato (modello, impegno) | Primo avvio | Righe di codice | Run fallite | Giri di revisione | Fermate | Correzione della scheda | Ore presa→unione | Fermo (h) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| PT1 | impegnativa | codex | forte, alto | Codex astra, alto | — | 0 | 0 | 2 | 1 | — | 70,8 | 21,8 |
| PT2 | media | codex | medio, medio | Codex sol, alto | — | 72 | 0 | 1 | 0 | — | 30,1 | 0,1 |
| PT3 | media | claude | medio, alto | Opus 5.5, alto | alto | 275 | 0 | 1 | 0 | — | 191,3 | 0 |
| PT4 | impegnativa | claude | forte, alto | Opus 5.6, alto | alto | 1636 | 0 | 3 | 0 | — | 9,8 | 0 |
| PT5 | media | codex | medio, medio | Codex sol, alto | — | 37 | 0 | 1 | 0 | — | 10,5 | 0,1 |
| PT6 | media | codex | medio, alto | Codex sol, alto | — | 1037 | 0 | 1 | 0 | — | 41,0 | 38,1 |
| PT7 | media | claude | medio, alto | Opus 5.5, alto | alto | 1022 | 0 | 3 | 0 | — | 260,8 | 0 |
| PT8 | media | claude | medio, alto | Opus 5.6, alto | alto | 999 | 0 | 3 | 0 | — | 4,0 | 0 |
| PT9 | impegnativa | claude | forte, alto | Opus 5.5 + 5.6, alto | alto | 2452 | 1 | 2 | 0 | — | 190,4 | 0 |
| PT10 | impegnativa | claude | forte, alto | Opus 5.6, alto | alto | 2004 | 1 | 3 | 0 | #1280 | 6,5 | 0 |
| PT11 | media | claude | medio, medio | Opus 5.6, medio | medio | 1118 | 0 | 3 | 0 | — | 4,9 | 0 |
| PT12 | media | codex | medio, medio | GPT-6.2 sol, alto | alto | 545 | 0 | 2 | 0 | #1294 | 5,1 | 0 |
| PT13 | media | claude | medio, medio | Opus 5.6, medio | medio | 797 | 0 | 3 | 1 | #1302 | 10,5 | 4,9 |
| PT14 | media | claude | medio, medio | Opus 5.6, medio | medio | 786 | 0 | 4 | 0 | — | 16,8 | 0 |
| PT15 | media | codex | medio, medio | GPT-6.2 sol, alto | alto | 659 | 0 | 2 | 0 | #1297 | 6,5 | 0 |
| PT16 | media | claude | medio, medio | Opus 5.6, medio | medio | 819 | 0 | 2 | 0 | — | 8,3 | 0 |
| PT17 | media | codex | medio, medio | GPT-6.2 sol, alto | alto | 560 | 0 | 2 | 2 | — | 17,5 | 14,4 |
| PT18 | media | claude | medio, medio | Opus 5.6, medio | medio | 418 | 0 | 3 | 0 | — | 20,4 | 0 |
| PT19 | media | codex | medio, medio | GPT-6.2 sol, alto | alto | 401 | 0 | 2 | 0 | — | 5,9 | 0 |
| PT20 | media | claude | medio, medio | Opus 5.6, medio | medio | 1076 | 1 | 3 | 0 | #1303 | 19,9 | 9,7 |
| PT21 | media | codex | medio, medio | GPT-6.2 sol, alto | alto | 370 | 1 | 1 | 0 | — | 8,7 | 0 |
| PT22 | media | codex | medio, medio | GPT-6.2 sol, alto | alto | 510 | 0 | 3 | 0 | — | 18,6 | 0 |
| PT23 | media | codex | medio, medio | GPT-6.2 sol, alto | alto | 538 | 2 | 3 | 0 | — | 28,8 | 0 |
| PT24 | media | claude | medio, alto | Opus 5.6, alto | alto | 799 | 0 | 5 | 1 | — | 18,4 | 0 |
| PT25 | media | codex | medio, medio | GPT-6.2 sol, alto | alto | 682 | 0 | 2 | 0 | — | 5,4 | 2,4 |
| PT26 | media | codex | medio, medio | GPT-6.2 sol, alto | alto | 618 | 0 | 2 | 0 | — | 5,9 | 0,2 |
| PT27 | media | claude | medio, medio | Opus 5.6, alto | medio | 107 | 0 | 1 | 1 | — | 3,1 | 2,2 |
| PT28 | media | claude | medio, medio | Opus 5.6, medio | medio | 895 | 1 | 4 | 1 | — | 7,4 | 0 |
| PT29 | facile | codex | leggero, basso | GPT-6.2 sol, medio | medio | 53 | 0 | 1 | 0 | — | 1,0 | 0 |
| PT30 | media | claude | medio, medio | Opus 5.6, alto | medio | 26 | 0 | 2 | 2 | — | 13,2 | 11,1 |
| PT31 | facile | codex | leggero, basso | GPT-6.2 sol, medio | medio | 0 | 0 | 2 | 0 | — | 0,1 | 0 |
| PT33 | facile | claude | leggero, basso | Opus 5.5, medio | medio | 22 | 0 | 2 | 0 | — | 63,0 | 0 |
| PT34 | facile | codex | leggero, medio | GPT-6.2 sol, alto | alto | 18 | 0 | 1 | 1 | — | 21,1 | 16,9 |

**Impegno previsto e usato.**

- **Codex** ha lavorato con impegno alto in tutti i 12 medi; il piano lo
  chiedeva solo per PT6. I tre facili sono saliti di un gradino (PT29 e PT31 da
  basso a medio, PT34 da medio ad alto).
- **Claude** ha cominciato ogni medio con l'impegno del piano. Correzioni e
  riprese la macchina le avvia sempre con impegno alto, per questo PT27 e PT30
  dichiarano alto.
- **I riferimenti** leggeri, previsti con impegno medio, sono stati scritti
  tutti con impegno alto, da tutti e due gli agenti.

Il confronto fra Codex «medio» e «alto» quindi non si può fare: nella 0.8.3 non
c'è un medio di Codex con impegno medio.

**Opus con impegno medio (gruppo B).** Nove pacchetti, il campione più grande
finora (0.8.1: 6; 0.8.2: 2), con 797 righe di mediana: 2 con una run fallita,
nessuna correzione dopo l'unione, 3 giri di revisione di mediana. PT11 e PT20
superano le 1000 righe senza fermate per il responsabile.

## 5. Le due domande della scheda

### 5.1 I pacchetti dei tipi hanno retto?

Sono i 14 pacchetti PT13–PT26: tutti medi, 6 di Claude e 8 di Codex. Tredici
hanno riferimenti leggeri; solo PT24 (`SPLINE`) li ha forti.

| Tipi | Pacchetti | Con ≥1 run fallita | Run fallite | Giri di revisione (med.; tot.) | Fermate (pacchetti) | Correzioni delle schede | Correzioni dei riferimenti | Correzioni del codice | Ore presa→unione (med.) | Fermi (h) | Righe di codice (med.; tot.) |
|---|---|---|---|---|---|---|---|---|---|---|---|
| PT13–PT26 | 14 | 3 | 4 | 2,5; 37 | 4 (3) | 3 | 4 (3) | 0 | 13,7 | 31,6 | 639; 9033 |

**Sì, hanno retto.** Nessuno è stato diviso, rifatto o corretto dopo l'unione, e
undici su quattordici non hanno mai avuto una CI rossa.

- **I riferimenti leggeri sono bastati**: 4 correzioni in 3 pacchetti su 14
  (RT13, RT14, RT17 due), una delle quali prevista. L'attesa viene dal gemello
  di AutoCAD, non da un calcolo di chi scrive: è la differenza dalle tappe di
  geometria.
- **Le fermate** sono in PT13 (una regola che nessun documento aveva), PT17 (due,
  su RT17) e PT24. PT17 è il solo in cui riferimenti leggeri sbagliati sono
  costati tempo: 14,4 ore di fermo.
- **PT24, l'unico con impegno alto e riferimenti forti, è costato più giri di
  tutti**, cinque. RT24 però non è mai stato corretto, e la fermata viene da una
  regola della 0.8.2, non dal calcolo.
- **Il costo vero è stato mettersi in fila.** Tutti aggiungono righe a
  `dwg_types.cpp` e ai `CMakeLists.txt`, e ogni unione metteva in conflitto le
  altre pull request aperte. La causa e i rimedi sono già in
  [DECISIONI.md](../../DECISIONI.md), 2026-12-29.

### 5.2 Quanto è costata la catena delle fondamenta?

PT6 → PT8 → PT9 → PT10. Nel piano PT8 e PT9 non sono in fila: partono tutti e
due da PT6 e si incontrano in PT10.

| Pacchetto | Diff. | Righe (di codice) | Run (fallite) | Giri di revisione | Fermate | Presa → unione | Ore |
|---|---|---|---|---|---|---|---|
| PT6 | media | 1503 (1037) | 4 (0) | 1 | 0 | 16/12 15:26 → 18/12 08:25 | 41,0 |
| PT8 | media | 1764 (999) | 3 (0) | 3 | 0 | 26/12 13:39 → 26/12 17:40 | 4,0 |
| PT9 | impegnativa | 3763 (2452) | 5 (1) | 2 | 0 | 18/12 15:26 → 26/12 13:51 | 190,4 |
| PT10 | impegnativa | 3934 (2004) | 5 (1) | 3 | 0 | 27/12 00:38 → 27/12 07:07 | 6,5 |
| **Insieme** | | 10 964 (6492) | 17 (2) | 9 | 0 | 16/12 15:26 → 27/12 07:07 | 255,7 |

- **In lavoro:** 6492 righe di codice, il 30 % della tappa in 4 pacchetti su 33;
  9 giri di revisione, 2 run fallite, uno smistamento (PT6, la dimensione di
  `SN`), nessuna fermata per il responsabile, una correzione della scheda
  (#1280, per RT10).
- **In tempo:** 256 ore, quasi tutte di attesa. Codex ha preso PT6 il 16
  dicembre, 23 ore dopo che era pronto, e di nuovo il 18 dopo uno smistamento
  chiuso in due minuti (38,1 ore di fermo). PT9 Claude l'ha scritto il 18 in 130
  minuti; la revisione è partita il 26, 187 ore dopo.
- **Con la macchina:** dalla ripresa (26/12 11:33) all'unione di PT10 passano 20
  ore, con dentro la fine di PT7, PT9 e PT3 e tutto PT8, PT4 e PT10.
- **PT8 non aspettava PT6 ma PT7**, il contenitore, unito il 26. L'ultimo
  prerequisito di PT10 è stato PT4 (le domande dei DWG): la testa della tappa
  era larga due catene, come diceva il piano, e la più lunga era l'altra
  (PT1 → PT3 → PT4 → PT10).
- **È valsa la spesa?** Dopo l'unione nessuna pull request ha corretto il codice
  di questi pacchetti, e i 14 tipi ci si sono appoggiati in 60 ore (dalla prima
  presa di PT13 all'unione di PT25).

## 6. Perdite di tempo

Uscita di `--perdite` ([DECISIONI.md](../../DECISIONI.md), 2026-12-12; #1197).

Periodo 15/12 16:20 – 30/12 12:41 UTC.

- **Qualcosa in moto** (agente, CI o sessione Claude): 22 % di 356 h
  - feriale giorno: 22 % di 123 h
  - feriale sera: 25 % di 55 h
  - notte: 14 % di 112 h
  - weekend giorno: 26 % di 46 h
  - weekend sera: 39 % di 20 h

**Ore ferme: 280**, per causa:

| Che cosa era in attesa | Ore |
|---|---|
| pacchetto avviabile non partito | 185 |
| pull request pronta da unire | 38 |
| pull request pronta da unire + pacchetto avviabile non partito | 19 |
| decisione aperta + pacchetto avviabile non partito | 11 |
| decisione aperta + pull request pronta da unire + pacchetto avviabile non partito | 9 |
| decisione aperta | 7 |
| decisione aperta + pull request pronta da unire | 6 |
| `ferma` | 4 |

**Le tre misure:**

1. **Ore con un pacchetto avviabile non partito:** 258.
2. **Percorso critico:** 5 issue, 198 ore fra «pronta a partire» e «partita»,
   tutte in un passo:
   - #1214 (PT33): attesa 0 h, chiusa il 18/12 07:43
   - #1220 (RT10), dopo #1214: attesa **197,9 h**, chiusa il 26/12 17:49
   - #1223 (RT30), dopo #1220: attesa 0 h, chiusa il 29/12 19:53
   - #1255 (PT30), dopo #1223: attesa 0 h, chiusa il 30/12 08:26
   - #1261 (PT31), dopo #1255: attesa 0 h, chiusa il 30/12 08:35
3. **Interventi del responsabile:** merge 88 (11 con `AAA-UNISCI`), decisioni 14
   (mediana 1,8 h, massimo 21,6 h, totale 73 h, di notte 32 h), avvii dalla chat
   0, `ferma` 24.

**Uso degli abbonamenti** (#1204): una lettura sola, il 26 dicembre (Claude 4 %,
Codex 1 %).

**Come leggerle.**

- **Il buco del 18–26 dicembre.** RT10 era pronto il 18 alle 07:43. È stato
  avviato due volte con la menzione (07:44 e 15:27), Codex non l'ha preso e la
  sentinella ha messo `ferma`; è partito il 26 alle 13:37 con la macchina.
  Intanto PT3, PT7 e PT9 aspettavano la revisione di Codex. Dall'ultimo
  passaggio (18/12 17:36) alla ripresa (26/12 11:33) sono 186 ore: **due terzi
  di tutte le ore ferme** e quasi tutta l'attesa del percorso critico.
- **Perché così a lungo.** In quei giorni si preparava la macchina: prove in
  `prova-orchestratore` (decisioni del 20 e 21 dicembre nella #1174), regole e
  codice il 25 (#1273, #1274), pilota dal 26. Che il responsabile abbia scelto
  di aspettarla lo suppongo dalle date: nessun documento lo dice.
- **Fuori dal buco** restano circa 170 ore, con qualcosa in moto per il 45 %
  (stima: 76 ore su 170).
- **`ferma`, 4 ore**, sono quelle di PT32, bloccato da un permesso della
  macchina dopo la fine della tappa.
- **I 14 episodi di `decisione`** non sono le 13 fermate della sezione 2.8: lo
  script conta il tempo con l'etichetta, qui si contano i motivi.
- **I due percorsi critici sono diversi.** Quello della sezione 2.6 segue le
  unioni delle pull request principali; questo le chiusure delle issue, e RT30
  risulta chiusa il 29 perché è stata riaperta per correggerla. L'attesa cade
  nello stesso buco.
- **La 0.8.2** aveva 148 ore ferme (#1197), 98 delle quali per la gemella. Lo
  script di allora contava in un altro modo: il confronto è indicativo.

## 7. Velocità della catena

I numeri della 0.8.1 e della 0.8.2 sono quelli della misura della 0.8.2, sezione
7. La quarta colonna isola il periodo della macchina, dal primo avvio (26/12
11:33) all'ultima unione (30/12 08:35).

| Che cosa | 0.8.1 | 0.8.2 | 0.8.3 | 0.8.3, con la macchina |
|---|---|---|---|---|
| Pull request principali unite (lavoro + riferimenti) | 56 (36 + 20) | 40 (26 + 14) | 53 (33 + 20) | 48 (28 + 20) |
| Prima issue → ultima unione | 135,4 h | 218,1 h | 352,3 h | 93,0 h |
| Prima presa in carico → ultima unione | 135,0 h | 216,3 h | 352,0 h | — |
| Ore per pull request principale | 2,42 | 5,45 | 6,65 | 1,94 |
| Pull request principali al giorno | 9,9 | 4,4 | 3,6 | 12,4 |
| Pacchetti di lavoro al giorno | 6,4 | 2,9 | 2,2 | 7,2 |
| Righe di codice delle pull request principali | 17 360 | 8 616 | 21 351 | 20 183 |
| Righe di codice al giorno | 3 080 | 950 | 1 450 | 5 210 |
| Percorso critico (dall'unione del primo nodo all'ultima unione) | 132 h, 6 nodi | 204,2 h, 8 nodi | 281,2 h, 11 nodi | — |
| Ultimo lavoro dei nodi dopo il primo | 82,2 h | 82,8 h | 246,7 h (55,4 senza PT3) | — |
| Fermi di tutti i pacchetti | 184,1 h | 133,1 h | 125,4 h | — |
| Attesa da pronto a presa, mediana | 0,1 h | 0,1 h | 0 h | — |

La quarta colonna è un po' generosa: PT3, PT7 e PT9 (3749 righe) erano già
scritti. Senza di loro restano 45 pull request e 16 434 righe, cioè 2,1 ore
l'una e 4 240 righe al giorno, ancora sopra la 0.8.1.

**Che cosa ne viene.** Presa intera, la 0.8.3 è la tappa più lenta delle tre; nel
periodo della macchina è la più veloce, con pacchetti più grandi e una CI più
lunga. Il guadagno sta soprattutto nell'attesa fra un passo e l'altro. I limiti
rimasti in quel periodo sono i conflitti fra pacchetti che toccano gli stessi
elenchi, la durata della CI e le poche issue libere insieme: alle prime due cose
rispondono le decisioni del 29 dicembre, alla terza le linee.

**Che cosa le cifre non dicono:**

- quanto del calo delle run fallite venga dalla pre-verifica e quanto
  dall'impegno alto di Codex;
- se Codex con l'impegno medio del piano sarebbe bastato;
- quanto costano questi impegni in quota: c'è una lettura sola;
- se il codice regge nell'uso: la prova manuale non è fatta.

## 8. Dati grezzi e comando

### 8.1 Per pacchetto

| Codice | Issue | Tipo | Diff. | Previsti (agente, fascia, impegno) | Autore | Modello dichiarato | Impegno (fonte) | PR | Commit | File | Righe | Righe di codice | Run | Fallite | Annullate | Giri | Ore PR | Ore presa→unione | Correzioni riferimenti | Correzioni codice | Altre PR |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0.8.3-PT1 | #1211 | pacchetto | impegnativa | codex, forte, alto | codex | Codex astra | alto (pull request) | #1268 | 2 | 14 | 426 | 0 | 2 | 0 | 0 | 0 | 48,9 | 70,8 | — | — | — |
| 0.8.3-PT2 | #1212 | pacchetto | media | codex, medio, medio | codex | Codex sol | non dichiarato | #1264 | 4 | 4 | 276 | 72 | 4 | 0 | 2 | 0 | 29,9 | 30,1 | — | #1280 | — |
| 0.8.3-PT5 | #1213 | pacchetto | media | codex, medio, medio | codex | Codex sol | alto (pull request) | #1265 | 1 | 7 | 270 | 37 | 1 | 0 | 0 | 0 | 10,3 | 10,5 | — | — | — |
| 0.8.3-PT33 | #1214 | pacchetto | facile | claude, leggero, basso | claude | Claude Opus 5.5 + Claude Opus | medio (pull request) | #1266 | 3 | 5 | 163 | 22 | 3 | 0 | 0 | 0 | 62,8 | 63,0 | — | — | — |
| 0.8.3-PT6 | #1215 | pacchetto | media | codex, medio, alto | codex | Codex sol | alto (pull request) | #1269 | 4 | 8 | 1503 | 1037 | 4 | 0 | 2 | 0 | 2,7 | 41,0 | — | — | — |
| 0.8.3-PT7 | #1216 | pacchetto | media | claude, medio, alto | claude | Claude Opus 5.5 + Claude Opus | alto (pull request) | #1267 | 6 | 11 | 1908 | 1022 | 5 | 0 | 1 | 0 | 260,2 | 260,8 | — | — | — |
| 0.8.3-PT3 | #1217 | pacchetto | media | claude, medio, alto | claude | Claude Opus 5.5 + Claude Opus | alto (pull request) | #1270 | 4 | 25 | 685 | 275 | 3 | 0 | 0 | 0 | 191,1 | 191,3 | — | — | — |
| 0.8.3-PT8 | #1218 | pacchetto | media | claude, medio, alto | claude | Claude Opus 5.6 | alto (pull request) | #1277 | 5 | 9 | 1764 | 999 | 3 | 0 | 0 | 0 | 3,3 | 4,0 | — | — | — |
| 0.8.3-PT9 | #1219 | pacchetto | impegnativa | claude, forte, alto | claude | Claude Opus 5.5 + Claude Opus 5.6 | alto (pull request) | #1271 | 5 | 8 | 3763 | 2452 | 5 | 1 | 1 | 1 | 190,0 | 190,4 | — | — | — |
| 0.8.3-RT10 | #1220 | riferimenti | media | codex, leggero, medio | codex | GPT-6.2 sol | alto (pull request) | #1276 | 2 | 5 | 1484 | 0 | 2 | 1 | 0 | 1 | 4,1 | 4,2 | — | — | — |
| 0.8.3-PT4 | #1221 | pacchetto | impegnativa | claude, forte, alto | claude | Claude Opus 5.6 | alto (pull request) | #1278 | 4 | 15 | 3017 | 1636 | 4 | 0 | 0 | 0 | 8,9 | 9,8 | — | — | — |
| 0.8.3-PT10 | #1222 | pacchetto | impegnativa | claude, forte, alto | claude | Claude Opus 5.6 | alto (pull request) | #1290 | 6 | 30 | 3934 | 2004 | 5 | 1 | 0 | 1 | 5,3 | 6,5 | — | — | — |
| 0.8.3-RT30 | #1223 | riferimenti | media | codex, medio, medio | codex | GPT-6.2 sol | alto (pull request) | #1282 | 2 | 35 | 566 | 0 | 2 | 0 | 1 | 0 | 9,1 | 9,3 | #1293, #1298, #1304, #1349 | — | — |
| 0.8.3-PT11 | #1224 | pacchetto | media | claude, medio, medio | claude | Claude Opus 5.6 | medio (pull request) | #1300 | 3 | 13 | 1909 | 1118 | 3 | 0 | 0 | 0 | 4 | 4,9 | — | — | — |
| 0.8.3-RT13 | #1225 | riferimenti | media | codex, leggero, medio | codex | GPT-6.2 sol | alto (pull request) | #1283 | 2 | 2 | 54 | 0 | 2 | 0 | 0 | 0 | 7,0 | 7,1 | #1305 | — | — |
| 0.8.3-PT13 | #1226 | pacchetto | media | claude, medio, medio | claude | Claude Opus 5.6 | medio (pull request) | #1311 | 5 | 9 | 1501 | 797 | 3 | 0 | 0 | 0 | 5 | 10,5 | — | — | #1302 (documenti) |
| 0.8.3-RT20 | #1227 | riferimenti | media | codex, leggero, medio | codex | GPT-6.2 sol | alto (pull request) | #1286 | 2 | 5 | 62 | 0 | 2 | 0 | 0 | 0 | 5,6 | 5,7 | — | — | — |
| 0.8.3-PT20 | #1228 | pacchetto | media | claude, medio, medio | claude | Claude Opus 5.6 | medio (pull request) | #1322 | 7 | 19 | 1797 | 1076 | 5 | 1 | 0 | 1 | 9,8 | 19,9 | — | — | #1303 (documenti) |
| 0.8.3-RT14 | #1229 | riferimenti | media | codex, leggero, medio | codex | GPT-6.2 sol | alto (pull request) | #1287 | 2 | 5 | 73 | 0 | 2 | 0 | 0 | 0 | 6,3 | 6,4 | #1319 | — | — |
| 0.8.3-PT14 | #1230 | pacchetto | media | claude, medio, medio | claude | Claude Opus 5.6 | medio (pull request) | #1324 | 4 | 15 | 1694 | 786 | 4 | 0 | 0 | 0 | 15,8 | 16,8 | — | — | — |
| 0.8.3-RT21 | #1231 | riferimenti | media | claude, leggero, medio | claude | Claude Opus 5.6 | alto (pull request) | #1289 | 1 | 3 | 52 | 0 | 1 | 0 | 0 | 0 | 3,3 | 3,4 | — | — | — |
| 0.8.3-PT21 | #1232 | pacchetto | media | codex, medio, medio | codex | GPT-6.2 sol | alto (pull request) | #1325 | 3 | 7 | 505 | 370 | 3 | 1 | 0 | 1 | 8,3 | 8,7 | — | — | — |
| 0.8.3-RT22 | #1233 | riferimenti | media | claude, leggero, medio | claude | Claude Opus 5.6 | alto (pull request) | #1288 | 1 | 3 | 51 | 0 | 1 | 0 | 0 | 0 | 3,3 | 3,4 | — | — | — |
| 0.8.3-PT22 | #1234 | pacchetto | media | codex, medio, medio | codex | GPT-6.2 sol | alto (pull request) | #1326 | 3 | 11 | 917 | 510 | 3 | 0 | 0 | 0 | 18,2 | 18,6 | — | — | — |
| 0.8.3-RT23 | #1235 | riferimenti | media | claude, leggero, medio | claude | Claude Opus 5.6 | alto (pull request) | #1291 | 1 | 4 | 125 | 0 | 1 | 0 | 0 | 0 | 2,1 | 2,2 | — | — | — |
| 0.8.3-PT23 | #1236 | pacchetto | media | codex, medio, medio | codex | GPT-6.2 sol | alto (pull request) | #1329 | 6 | 11 | 766 | 538 | 5 | 2 | 0 | 2 | 27,7 | 28,8 | — | — | — |
| 0.8.3-RT12 | #1237 | riferimenti | media | claude, leggero, medio | claude | Claude Opus 5.6 | alto (pull request) | #1292 | 1 | 2 | 44 | 0 | 1 | 0 | 0 | 0 | 2,2 | 2,4 | — | — | — |
| 0.8.3-PT12 | #1238 | pacchetto | media | codex, medio, medio | codex | GPT-6.2 sol | alto (pull request) | #1338 | 3 | 10 | 756 | 545 | 3 | 0 | 0 | 0 | 4,2 | 5,1 | — | — | — |
| 0.8.3-RT15 | #1239 | riferimenti | media | claude, leggero, medio | claude | Claude Opus 5.6 | alto (pull request) | #1301 | 1 | 9 | 235 | 0 | 1 | 0 | 0 | 0 | 2,5 | 5,2 | — | — | — |
| 0.8.3-PT15 | #1240 | pacchetto | media | codex, medio, medio | codex | GPT-6.2 sol | alto (pull request) | #1332 | 4 | 13 | 1171 | 659 | 3 | 0 | 0 | 0 | 5,0 | 6,5 | — | — | — |
| 0.8.3-RT16 | #1241 | riferimenti | media | codex, leggero, medio | codex | GPT-6.2 sol | alto (pull request) | #1296 | 2 | 3 | 54 | 0 | 2 | 0 | 0 | 0 | 2,4 | 2,4 | — | — | — |
| 0.8.3-PT16 | #1242 | pacchetto | media | claude, medio, medio | claude | Claude Opus 5.6 | medio (pull request) | #1331 | 5 | 17 | 1536 | 819 | 3 | 0 | 0 | 0 | 6,9 | 8,3 | — | — | — |
| 0.8.3-RT18 | #1243 | riferimenti | media | codex, leggero, medio | codex | GPT-6.2 sol | alto (pull request) | #1299 | 2 | 4 | 31 | 0 | 2 | 0 | 0 | 0 | 4,9 | 5,0 | — | — | — |
| 0.8.3-PT18 | #1244 | pacchetto | media | claude, medio, medio | claude | Claude Opus 5.6 | medio (pull request) | #1330 | 5 | 7 | 987 | 418 | 4 | 0 | 0 | 0 | 19,8 | 20,4 | — | — | — |
| 0.8.3-RT19 | #1245 | riferimenti | media | claude, leggero, medio | claude | Claude Opus 5.6 | alto (pull request) | #1310 | 2 | 5 | 101 | 0 | 2 | 0 | 0 | 0 | 2,5 | 2,6 | — | — | — |
| 0.8.3-PT19 | #1246 | pacchetto | media | codex, medio, medio | codex | GPT-6.2 sol | alto (pull request) | #1334 | 3 | 8 | 561 | 401 | 3 | 0 | 0 | 0 | 5,6 | 5,9 | — | — | — |
| 0.8.3-RT24 | #1247 | riferimenti | media | codex, forte, alto | codex | GPT-6.2 sol | alto (pull request) | #1309 | 1 | 2 | 36 | 0 | 1 | 0 | 0 | 0 | 1,8 | 1,9 | — | — | — |
| 0.8.3-PT24 | #1248 | pacchetto | media | claude, medio, alto | claude | Claude Opus 5.6 | alto (pull request) | #1336 | 8 | 24 | 2133 | 799 | 5 | 0 | 0 | 0 | 17,6 | 18,4 | — | — | — |
| 0.8.3-RT25 | #1249 | riferimenti | media | claude, leggero, medio | claude | Claude Opus 5.6 | alto (pull request) | #1312 | 1 | 2 | 32 | 0 | 1 | 0 | 0 | 0 | 1,1 | 1,2 | — | — | — |
| 0.8.3-PT25 | #1250 | pacchetto | media | codex, medio, medio | codex | GPT-6.2 sol | alto (pull request) | #1346 | 3 | 12 | 1007 | 682 | 3 | 0 | 1 | 0 | 2,1 | 5,4 | — | — | — |
| 0.8.3-RT26 | #1251 | riferimenti | media | claude, leggero, medio | claude | Claude Opus 5.6 | alto (pull request) | #1313 | 1 | 4 | 76 | 0 | 1 | 0 | 0 | 0 | 1,1 | 1,2 | — | — | — |
| 0.8.3-PT26 | #1252 | pacchetto | media | codex, medio, medio | codex | GPT-6.2 sol | alto (pull request) | #1337 | 7 | 11 | 992 | 618 | 3 | 0 | 0 | 0 | 4,2 | 5,9 | — | — | — |
| 0.8.3-RT17 | #1253 | riferimenti | media | claude, leggero, medio | claude | Claude Opus 5.6 | alto (pull request) | #1315 | 1 | 6 | 164 | 0 | 1 | 0 | 0 | 0 | 2,9 | 3,0 | #1339, #1341 | — | — |
| 0.8.3-PT17 | #1254 | pacchetto | media | codex, medio, medio | codex | GPT-6.2 sol | alto (pull request) | #1342 | 5 | 20 | 926 | 560 | 2 | 0 | 0 | 0 | 2,1 | 17,5 | — | — | — |
| 0.8.3-PT30 | #1255 | pacchetto | media | claude, medio, medio | claude | Claude Opus 5.6 | alto (pull request) | #1356 | 7 | 10 | 418 | 26 | 2 | 0 | 1 | 0 | 1,8 | 13,2 | — | — | — |
| 0.8.3-RT27 | #1256 | riferimenti | media | codex, leggero, medio | codex | GPT-6.2 sol | alto (pull request) | #1335 | 3 | 8 | 626 | 0 | 3 | 1 | 0 | 1 | 6,1 | 6,7 | #1352 | — | — |
| 0.8.3-PT27 | #1257 | pacchetto | media | claude, medio, medio | claude | Claude Opus 5.6 | alto (pull request) | #1354 | 3 | 4 | 391 | 107 | 1 | 0 | 0 | 0 | 0,6 | 3,1 | — | — | — |
| 0.8.3-RT28 | #1258 | riferimenti | media | codex, leggero, medio | codex | GPT-6.2 sol | alto (pull request) | #1314 | 2 | 4 | 294 | 0 | 2 | 1 | 0 | 1 | 3,0 | 3,0 | — | — | — |
| 0.8.3-PT28 | #1259 | pacchetto | media | claude, medio, medio | claude | Claude Opus 5.6 | medio (pull request) | #1344 | 5 | 17 | 2096 | 895 | 5 | 1 | 0 | 1 | 6,7 | 7,4 | — | — | — |
| 0.8.3-PT29 | #1260 | pacchetto | facile | codex, leggero, basso | codex | GPT-6.2 sol | medio (pull request) | #1355 | 1 | 7 | 154 | 53 | 1 | 0 | 0 | 0 | 0,5 | 1,0 | — | — | — |
| 0.8.3-PT31 | #1261 | pacchetto | facile | codex, leggero, basso | codex | GPT-6.2 sol | medio (pull request) | #1358 | 2 | 3 | 88 | 0 | 2 | 0 | 0 | 0 | 0,1 | 0,1 | — | — | — |
| 0.8.3-PT32 | #1262 | pacchetto | media | claude, medio, medio | ? | non dichiarato | non dichiarato | — | — | — | — | — | — | — | — | — | — | — | — | — | — |
| 0.8.3-RT34 | #1306 | riferimenti | facile | claude, leggero, medio | claude | Claude Opus 5.6 | alto (pull request) | #1321 | 3 | 6 | 397 | 0 | 3 | 0 | 1 | 0 | 2,8 | 2,8 | #1328 | — | — |
| 0.8.3-PT34 | #1307 | pacchetto | facile | codex, leggero, medio | codex | GPT-6.2 sol | alto (pull request) | #1333 | 1 | 3 | 84 | 18 | 1 | 0 | 0 | 0 | 3,9 | 21,1 | — | — | — |

Issue senza pull request principale unita: 0.8.3-PT32 (aperta).

### 8.2 Comando

Dalla radice del repository, con lo script di questa pull request:

```sh
python3 scripts/misura_pacchetti.py --tappe 0.8.3 --dati misura-0.8.3 --scarica --perdite \
    --periodo 2026-12-15T16:20:45 2026-12-30T12:41:00
```

Dai dati già scaricati, senza rete:

```sh
python3 scripts/misura_pacchetti.py --tappe 0.8.3 --dati misura-0.8.3 --perdite \
    --periodo 2026-12-15T16:20:45 2026-12-30T12:41:00
```

`--periodo` fissa solo la finestra delle perdite di tempo (sezione 6), con gli
estremi in UTC: la creazione della prima issue (#1211) e l'ora della lettura.
Senza, finché PT32 è aperta, lo script finisce all'ora in cui lo si lancia e le
ore della sezione 6 cambiano. **Le tabelle dei pacchetti (sezioni 2 e 8.1) non
dipendono da `--periodo` ma dallo scarico usato.** La cartella non è nel
repository, e gli eventi delle issue dopo un po' non si scaricano più.

Nessuna correzione a mano dei dati. Uno scarico fatto dopo l'apertura della
#1359, la pull request di questa misura, conta anche lei:

- **con la #1359 ancora aperta** cambiano due punti: nella sezione 2.5 i
  tentativi non uniti (1 invece di 0) e le run verdi, con la loro mediana; nella
  tabella 8.1 la riga di PT32, che in «Altre PR» ha «#1359 (non unita)» invece di
  «—». Le altre tabelle dello script e la sezione 6 restano uguali. L'ho
  verificato sui dati riscaricati dopo la prima revisione; togliendo la #1359 da
  `pulls.json` si riottengono anche quei due punti;
- **con la #1359 unita** PT32 diventa un pacchetto di lavoro come gli altri, e
  cambiano le tabelle delle sezioni 2 e 8.1 che contano i pacchetti di lavoro.
  Nella sezione 6 il percorso critico, che `--periodo` non limita, prende un
  passo in più quando si chiude la #1262.

Fermate, smistamenti e giri di revisione si ricontano dai commenti delle issue
con l'etichetta `tappa-0.8.3` e delle pull request dalla #1264 alla #1358, con le
regole della sezione 1.
