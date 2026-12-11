# Misura dei pacchetti della 0.8.2 (#442)

- **Pacchetto:** [0.8.2-PT30](PT30-misura-pacchetti.md), issue #1124
- **Autore:** Claude (Claude Code), modello Claude Opus 5.5, impegno medio
- **Data:** 2026-12-11
- **Dati:** API REST di GitHub, lette dallo script il 2026-12-11 alle 20:31
  UTC, e `main` al commit `f7efe7a2c45c627c0cb7aaa5f4df6dc0523c1ced`
  (solid-space al commit fissato `0ee1931f5c6aa12fd5e1bc28fcee9fe4fabff849`),
  dopo l'unione di PT29 (#1199), l'ultima della tappa
- **Stato:** misura per il responsabile. **Nessuna proposta nuova**: la
  proposta di decisione definitiva sulla #442 della
  [misura della 0.8](../0.8/misura-pacchetti.md), sezione 6, resta in sospeso
  come l'ha lasciata il responsabile; qui ci sono solo le cifre della 0.8.2 e
  dove confermano o smentiscono quella proposta (sezione 6).

È la quarta misura con lo stesso script, dopo quelle della
[0.7.5](../0.7.5/misura-pacchetti.md), della [0.8](../0.8/misura-pacchetti.md)
e della [0.8.1](../0.8.1/misura-pacchetti.md): stesso script, stesso metodo,
stesse tabelle. I numeri delle sezioni 2 e 8 vengono da
`scripts/misura_pacchetti.py`, con le due correzioni a mano della sezione 1;
quelli della sezione 2.8 da un conteggio sui commenti con le regole della
misura della 0.8, sezione 1. Dove il testo stima, lo dice.

## In breve

Lo script trova 40 pull request principali unite: 26 pacchetti di lavoro (23
medi, due impegnativi, cioè le revisioni delle interfacce PT1 e PT11, uno
facile) e 14 pacchetti di riferimenti. Cinque cose:

1. **Le fermate restano poche.** 15 commenti «Serve una decisione del
   responsabile» (13 nei pacchetti di lavoro), contro 20 (16) della 0.8.1 e 64
   (55) della 0.8; 4 correzioni delle schede durante il lavoro, contro 5 e 21.
   I fermi di tutti i pacchetti sono 133 ore (0.8.1: 184; 0.8: 258). Le
   fermate vengono ancora soprattutto da casi di riferimento che sembravano
   sbagliati (9 su 15), e due da bisogni verso solid-space (sezione 3).
2. **Nessuna correzione del codice dopo l'unione**, come in tutte le misure
   precedenti. Le due che lo script trova (#1136 per PT3, #1160 per PT10) sono
   errori di attribuzione, corretti a mano (sezione 1).
3. **I medi di Claude quasi senza giri di CI.** Uno su dodici ha avuto una run
   fallita (8 %; 0.8.1: 25 %), con impegno alto in dieci e medio in due, come
   il piano. I medi di Codex l'hanno avuta in 8 su 11 (73 %; 0.8.1: 61 %).
   Ma 11 delle 13 fermate dei pacchetti di lavoro stanno nei pacchetti di
   Claude scritti dopo il contratto, sei su casi dei riferimenti in fascia
   forte di Codex.
4. **Il piano in due tempi.** I pacchetti scritti prima del contratto della
   gemella (PT2–PT10) hanno avuto più giri di CI (5 su 9) e quasi nessuna
   fermata (2, in PT8); quelli scritti dopo (PT12–PT24) meno giri (4 su 13) e
   quasi tutte le fermate (11, in 7 pacchetti) e tutti i fermi dei medi.
   Ma i due gruppi hanno autori diversi (prima 7 su 9 di Codex, dopo 10 su
   13 di Claude), e la misura non separa le due cause (sezione 5).
5. **La catena è più lenta per l'attesa della gemella, non per il lavoro.**
   218 ore dalla prima issue all'ultima unione per 40 pull request principali
   (0.8.1: 135 ore per 56). Il percorso critico dura 204 ore, ma l'ultimo
   lavoro dei nodi è 83 ore come nella 0.8.1; 98 ore sono l'attesa, fra PT7 e
   RT21, di PS12 di solid-space, che lo script non vede. Fra il verde e
   l'unione la mediana è scesa da 2,5 a 0,26 ore (sezione 7).

## 1. Metodo e limiti

Il metodo è quello della [misura della 0.8](../0.8/misura-pacchetti.md),
sezione 1, e della [0.8.1](../0.8.1/misura-pacchetti.md), con lo stesso
script e le stesse definizioni, **senza modifiche**:
`scripts/misura_pacchetti.py` legge già i codici a tre numeri (`0.8.2-PT30`),
l'etichetta `tappa-0.8.2` e il piano `docs/tappe/0.8.2-curve.md`. L'impegno è
quello scritto nella pull request, o «non noto» / «non dichiarato»; quello dei
commenti di avvio (`[impegno: …]`) compare solo nella tabella della sezione 4,
contato a mano.

**Correzioni a mano.** Due, applicate ai dati prima del calcolo come nella
0.8.1, così **tutte le tabelle sono già corrette** e si rifanno con il comando
della sezione 8.2:

- **PT3:** la #1132 («test(verifica): riferimenti di BREAK per 0.8.2-PT3
  [0.8.2-RT3]») è la pull request dei riferimenti RT3, ma porta nel titolo
  anche il codice di PT3; lo script la prendeva come principale di PT3 (la
  prima unita con il codice nel titolo) e contava la principale vera, la
  #1136 («feat(cmd): add BREAK for basic curves [0.8.2-PT3]», `Closes
  #1087`), come «correzione del codice». Nella copia dei dati il titolo della
  #1132 perde `per 0.8.2-PT3`.
- **PT10:** la #1160 («fix(ci): AAA-UNISCI in coda, …») corregge la CI e
  cita nella descrizione il titolo della #1153 («… (0.8.2-PT10)») come
  esempio; senza codice nel titolo, lo script la contava come correzione del
  codice di PT10. Nella copia dei dati la citazione diventa «(…)».

Con le due correzioni nessuna «correzione del codice» resta: **nessuna pull
request ha corretto il codice di un pacchetto della 0.8.2 dopo la sua
unione**. L'ho controllato anche a mano sulle pull request dalla #1070 che lo
script non attribuisce: la misura e il rilascio della 0.8.1 (#1070, #1071), la
pausa e il piano (#1073–#1081, #1083, #1125), gli script e la CI (#1126,
#1142 per F13, #1158, #1160), le correzioni delle schede (#1144, #1170,
#1172, #1178), il sottomodulo (#1173). Nessuna tocca il codice di un
pacchetto dopo un'unione.

**Giri di revisione, fermate e correzioni delle schede (sezione 2.8).** Con le
regole della misura della 0.8, sezione 1, sui commenti delle pull request
principali e delle issue letti il 2026-12-11: tutti i commenti con «Giro di
revisione:», tutti i commenti che cominciano con «Serve una decisione del
responsabile» (tolti quelli della issue che rimandano alla pull request), e le
pull request unite durante la tappa che correggono la scheda di un pacchetto
già in lavoro, o i cui riferimenti sono in lavoro. Una sola aggiunta alla
regola, nello stesso senso: tolgo anche il commento della #1169 (PT13) che
rimanda alla issue («Serve una decisione del responsabile: vedi la issue
#1101»), che ripete la fermata scritta nella #1101 un secondo prima. Le
correzioni delle schede:

- PT4: #1144 (*DYnamic* al centro del cerchio);
- PT13 e PT18: #1170 (PT13 senza i tratti comuni fra due spline, test a
  PT18, da una fermata di PT13 su solid-space#466);
- PT18: #1172 (dipende da PS18, non dalla richiesta);
- PT19: #1178 (domande per le spline di `OFFSET`, dalla scelta del
  responsabile sulla #1109, con RT19 in lavoro).

Le #1128 e #1129 non contano: sono le pull request principali delle revisioni
PT1 e PT11, che applicano il loro verbale prima della presa dei pacchetti che
correggono. La #1173 sposta il sottomodulo e non una scheda.

**Limiti** (oltre a quelli delle misure precedenti, che valgono tutti):

- **La gemella non è nei dati.** Lo script conosce solo le dipendenze fra
  pacchetti di Tecnigrafo: l'attesa dei pacchetti PS di solid-space, che il
  piano mette nelle righe «Dipende da» di RT13–RT23 e PT12–PT23, finisce
  nell'«attesa da pronto a presa» o fra due nodi del percorso critico. Le
  date di chiusura dei pacchetti PS le ho lette a mano (sezione 7).
- **Prima e dopo il contratto hanno autori diversi.** Il piano dà a Codex 7
  dei 9 medi scritti prima del contratto e a Claude 10 dei 13 scritti dopo:
  la sezione 5 confronta i due tempi, ma non li separa dall'autore.
- **Claude solo con Opus dal 2026-12-05** ([DECISIONI.md](../../DECISIONI.md),
  2026-12-05): non cambia niente nelle tabelle, perché Claude ha dichiarato
  Opus 5.5 in tutti i pacchetti anche prima.
- **Impegno di Codex ancora poco noto.** 8 delle 14 pull request di lavoro di
  Codex scrivono «impegno non noto» o niente, 3 non dichiarano il modello; i
  commenti di avvio di Codex non portano `[impegno: …]` (i tre su PT1, PT4 e
  PT11 sono smistamenti chiesti a Claude).
- **Campioni piccoli.** Due medi di Claude con impegno medio, tre pacchetti
  che toccano `app/`.
- **Finestra corta.** I pacchetti sono stati uniti fra il 3 e l'11 dicembre,
  e la prova manuale della tappa (sezione 7 del piano) non è ancora fatta.

## 2. Dati

Uscita dello script sui dati corretti della sezione 1.

### 2.1 Tappa 0.8.2

Colonne come nella misura della 0.7.5, sezione 2.1.

| Tipo | Difficoltà | PR | Commit (med.) | Run CI (med.; tot.) | Run fallite (tot.) | Run annullate (tot.) | PR con ≥1 giro | Ore aperta→unita (med.) | Ore presa→unita (med.) | File (med.) | Righe (med.) | Righe di codice (med.) | Correzioni dei riferimenti (tot.) | Correzioni del codice (tot.) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| pacchetto | facile | 1 | 2 | 2; 2 | 0 | 0 | 0 | 0,2 | 0,3 | 2 | 161 | 0 | 0 | 0 |
| pacchetto | media | 23 | 4 | 3; 98 | 14 | 27 | 9 | 13,8 | 17,3 | 10 | 739 | 354 | 0 | 0 |
| pacchetto | impegnativa | 2 | 3 | 3; 6 | 0 | 0 | 0 | 8,4 | 12,9 | 12 | 272 | 0 | 0 | 0 |
| riferimenti | media | 14 | 3 | 3; 36 | 1 | 13 | 1 | 2,7 | 3,0 | 17,5 | 3898 | 0 | 11 | 0 |

### 2.2 Per difficoltà e autore, pacchetti di lavoro

| Pacchetti di lavoro | PR | Run fallite | PR con ≥1 giro | Quota con ≥1 giro | Run (med.) | Righe (med.) | Run fallite per 1000 righe |
|---|---|---|---|---|---|---|---|
| facile, codex | 1 | 0 | 0 | 0 % | 2 | 161 | 0 |
| media, claude | 12 | 1 | 1 | 8 % | 2 | 992 | 0,09 |
| media, codex | 11 | 13 | 8 | 73 % | 5 | 575 | 1,74 |
| impegnativa, codex | 2 | 0 | 0 | 0 % | 3 | 272 | 0 |

Pacchetti di lavoro che toccano `app/` o `tests/app/` (Qt): 3, con almeno un giro 1 (0.8.2-PT24).
Pacchetti di lavoro che non toccano `app/` o `tests/app/` (Qt): 23, con almeno un giro 8 (0.8.2-PT3, 0.8.2-PT4, 0.8.2-PT7, 0.8.2-PT8, 0.8.2-PT10, 0.8.2-PT21, 0.8.2-PT16, 0.8.2-PT22).
Spearman tra righe e run fallite prima del verde, pacchetti di lavoro tutti (26): 0,23; con le righe di codice: 0,31.
Spearman tra righe e run fallite prima del verde, pacchetti di lavoro medi (23): 0,12; con le righe di codice: 0,21.

### 2.3 Per fascia e impegno, previsti e dichiarati

Come nella misura della 0.8, sezione 2.3. «Claude Opus 5.5 + Claude Opus» è
lo stesso modello nominato due volte nella sezione «Uso dell'IA»; «GPT-5.6
sol + GPT-6 sol» sono due modelli di Codex nominati nella stessa pull request.

**Previsti dal piano**

| Difficoltà | Fascia prevista | Impegno previsto | PR | PR con ≥1 giro | Run fallite (tot.) | Righe (med.) | Correzioni del codice (tot.) |
|---|---|---|---|---|---|---|---|
| facile | leggero | basso | 1 | 0 | 0 | 161 | 0 |
| impegnativa | forte | alto | 2 | 0 | 0 | 272 | 0 |
| media | medio | alto | 10 | 1 | 1 | 1069 | 0 |
| media | medio | medio | 13 | 8 | 13 | 681 | 0 |

**Dichiarati**

| Autore | Modello dichiarato | Impegno | Fonte dell'impegno | PR | PR con ≥1 giro | Run fallite (tot.) | Righe (med.) | Correzioni del codice (tot.) |
|---|---|---|---|---|---|---|---|---|
| claude | Claude Opus 5.5 | alto | pull request | 5 | 1 | 1 | 1140 | 0 |
| claude | Claude Opus 5.5 | medio | pull request | 1 | 0 | 0 | 696 | 0 |
| claude | Claude Opus 5.5 + Claude Opus | alto | pull request | 5 | 0 | 0 | 998 | 0 |
| claude | Claude Opus 5.5 + Claude Opus | medio | pull request | 1 | 0 | 0 | 735 | 0 |
| codex | GPT-5.6 sol | basso | pull request | 1 | 0 | 0 | 161 | 0 |
| codex | GPT-5.6 sol | medio | pull request | 4 | 2 | 2 | 356 | 0 |
| codex | GPT-5.6 sol | non noto | non dichiarato | 3 | 2 | 5 | 1159 | 0 |
| codex | GPT-5.6 sol + GPT-6 sol | medio | pull request | 1 | 1 | 1 | 831 | 0 |
| codex | GPT-5.6 sol + GPT-6 sol | non noto | non dichiarato | 1 | 1 | 2 | 1221 | 0 |
| codex | GPT-6 | non noto | non dichiarato | 1 | 0 | 0 | 341 | 0 |
| codex | non dichiarato | non dichiarato | non dichiarato | 3 | 2 | 3 | 422 | 0 |

I pacchetti di Claude con impegno alto dichiarato sono 10, esattamente i dieci
medi previsti con impegno alto; quelli con impegno medio 2, esattamente PT12 e
PT23. Come nella 0.8.1, nessun pacchetto di Claude ha cambiato l'impegno
previsto dal piano.

### 2.4 Misura dei pacchetti (condizione 2)

Pacchetti di lavoro uniti: 26; con più di 15 file (test e documenti compresi): 4; con più di 600 righe di codice: 3; con meno di 150 righe di codice: 6; righe di codice, mediana 314.

Oltre le 600 righe di codice: PT4 (812), PT16 (867) e PT18 (926); due di loro
hanno avuto almeno una run fallita prima del verde (PT4 e PT16, entrambi di
Codex), contro 7 su 23 degli altri (30 %). Nessun pacchetto ha superato le 1000
righe di codice (0.8.1: 5).

### 2.5 Costi fissi

- Run verde, durata mediana: 25,3 minuti (107 run verdi delle pull request principali, di correzione e dei tentativi).
- Vita della pull request principale: apertura→ultimo verde 2,41 ore, verde→unione 0,26 ore (mediane su 40).
- Pull request principali unite: 40; correzioni dei riferimenti 11, del codice 0, di documenti 0; tentativi non uniti 0.
- Run delle pull request principali: 142, di cui 15 fallite e 40 annullate.

### 2.6 Tempi

«Fermo», «ultimo lavoro», «attesa» e percorso critico come nella misura della
0.7.5, sezione 2.6. Orari UTC. L'«ultima dipendenza unita» è solo di
Tecnigrafo: i pacchetti PS di solid-space non ci sono (sezione 1, «Limiti»).

| Pacchetto | Difficoltà | Ultima dipendenza unita | Prima presa | Ultima presa prima della PR | Unito | Fermo (h) | Ultimo lavoro (h) | Attesa da pronto a presa (h) |
|---|---|---|---|---|---|---|---|---|
| PT1 | impegnativa | — | 02/12 20:08 | 02/12 20:40 | 03/12 08:18 | 0,5 | 11,6 | 1,8 |
| PT2 | media | — | 02/12 20:09 | 02/12 20:09 | 03/12 08:18 | 0 | 12,2 | 1,8 |
| PT3 | media | RT3 03/12 09:48 | 03/12 10:00 | 03/12 10:00 | 04/12 11:43 | 0 | 25,7 | 0,2 |
| PT4 | media | RT4 03/12 12:21 | 03/12 12:25 | 03/12 12:25 | 04/12 18:08 | 0 | 29,7 | 0,1 |
| PT5 | media | PT1 03/12 08:18 | 03/12 08:20 | 03/12 08:20 | 03/12 09:49 | 0 | 1,5 | 0 |
| PT6 | media | PT5 03/12 09:49 | 03/12 09:50 | 03/12 09:50 | 03/12 12:18 | 0 | 2,5 | 0 |
| PT7 | media | PT5 03/12 09:49 | 03/12 09:56 | 03/12 09:56 | 04/12 10:43 | 0 | 24,8 | 0,1 |
| PT8 | media | RT8 05/12 07:34 | 05/12 07:39 | 05/12 07:39 | 06/12 15:00 | 0 | 31,4 | 0,1 |
| PT9 | media | PT6 03/12 12:18 | 03/12 12:21 | 03/12 12:21 | 04/12 05:38 | 0 | 17,3 | 0,1 |
| PT10 | media | RT10 05/12 08:06 | 05/12 08:09 | 05/12 08:09 | 05/12 13:11 | 0 | 5,0 | 0,1 |
| PT11 | impegnativa | — | 02/12 20:10 | 03/12 04:27 | 03/12 09:48 | 8,3 | 5,3 | 1,8 |
| PT12 | media | PT8 06/12 15:00 | 06/12 15:01 | 06/12 15:01 | 06/12 16:25 | 0 | 1,4 | 0 |
| PT13 | media | PT12 06/12 16:25 | 06/12 16:26 | 06/12 18:08 | 07/12 04:37 | 1,7 | 10,5 | 0 |
| PT14 | media | PT12 06/12 16:25 | 06/12 16:26 | 06/12 17:45 | 06/12 20:11 | 1,3 | 2,4 | 0 |
| PT21 | media | RT21 08/12 15:27 | 08/12 15:28 | 09/12 14:16 | 09/12 19:00 | 22,8 | 4,7 | 0 |
| PT15 | media | PT13 07/12 04:37 | 08/12 12:25 | 08/12 12:25 | 09/12 07:07 | 0 | 18,7 | 31,8 |
| PT18 | media | RT18 07/12 19:02 | 07/12 04:48 | 07/12 19:04 | 07/12 20:47 | 14,3 | 1,7 | -14,2 |
| PT19 | media | RT19 08/12 12:19 | 08/12 12:20 | 09/12 16:54 | 10/12 07:41 | 28,6 | 14,8 | 0 |
| PT16 | media | PT21 09/12 19:00 | 09/12 19:06 | 09/12 19:06 | 11/12 05:45 | 0 | 34,6 | 0,1 |
| PT17 | media | PT15 09/12 07:07 | 09/12 07:09 | 10/12 07:06 | 10/12 14:16 | 24,0 | 7,2 | 0 |
| PT20 | media | RT20 08/12 05:24 | 08/12 05:25 | 08/12 15:40 | 09/12 13:46 | 10,2 | 22,1 | 0 |
| PT22 | media | PT18 07/12 20:47 | 07/12 20:51 | 07/12 20:51 | 08/12 10:59 | 0 | 14,2 | 0,1 |
| PT23 | media | PT15 09/12 07:07 | 09/12 07:09 | 09/12 17:22 | 09/12 18:32 | 10,2 | 1,2 | 0 |
| PT24 | media | PT23 09/12 18:32 | 09/12 18:38 | 09/12 18:38 | 11/12 06:47 | 0 | 36,1 | 0,1 |
| PT28 | media | PT16 11/12 05:45 | 11/12 05:48 | 11/12 05:48 | 11/12 20:09 | 0 | 14,3 | 0,1 |
| PT29 | facile | PT28 11/12 20:09 | 11/12 20:12 | 11/12 20:12 | 11/12 20:28 | 0 | 0,3 | 0,1 |

Percorso critico realizzato: PT1 → PT5 → PT7 → RT21 → PT21 → PT16 → PT28 → PT29; dall'unione di PT1 all'ultima unione 204,2 ore, ultimo lavoro dei nodi dopo il primo 82,8 ore; fermi di tutti i pacchetti 133,1 ore; attesa da pronto a presa, mediana 0,1 ore su 26 pacchetti di lavoro; dalla prima issue all'ultima unione 218,1 ore.

Due righe da leggere con la gemella in mente:

- **PT15**, 31,8 ore di attesa da pronto a presa: dopo PT13 aspettava anche
  PS10 (chiuso il 06/12 alle 19:30) e PS12 (08/12 12:13), ed è stato preso il
  08/12 alle 12:25.
- **PT18**, attesa negativa (−14,2 ore): è stato preso il 07/12 alle 04:48,
  prima dell'unione di RT18 e prima della correzione #1172 che lo lega a PS18;
  il fermo di 14,3 ore viene da lì.

### 2.7 Riferimenti

Casi fini e ordinari contati con la regola della sezione 1 dell'analisi, su
tutte le cartelle di casi toccate da ciascun pacchetto, come sono oggi su
`main`.

| Riferimenti | Chi li ha scritti (modello dichiarato) | Domande (fini) | Script (fini) | Correzioni dei riferimenti | Righe |
|---|---|---|---|---|---|
| 0.8.2-RT3 | claude (Claude Opus 5.5 + Claude Opus) | 0 (0) | 5 (5) | #1140 | 4793 |
| 0.8.2-RT4 | claude (Claude Opus 5.5 + Claude Opus) | 0 (0) | 6 (6) | — | 6205 |
| 0.8.2-RT8 | claude (Claude Opus 5.5 + Claude Opus) | 190 (95) | 1 (1) | #1154, #1163 | 2528 |
| 0.8.2-RT10 | claude (Claude Opus 5.5 + Claude Opus) | 0 (0) | 7 (5) | — | 583 |
| 0.8.2-RT13 | codex (non dichiarato) | 51 (40) | 0 (0) | #1167 | 14993 |
| 0.8.2-RT14 | codex (GPT-5.6 sol) | 0 (0) | 4 (3) | #1157, #1166 | 244 |
| 0.8.2-RT21 | codex (GPT-6) | 34 (23) | 6 (6) | #1187 | 6000 |
| 0.8.2-RT18 | codex (GPT-6) | 24 (0) | 27 (27) | — | 19811 |
| 0.8.2-RT19 | codex (non dichiarato) | 19 (19) | 1 (1) | #1184, #1189 | 121 |
| 0.8.2-RT16 | claude (Claude Opus 5.5) | 0 (0) | 32 (32) | — | 19705 |
| 0.8.2-RT17 | codex (GPT-5.6 sol) | 9 (2) | 0 (0) | #1190 | 34 |
| 0.8.2-RT20 | codex (GPT-5.6 sol) | 53 (53) | 3 (3) | — | 3003 |
| 0.8.2-RT22 | claude (Claude Opus 5.5 + Claude Opus) | 0 (0) | 9 (9) | — | 10318 |
| 0.8.2-RT23 | codex (non dichiarato) | 57 (32) | 0 (0) | #1188 | 67 |

Per fascia prevista e autore:

| Fascia prevista | Autore | Pacchetti | Correzioni | Per pacchetto | 0.8.1 |
|---|---|---|---|---|---|
| forte | claude (Opus 5.5) | 2 | 0 | 0 | — |
| forte | codex (GPT-6, GPT-5.6 sol o non dichiarato) | 7 | 7 | 1,0 | 0,8 |
| leggero | claude (Opus 5.5) | 4 | 3 | 0,75 | 0,1 |
| leggero | codex (non dichiarato) | 1 | 1 | 1,0 | 1,2 |

Le tre correzioni dei riferimenti leggeri di Claude sono di RT3 (#1140, ARC
al posto di CIRCLE negli ingressi) e di RT8 (#1154, #1163, dopo le due
fermate di PT8). Come nella 0.8.1, i titoli dicono «correggi» senza la causa.

### 2.8 Giri di revisione, fermate e correzioni delle schede

Gruppi della sezione 4, con le regole della sezione 1. Tutti i pacchetti di
lavoro tranne PT29 (facile, documenti: tre giri di revisione, nessuna run
fallita, nessuna fermata).

| Gruppo | Pacchetti | Con ≥1 run fallita | Run fallite | Giri di revisione (med.; tot.) | Con ≥2 giri di revisione | Fermate per una decisione (pacchetti) | Correzioni delle schede | Correzioni del codice dopo l'unione | Ore presa→unione (med.) | Fermi (h) | Righe di codice (med.) |
|---|---|---|---|---|---|---|---|---|---|---|---|
| A. Medi di Claude con impegno alto previsto | 10 | 1 | 1 | 1; 13 | 3 | 10 (6) | 4 | 0 | 17,3 | 102,9 | 428 |
| B. Medi di Claude con impegno medio previsto | 2 | 0 | 0 | 1; 2 | 0 | 1 (1) | 0 | 0 | 6,4 | 10,2 | 308 |
| C. Medi di Codex | 11 | 8 | 13 | 3; 30 | 10 | 2 (1) | 1 | 0 | 24,8 | 0 | 295 |
| D. Revisioni delle interfacce (PT1, PT11) | 2 | 0 | 0 | 2,5; 5 | 2 | 0 (0) | 0 | 0 | 12,9 | 8,8 | 0 |

A: PT5, PT6, PT13, PT14, PT15, PT17, PT18, PT19, PT20, PT21. B: PT12, PT23.
C: PT2, PT3, PT4, PT7, PT8, PT9, PT10, PT16, PT22, PT24, PT28. Le correzioni
delle schede di A sono quattro per pacchetto (#1170 conta per PT13 e per
PT18), tre pull request.

Le altre due fermate sono nei riferimenti: RT18 (#1171, job macOS senza
runner) e RT20 (#1176, CI mai partita). Gli smistamenti («Smistamento di …»)
sono quattro: nelle issue di PT1, PT4 e PT11 e nella pull request di RT19; le
analisi di una CI rossa due (PT8, PT10).

Nella 0.8.1, per confronto: A 10 fermate in 8 pacchetti su 10, B 4 in 3 su 6,
C 2 in 2 su 18.

## 3. Confronto con la 0.8 e con la 0.8.1

Solo dove la differenza è grande, con la prudenza dell'analisi sui campioni
piccoli. Le colonne 0.8 e 0.8.1 sono quelle della misura della 0.8.1,
sezione 3.

| Che cosa | 0.8 | 0.8.1 | 0.8.2 | Giudizio |
|---|---|---|---|---|
| Pull request principali (lavoro + riferimenti) | 79 (49 + 30) | 56 (36 + 20) | 40 (26 + 14) | — |
| Fermi di tutti i pacchetti | 258 h | 184 h | 133 h | in calo |
| Fermate per una decisione (nei pacchetti di lavoro) | 64 (55) | 20 (16) | 15 (13) | come la 0.8.1 |
| Correzioni delle schede durante il lavoro | 21 | 5 | 4 | come la 0.8.1 |
| Durata della tappa (prima issue → ultima unione) | 178 h | 135 h | 218 h | più lunga con meno pull request: la gemella (sezione 7) |
| Medi con almeno un giro di CI | 65 % (26 su 40) | 44 % (15 su 34) | 39 % (9 su 23) | come la 0.8.1 |
| Medi di Claude / di Codex con almeno un giro | 57 % / 74 % | 25 % (4 su 16) / 61 % (11 su 18) | 8 % (1 su 12) / 73 % (8 su 11) | la distanza cresce (campioni piccoli) |
| Lavoro con almeno un giro, che tocca `app` / gli altri | 50 % / 61 % | 83 % (10 su 12) / 25 % (6 su 24) | 33 % (1 su 3) / 35 % (8 su 23) | `app` quasi assente: non si giudica |
| Spearman righe di codice / run fallite, medi | 0,00 | −0,09 | 0,21 | debole, come prima |
| Correzioni dei riferimenti per pacchetto di riferimenti | 0,94 (29 su 31) | 0,65 (13 su 20) | 0,79 (11 su 14) | come prima |
| Correzioni del codice dopo l'unione | 0 | 0 | 0 | uguale, su finestre corte |
| Durata mediana di una run verde | 16,2 min | 22,3 min | 25,3 min | la CI cresce con il codice |
| Apertura → ultimo verde, pull request principali (mediana) | 0,78 h | 1,98 h | 2,41 h | in crescita |
| Verde → unione, pull request principali (mediana) | 0,76 h | 2,50 h | 0,26 h | grande: un decimo della 0.8.1 |
| Medi con ≥2 giri di revisione, di Claude / di Codex | 6 su 18 / 16 su 19 | 7 su 16 / 16 su 18 | 3 su 12 / 10 su 11 | Claude meno, Codex uguale |

**Le fermate.** Ho letto le 15 fermate una per una:

- **9 casi di riferimento che sembravano sbagliati** a chi realizzava il
  pacchetto: PT8 due (RT8, di Claude, leggero), PT13 (RT13), PT14 (RT14),
  PT17 (RT17), PT19 due (RT19), PT21 (RT21), PT23 (RT23). Sei stanno sui
  riferimenti di Codex in fascia forte, uno su quelli leggeri di Codex (RT23),
  due su quelli leggeri di Claude (RT8);
- **2 bisogni verso solid-space**: PT13 (`intersect()` che non termina con due
  spline con un tratto in comune, poi solid-space#466 e PS18) e PT20
  (`fillet`);
- **1 buco della issue**: PT19, senza la riga «Sottomodulo di solid-space»
  che la scheda chiede;
- **3 CI estranee al lavoro**: PT19 (#1192) e RT18 (#1171), job macOS senza
  runner; RT20 (#1176), CI mai partita. Per il nucleo sono «motivi estranei»,
  ma con `decisione`, perché non sono né la CI da approvare né «main rosso».

Nessuna fermata è una [decisione] di revisione rimasta dopo lo smistamento.

**Le revisioni.** Come nella 0.8 e nella 0.8.1, i medi di Codex rivisti da
Claude hanno quasi sempre due o più giri (10 su 11), quelli di Claude rivisti
da Codex meno spesso (3 su 12). Il modello di chi scrive non si separa da
quello di chi rivede.

**`app`.** Nella 0.8.2 solo tre pacchetti toccano `app/` (PT24, PT28 e PT29
con il manuale), e uno ha avuto un giro: l'ipotesi di `app` della 0.8.1 non si
prova né si smentisce.

**Verde → unione.** La mediana scende da 2,5 a 0,26 ore. La 0.8.2 è la prima
tappa unita con l'etichetta `AAA-UNISCI` (decisa nella pausa dopo la 0.8.1,
#1074, e corretta a tappa aperta con la #1160), che unisce appena i
controlli sono verdi; la misura non dice quanto del calo venga da lì e quanto
da revisioni più rapide.

## 4. Pacchetto per pacchetto: previsto e successo

La scheda chiede, per ogni pacchetto, difficoltà, fascia e impegno previsti
contro quello che è successo. «Previsti» sono le colonne del piano, sezione 6;
«Dichiarato» la sezione «Uso dell'IA» della pull request principale;
«Impegno nell'avvio» i valori `[impegno: …]` dei commenti di avvio
dell'esecutore nella issue, in ordine (contati a mano; Codex non li scrive, e
gli smistamenti chiesti a Claude non contano). La colonna «Tempo» dice se la
scheda è stata scritta prima o dopo il contratto della gemella (piano, sezione
6). Le altre colonne come nella sezione 2.8; ore e fermo dallo script.

| Pacchetto | Tempo | Diff. | Agente | Previsti (fascia, impegno) | Dichiarato (modello, impegno) | Impegno nell'avvio | Righe di codice | Run fallite | Giri di revisione | Fermate | Correzioni della scheda | Correzioni del codice | Ore presa→unione | Fermo (h) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| PT1 | prima | impegnativa | codex | forte, alto | GPT-5.6 sol, non noto | — | 0 | 0 | 2 | 0 | — | 0 | 12,2 | 0,5 |
| PT2 | prima | media | codex | medio, medio | GPT-6, non noto | — | 0 | 0 | 3 | 0 | — | 0 | 12,2 | 0 |
| PT3 | prima | media | codex | medio, medio | non dichiarato, non dichiarato | — | 364 | 2 | 3 | 0 | — | 0 | 25,7 | 0 |
| PT4 | prima | media | codex | medio, medio | GPT-5.6 sol, non noto | — | 812 | 2 | 4 | 0 | #1144 | 0 | 29,7 | 0 |
| PT5 | prima | media | claude | medio, alto | Claude Opus 5.5, alto | alto | 290 | 0 | 1 | 0 | — | 0 | 1,5 | 0 |
| PT6 | prima | media | claude | medio, alto | Claude Opus 5.5, alto | alto | 409 | 0 | 1 | 0 | — | 0 | 2,5 | 0 |
| PT7 | prima | media | codex | medio, medio | non dichiarato, non dichiarato | — | 235 | 1 | 2 | 0 | — | 0 | 24,8 | 0 |
| PT8 | prima | media | codex | medio, medio | GPT-5.6 sol, non noto | — | 333 | 3 | 4 | 2 | — | 0 | 31,4 | 0 |
| PT9 | prima | media | codex | medio, medio | GPT-5.6 sol, medio | — | 150 | 0 | 3 | 0 | — | 0 | 17,3 | 0 |
| PT10 | prima | media | codex | medio, medio | GPT-5.6 sol, medio | — | 354 | 1 | 2 | 0 | — | 0 | 5,0 | 0 |
| PT11 | dopo | impegnativa | codex | forte, alto | non dichiarato, non dichiarato | — | 0 | 0 | 3 | 0 | — | 0 | 13,6 | 8,3 |
| PT12 | dopo | media | claude | medio, medio | Claude Opus 5.5, medio | medio | 251 | 0 | 1 | 0 | — | 0 | 1,4 | 0 |
| PT13 | dopo | media | claude | medio, alto | Claude Opus 5.5, alto | alto, alto, alto | 466 | 0 | 2 | 2 | #1170 | 0 | 12,2 | 1,7 |
| PT14 | dopo | media | claude | medio, alto | Claude Opus 5.5, alto | alto, alto | 447 | 0 | 2 | 1 | — | 0 | 3,8 | 1,3 |
| PT15 | dopo | media | claude | medio, alto | Claude Opus 5.5, alto | alto | 401 | 0 | 1 | 0 | — | 0 | 18,7 | 0 |
| PT16 | dopo | media | codex | medio, medio | GPT-5.6 sol + GPT-6 sol, non noto | — | 867 | 2 | 1 | 0 | — | 0 | 34,6 | 0 |
| PT17 | dopo | media | claude | medio, alto | Claude Opus 5.5, alto | alto, alto | 59 | 0 | 1 | 1 | — | 0 | 31,1 | 24,0 |
| PT18 | dopo | media | claude | medio, alto | Claude Opus 5.5, alto | alto | 926 | 0 | 1 | 0 | #1170, #1172 | 0 | 16,0 | 14,3 |
| PT19 | dopo | media | claude | medio, alto | Claude Opus 5.5, alto | alto, alto, alto, alto | 553 | 0 | 2 | 4 | #1178 | 0 | 43,4 | 28,6 |
| PT20 | dopo | media | claude | medio, alto | Claude Opus 5.5, alto | alto, alto | 266 | 0 | 1 | 1 | — | 0 | 32,3 | 10,2 |
| PT21 | dopo | media | claude | medio, alto | Claude Opus 5.5, alto | alto, alto | 497 | 1 | 1 | 1 | — | 0 | 27,5 | 22,8 |
| PT22 | dopo | media | codex | medio, medio | GPT-5.6 sol + GPT-6 sol, medio | — | 295 | 1 | 3 | 0 | — | 0 | 14,2 | 0 |
| PT23 | dopo | media | claude | medio, medio | Claude Opus 5.5, medio | medio, medio | 364 | 0 | 1 | 1 | — | 0 | 11,4 | 10,2 |
| PT24 | dopo | media | codex | medio, medio | GPT-5.6 sol, medio | — | 200 | 1 | 3 | 0 | — | 0 | 36,1 | 0 |
| PT28 | fine | media | codex | medio, medio | GPT-5.6 sol, medio | — | 77 | 0 | 2 | 0 | — | 0 | 14,3 | 0 |
| PT29 | fine | facile | codex | leggero, basso | GPT-5.6 sol, basso | — | 0 | 0 | 3 | 0 | — | 0 | 0,3 | 0 |

«Claude Opus 5.5» qui comprende anche «Claude Opus 5.5 + Claude Opus».

**Impegno previsto e usato.** Claude ha seguito il piano in tutti i 12
pacchetti: alto nei dieci che il piano dava con impegno alto, medio in PT12 e
PT23, in tutti gli avvii, anche nelle riprese. Codex dichiara l'impegno in 6
pacchetti su 14 (medio in cinque, basso in PT29).

**Opus 5.5 medio (gruppo B).** Solo due pacchetti, PT12 (il ponte con
solid-space, 251 righe) e PT23 (le proprietà, 364 righe): nessuna run fallita,
un giro di revisione ciascuno, una fermata (PT23, su un caso di RT23). Il
campione è più piccolo di quello della 0.8.1 e non aggiunge niente alla
domanda che resta aperta: nessun impegnativo di un tempo è stato provato con
Opus medio.

**Opus 5.5 alto (gruppo A).** Una sola run fallita in dieci pacchetti (PT21),
ma 10 fermate in 6 pacchetti e 103 ore di fermo: tutte nei pacchetti scritti
dopo il contratto, che dipendono dai riferimenti forti di Codex e dalla
gemella. PT19 da solo fa 4 fermate e 28,6 ore di fermo; PT17, 59 righe di
codice, 31 ore dalla presa all'unione con una fermata.

**Le revisioni delle interfacce (gruppo D).** Nella 0.8.1 PT4 e PT5 non
avevano pull request; qui PT1 e PT11 ne hanno una che applica il verbale
(#1128, #1129), con due e tre giri di revisione, prima della presa dei
pacchetti che correggono.

**Codex (gruppo C).** Come nella 0.8.1: pacchetti più piccoli di quelli di
Claude (mediana 295 righe contro 428), più giri di CI (8 su 11) e di revisione
(10 su 11 con almeno due), quasi nessuna fermata (le due di PT8, su RT8 di
Claude). PT22 (12 run, 8 annullate) e PT16 (9 run, 5 annullate) fanno un
terzo delle run annullate delle pull request principali.

## 5. Il piano in due tempi

La scheda chiede di giudicare a parte i pacchetti scritti prima e dopo il
contratto della gemella. «Prima» sono PT2–PT10 (schede scritte in B1, senza
niente da chiedere a solid-space) e la revisione PT1; «dopo» PT12–PT24 (schede
scritte il 2026-12-02 sulle intestazioni al commit `5ea4b19`, dopo la
chiusura di [`[0.4-CS]`](https://github.com/Matleyx78/solid-space/issues/333))
e la revisione PT11; PT28 e PT29 chiudono la tappa e restano fuori.

| Medi | Pacchetti (Claude + Codex) | Con ≥1 run fallita | Run fallite | Giri di revisione (med.; tot.) | Con ≥2 giri di revisione | Fermate (pacchetti) | Correzioni delle schede | Ore presa→unione (med.) | Fermi (h) | Righe di codice (med.) |
|---|---|---|---|---|---|---|---|---|---|---|
| Prima del contratto (PT2–PT10) | 9 (2 + 7) | 5 | 9 | 3; 23 | 7 | 2 (1) | 1 | 17,3 | 0 | 333 |
| Dopo il contratto (PT12–PT24) | 13 (10 + 3) | 4 | 5 | 1; 20 | 5 | 11 (7) | 4 | 18,7 | 113,1 | 401 |

Riferimenti: prima RT3, RT4, RT8 e RT10 (Claude, leggeri), 3 correzioni su 4
pacchetti; dopo RT13–RT23 (8 di Codex, 2 di Claude, quasi tutti forti), 8
correzioni su 10.

**Che cosa ne viene, con la cautela dell'autore.**

- **Prima del contratto** le fermate sono quasi assenti (solo PT8, su RT8) e
  nessuna scheda di PT2–PT10 è stata corretta se non PT4 (#1144, un caso di
  *DYnamic*); il costo sta nei giri di CI, che però sono soprattutto di Codex
  (5 su 7 suoi pacchetti; i due di Claude, PT5 e PT6, nessuno).
- **Dopo il contratto** i giri scendono, ma sono di Claude (1 su 10; i tre di
  Codex, PT16, PT22 e PT24, tutti con una run fallita). Ci sono invece quasi
  tutte le fermate (11 su 13 dei pacchetti di lavoro), tre delle quattro
  correzioni delle schede (#1170, #1172, #1178) e tutti i fermi.
  Delle 11 fermate, 7 sono casi di riferimento, 2 bisogni verso solid-space
  (PT13, PT20), uno il buco della issue di PT19 e una la CI di PT19.
- **Il contratto ha tenuto per le schede, meno per i riferimenti.** Delle
  correzioni delle schede dopo il contratto, una sola viene da un buco della
  gemella (#1170, `intersect()` di solid-space#466); le altre sono una
  dipendenza (#1172) e una domanda di verifica (#1178). Il costo del secondo
  tempo è nei riferimenti: 8 correzioni su 10 pacchetti e 7 fermate su casi
  che sembravano sbagliati, 6 dei quali su riferimenti forti.

Se il piano in due tempi abbia ridotto le fermate dei pacchetti dopo il
contratto, una tappa sola non lo dice: la 0.8.1 non aveva una gemella in corso,
e il confronto con la 0.8 (che ne aveva una, senza i due tempi) mescola anche
la preparazione della tappa del 2026-11-19.

## 6. Dove le cifre confermano o smentiscono la proposta della 0.8

La proposta è quella della [misura della 0.8](../0.8/misura-pacchetti.md),
sezione 6, con le sue quattro precisazioni, già confrontata con la 0.8.1
nella sua [misura](../0.8.1/misura-pacchetti.md), sezione 5. Non la cambio e
non ne aggiungo: dico solo che cosa ne dicono le cifre della 0.8.2.

| Precisazione | Che cosa dice la 0.8.2 | Perché |
|---|---|---|
| 1. Condizione 3 come è stata provata: Opus 5.5 con l'impegno della scheda; Opus medio sugli impegnativi di un tempo da provare | confermata per Opus alto; Opus medio ancora non provato sugli impegnativi | Gruppo A: 1 su 10 con una run fallita, nessuna correzione dopo l'unione. Gruppo B: 2 pacchetti, nessuna run fallita. Nessun impegnativo di un tempo con Opus medio. |
| 2. Condizione 2 come indicazione: 600 righe di codice per cercare una divisione, non un limite | confermata | Spearman 0,21 sui medi; tre pacchetti oltre le 600 righe, nessuno oltre le 1000. |
| 3. Condizioni 4 e 5: le fermate vengono dalle schede, non dalla fascia; la difesa è la preparazione della tappa; la causa scritta nelle correzioni dei riferimenti | come nella 0.8.1 | Le fermate restano poche (15) con la preparazione; vengono soprattutto dai casi di riferimento (9), e la fascia forte non le evita (6 su riferimenti forti). La causa nelle correzioni dei riferimenti resta non scritta. |
| 4. L'impegno anche dalla catena: quello del commento di avvio quando la pull request non lo sa | ancora necessaria, ma non basta | 8 pacchetti di lavoro su 26 non dichiarano l'impegno, tutti di Codex, i cui avvii non lo scrivono; Claude lo dichiara sempre. |

Per la condizione 7 (si registra e si misura) il modello è dichiarato da 23
pull request di lavoro su 26 e l'impegno da 18 (0.8.1: 31 e 25 su 36).

**Che cosa le cifre non dicono**, oltre a quello che le misure precedenti non
dicevano già:

- se il piano in due tempi abbia ridotto le fermate, separato dall'autore e
  dalla fascia dei riferimenti (sezione 5);
- se il calo del tempo fra verde e unione venga da `AAA-UNISCI` o da revisioni
  più rapide;
- se il codice regge nell'uso: la prova manuale della tappa non è fatta.

## 7. Velocità della catena

Come la vuole la scheda: per Tecnigrafo soltanto, dal primo all'ultimo
pacchetto della tappa con tutto ciò che sta in mezzo (attese, notti, fermate,
riprese), contro la 0.8.1 (e la 0.8), con i tempi che lo script già calcola.
La misura del pacchetto stesso (PT30 qui) non c'è in nessuna delle tre. I
numeri della 0.8 e della 0.8.1 sono quelli della misura della 0.8.1,
sezione 6.

| Che cosa | 0.8 | 0.8.1 | 0.8.2 |
|---|---|---|---|
| Pull request principali unite (lavoro + riferimenti) | 79 (49 + 30) | 56 (36 + 20) | 40 (26 + 14) |
| Prima issue → ultima unione | 178 h (7,4 giorni) | 135,4 h (5,6 giorni) | 218,1 h (9,1 giorni) |
| Prima presa in carico → ultima unione | 168,9 h | 135,0 h | 216,3 h |
| Ore per pull request principale | 2,25 | 2,42 | 5,45 |
| Pull request principali al giorno | 10,7 | 9,9 | 4,4 |
| Pacchetti di lavoro al giorno | 6,6 | 6,4 | 2,9 |
| Righe di codice delle pull request principali | 28 850 | 17 360 | 8 616 |
| Righe di codice al giorno | 3 890 | 3 080 | 950 |
| Percorso critico (dall'unione del primo nodo all'ultima unione) | 130,5 h, 13 nodi | 132 h, 6 nodi | 204,2 h, 8 nodi |
| Ultimo lavoro dei nodi dopo il primo | 57,3 h (44 %) | 82,2 h (62 %) | 82,8 h (41 %) |
| Fermi di tutti i pacchetti | 257,8 h | 184,1 h | 133,1 h |
| Attesa da pronto a presa, mediana | 0,2 h | 0,1 h | 0,1 h |
| Apertura → ultimo verde, mediana | 0,78 h | 1,98 h | 2,41 h |
| Verde → unione, mediana | 0,76 h | 2,50 h | 0,26 h |

Le ore per pull request e le pull request al giorno dividono la durata dalla
prima issue; le righe di codice sono la somma della colonna «Righe di codice»
della sezione 8.1.

**Il percorso critico e la gemella.** Il percorso PT1 → PT5 → PT7 → RT21 →
PT21 → PT16 → PT28 → PT29 dura 204 ore, ma l'ultimo lavoro dei nodi è 83,
quanto nella 0.8.1. Fra l'unione di PT7 (04/12 10:43) e la presa di RT21
(08/12 12:51) passano 98 ore: RT21 aspettava PS11 e PS12 di solid-space, e
PS12 ([solid-space#397](https://github.com/Matleyx78/solid-space/issues/397))
si è chiuso il 08/12 alle 12:13, 38 minuti prima della presa. Lo script vede
RT21 dipendere solo da PT7 e PT11. Le date dei pacchetti PS che il piano cita
(lette a mano): PS2, PS13 il 04/12 alle 05:17; PS6, PS7, PS9 il 04/12 alle
10:07–10:09; PS8 il 04/12 alle 12:39; PS5 il 05/12 alle 07:12; PS11 il 06/12
alle 08:57; PS10 il 06/12 alle 19:30; PS18 il 07/12 alle 07:17; PS16 il 07/12
alle 16:50; PS15 il 07/12 alle 17:36; PS12 il 08/12 alle 12:13.

**Che cosa ne viene.** La catena di Tecnigrafo lavora al ritmo della 0.8.1
sui nodi del percorso critico (83 ore di lavoro in tutte e due), e i fermi
continuano a calare (133 ore). La tappa dura di più con meno pull request
perché metà del percorso critico è l'attesa della gemella: senza le 98 ore fra
PT7 e RT21 il percorso sarebbe di circa 106 ore, meno di quello della 0.8.1.
Le ore per pull request (5,45) e le righe al giorno (950) misurano quindi
anche solid-space, non solo la catena di Tecnigrafo. Dentro le pull request il
tempo si è spostato ancora: più lungo fino al verde (2,4 ore; una run verde
costa 25 minuti), molto più corto dopo (0,26 ore). Sono stime su una tappa
sola.

## 8. Dati grezzi e comando

### 8.1 Per pacchetto

Come nella misura della 0.7.5, sezione 7.1, sui dati corretti della sezione 1.

| Codice | Issue | Tipo | Diff. | Previsti (agente, fascia, impegno) | Autore | Modello dichiarato | Impegno (fonte) | PR | Commit | File | Righe | Righe di codice | Run | Fallite | Annullate | Giri | Ore PR | Ore presa→unione | Correzioni riferimenti | Correzioni codice | Altre PR |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0.8.2-PT1 | #1084 | pacchetto | impegnativa | codex, forte, alto | codex | GPT-5.6 sol | non noto | #1128 | 2 | 11 | 274 | 0 | 2 | 0 | 0 | 0 | 11,6 | 12,2 | — | — | — |
| 0.8.2-PT2 | #1085 | pacchetto | media | codex, medio, medio | codex | GPT-6 | non noto | #1127 | 4 | 3 | 341 | 0 | 4 | 0 | 1 | 0 | 12,1 | 12,2 | — | — | — |
| 0.8.2-RT3 | #1086 | riferimenti | media | claude, leggero, medio | claude | Claude Opus 5.5 + Claude Opus | medio (pull request) | #1132 | 1 | 17 | 4793 | 0 | 1 | 0 | 0 | 0 | 0,4 | 0,6 | #1140 | — | — |
| 0.8.2-PT3 | #1087 | pacchetto | media | codex, medio, medio | codex | non dichiarato | non dichiarato | #1136 | 9 | 15 | 681 | 364 | 9 | 2 | 3 | 2 | 25,2 | 25,7 | — | — | — |
| 0.8.2-RT4 | #1088 | riferimenti | media | claude, leggero, medio | claude | Claude Opus 5.5 + Claude Opus | medio (pull request) | #1133 | 1 | 19 | 6205 | 0 | 1 | 0 | 0 | 0 | 2,4 | 2,5 | — | — | — |
| 0.8.2-PT4 | #1089 | pacchetto | media | codex, medio, medio | codex | GPT-5.6 sol | non noto | #1138 | 9 | 13 | 1222 | 812 | 9 | 2 | 3 | 2 | 28,9 | 29,7 | — | — | — |
| 0.8.2-PT5 | #1090 | pacchetto | media | claude, medio, alto | claude | Claude Opus 5.5 + Claude Opus | alto (pull request) | #1131 | 2 | 18 | 446 | 290 | 2 | 0 | 1 | 0 | 1,2 | 1,5 | — | — | — |
| 0.8.2-PT6 | #1091 | pacchetto | media | claude, medio, alto | claude | Claude Opus 5.5 + Claude Opus | alto (pull request) | #1134 | 1 | 6 | 1283 | 409 | 1 | 0 | 0 | 0 | 2,1 | 2,5 | — | — | — |
| 0.8.2-PT7 | #1092 | pacchetto | media | codex, medio, medio | codex | non dichiarato | non dichiarato | #1135 | 4 | 4 | 422 | 235 | 4 | 1 | 0 | 1 | 24,3 | 24,8 | — | — | — |
| 0.8.2-RT8 | #1093 | riferimenti | media | claude, leggero, medio | claude | Claude Opus 5.5 + Claude Opus | medio (pull request) | #1146 | 3 | 18 | 2528 | 0 | 3 | 0 | 1 | 0 | 20,7 | 20,8 | #1154, #1163 | — | — |
| 0.8.2-PT8 | #1094 | pacchetto | media | codex, medio, medio | codex | GPT-5.6 sol | non noto | #1152 | 9 | 21 | 1159 | 333 | 9 | 3 | 2 | 3 | 30,9 | 31,4 | — | — | — |
| 0.8.2-PT9 | #1095 | pacchetto | media | codex, medio, medio | codex | GPT-5.6 sol | medio (pull request) | #1137 | 5 | 4 | 381 | 150 | 5 | 0 | 1 | 0 | 16,7 | 17,3 | — | — | — |
| 0.8.2-RT10 | #1096 | riferimenti | media | claude, leggero, medio | claude | Claude Opus 5.5 + Claude Opus | medio (pull request) | #1145 | 2 | 15 | 583 | 0 | 2 | 0 | 0 | 0 | 21,2 | 21,3 | — | — | — |
| 0.8.2-PT10 | #1097 | pacchetto | media | codex, medio, medio | codex | GPT-5.6 sol | medio (pull request) | #1153 | 5 | 13 | 575 | 354 | 5 | 1 | 3 | 1 | 4,8 | 5,0 | — | — | — |
| 0.8.2-PT11 | #1098 | pacchetto | impegnativa | codex, forte, alto | codex | non dichiarato | non dichiarato | #1129 | 4 | 13 | 271 | 0 | 4 | 0 | 0 | 0 | 5,3 | 13,6 | — | — | — |
| 0.8.2-PT12 | #1099 | pacchetto | media | claude, medio, medio | claude | Claude Opus 5.5 + Claude Opus | medio (pull request) | #1164 | 1 | 9 | 735 | 251 | 1 | 0 | 0 | 0 | 1,2 | 1,4 | — | — | — |
| 0.8.2-RT13 | #1100 | riferimenti | media | codex, forte, alto | codex | non dichiarato | non dichiarato | #1149 | 3 | 5 | 14993 | 0 | 3 | 0 | 1 | 0 | 1,0 | 1,1 | #1167 | — | — |
| 0.8.2-PT13 | #1101 | pacchetto | media | claude, medio, alto | claude | Claude Opus 5.5 + Claude Opus | alto (pull request) | #1169 | 4 | 14 | 1158 | 466 | 2 | 0 | 0 | 0 | 10,1 | 12,2 | — | — | — |
| 0.8.2-RT14 | #1102 | riferimenti | media | codex, forte, alto | codex | GPT-5.6 sol | non noto | #1150 | 3 | 10 | 244 | 0 | 3 | 0 | 1 | 0 | 2,5 | 2,6 | #1157, #1166 | — | — |
| 0.8.2-PT14 | #1103 | pacchetto | media | claude, medio, alto | claude | Claude Opus 5.5 + Claude Opus | alto (pull request) | #1168 | 4 | 11 | 998 | 447 | 3 | 0 | 0 | 0 | 2,2 | 3,8 | — | — | — |
| 0.8.2-RT21 | #1104 | riferimenti | media | codex, forte, alto | codex | GPT-6 | non noto | #1183 | 3 | 31 | 6000 | 0 | 3 | 0 | 1 | 0 | 2,4 | 2,6 | #1187 | — | — |
| 0.8.2-PT21 | #1105 | pacchetto | media | claude, medio, alto | claude | Claude Opus 5.5 | alto (pull request) | #1191 | 3 | 8 | 986 | 497 | 3 | 1 | 0 | 1 | 4,6 | 27,5 | — | — | — |
| 0.8.2-PT15 | #1106 | pacchetto | media | claude, medio, alto | claude | Claude Opus 5.5 | alto (pull request) | #1182 | 3 | 5 | 1337 | 401 | 3 | 0 | 0 | 0 | 18,3 | 18,7 | — | — | — |
| 0.8.2-RT18 | #1107 | riferimenti | media | codex, forte, alto | codex | GPT-6 | non noto | #1171 | 5 | 87 | 19811 | 0 | 5 | 0 | 3 | 0 | 22,5 | 22,7 | — | — | — |
| 0.8.2-PT18 | #1108 | pacchetto | media | claude, medio, alto | claude | Claude Opus 5.5 | alto (pull request) | #1175 | 2 | 16 | 1698 | 926 | 1 | 0 | 0 | 0 | 1,3 | 16,0 | — | — | — |
| 0.8.2-RT19 | #1109 | riferimenti | media | codex, forte, alto | codex | non dichiarato | non dichiarato | #1179 | 3 | 5 | 121 | 0 | 3 | 0 | 1 | 0 | 5,6 | 16,9 | #1184, #1189 | — | — |
| 0.8.2-PT19 | #1110 | pacchetto | media | claude, medio, alto | claude | Claude Opus 5.5 | alto (pull request) | #1192 | 5 | 10 | 1140 | 553 | 3 | 0 | 0 | 0 | 14,5 | 43,4 | — | — | — |
| 0.8.2-RT16 | #1111 | riferimenti | media | claude, forte, alto | claude | Claude Opus 5.5 | alto (pull request) | #1181 | 1 | 97 | 19705 | 0 | 1 | 0 | 0 | 0 | 2,2 | 2,5 | — | — | — |
| 0.8.2-PT16 | #1112 | pacchetto | media | codex, medio, medio | codex | GPT-5.6 sol + GPT-6 sol | non noto | #1195 | 9 | 11 | 1221 | 867 | 9 | 2 | 5 | 2 | 34,2 | 34,6 | — | — | — |
| 0.8.2-RT17 | #1113 | riferimenti | media | codex, forte, alto | codex | GPT-5.6 sol | non noto | #1147 | 3 | 2 | 34 | 0 | 3 | 0 | 2 | 0 | 2,9 | 3,0 | #1190 | — | — |
| 0.8.2-PT17 | #1114 | pacchetto | media | claude, medio, alto | claude | Claude Opus 5.5 | alto (pull request) | #1196 | 2 | 6 | 290 | 59 | 2 | 0 | 0 | 0 | 7,0 | 31,1 | — | — | — |
| 0.8.2-RT20 | #1115 | riferimenti | media | codex, forte, alto | codex | GPT-5.6 sol | non noto | #1176 | 5 | 25 | 3003 | 0 | 5 | 1 | 2 | 1 | 9,8 | 10,0 | — | — | — |
| 0.8.2-PT20 | #1116 | pacchetto | media | claude, medio, alto | claude | Claude Opus 5.5 + Claude Opus | alto (pull request) | #1185 | 6 | 8 | 739 | 266 | 2 | 0 | 0 | 0 | 21,7 | 32,3 | — | — | — |
| 0.8.2-RT22 | #1117 | riferimenti | media | claude, forte, alto | claude | Claude Opus 5.5 + Claude Opus | alto (pull request) | #1151 | 1 | 28 | 10318 | 0 | 1 | 0 | 0 | 0 | 2,6 | 3,0 | — | — | — |
| 0.8.2-PT22 | #1118 | pacchetto | media | codex, medio, medio | codex | GPT-5.6 sol + GPT-6 sol | medio (pull request) | #1177 | 16 | 10 | 831 | 295 | 12 | 1 | 8 | 1 | 13,8 | 14,2 | — | — | — |
| 0.8.2-RT23 | #1119 | riferimenti | media | codex, leggero, medio | codex | non dichiarato | non dichiarato | #1148 | 2 | 6 | 67 | 0 | 2 | 0 | 1 | 0 | 2,9 | 3,0 | #1188 | — | — |
| 0.8.2-PT23 | #1120 | pacchetto | media | claude, medio, medio | claude | Claude Opus 5.5 | medio (pull request) | #1193 | 1 | 11 | 696 | 364 | 1 | 0 | 0 | 0 | 1,0 | 11,4 | — | — | — |
| 0.8.2-PT24 | #1121 | pacchetto | media | codex, medio, medio | codex | GPT-5.6 sol | medio (pull request) | #1194 | 5 | 5 | 331 | 200 | 5 | 1 | 0 | 1 | 36,1 | 36,1 | — | — | — |
| 0.8.2-PT28 | #1122 | pacchetto | media | codex, medio, medio | codex | GPT-5.6 sol | medio (pull request) | #1198 | 3 | 18 | 301 | 77 | 3 | 0 | 0 | 0 | 14,3 | 14,3 | — | — | — |
| 0.8.2-PT29 | #1123 | pacchetto | facile | codex, leggero, basso | codex | GPT-5.6 sol | basso (pull request) | #1199 | 2 | 2 | 161 | 0 | 2 | 0 | 0 | 0 | 0,2 | 0,3 | — | — | — |
| 0.8.2-PT30 | #1124 | pacchetto | media | claude, medio, medio | ? | non dichiarato | non dichiarato | — | — | — | — | — | — | — | — | — | — | — | — | — | — |

Issue senza pull request principale unita: 0.8.2-PT30 (aperta).

### 8.2 Comando

Dalla radice del repository:

```sh
scripts/misura_pacchetti.py --tappe 0.8.2 --dati misura-0.8.2 --scarica > /dev/null
```

Poi le due correzioni della sezione 1 in `misura-0.8.2/pulls.json`: nel
titolo della #1132 si toglie ` per 0.8.2-PT3`, e nella descrizione della #1160
`(0.8.2-PT10)` diventa `(…)`. I dati delle pull request #1132, #1136 e #1160
sono già in `pull-details.json`. Infine, senza rete:

```sh
scripts/misura_pacchetti.py --tappe 0.8.2 --dati misura-0.8.2 > misura-0.8.2.md
```

I conteggi delle sezioni 2.8, 3, 4 e 5 si rifanno leggendo, per ogni pull
request principale, `repos/Matleyx78/tecnigrafo/issues/<numero>/comments` con
le regole della sezione 1, insieme ai commenti delle issue che lo script salva
in `misura-0.8.2/commenti.json`; le date dei pacchetti PS della sezione 7 da
`repos/Matleyx78/solid-space/issues/<numero>` (`closed_at`).
