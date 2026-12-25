# ADR 0063: La macchina della catena

- **Stato:** Accettato
- **Data:** 2026-12-25
- **Completa:** [ADR 0053](0053-catena-degli-agenti.md) (catena degli agenti
  avviata con un commento), che resta valido e non cambia

## Contesto

Con la catena dell'ADR 0053 gli agenti si passano il lavoro con commenti che
menzionano l'altro agente. La 0.8.2 ha mostrato tre limiti
([#1174](https://github.com/Matleyx78/tecnigrafo/issues/1174)):

- Codex avviato da un commento lavora con il modello di serie, che non si
  sceglie e non si può nemmeno leggere
  ([#1165](https://github.com/Matleyx78/tecnigrafo/issues/1165));
- l'ambiente degli agenti si rifà a ogni avvio, senza cache, e la sessione
  resta aperta ad aspettare la CI;
- il responsabile deve rilanciare, rimettere etichette e rifare passaggi
  mancati, cioè interventi che non sono decisioni.

La soluzione proposta nella #1174 è una **macchina del responsabile** che
avvia Claude Code e Codex da riga di comando, con modello e impegno scelti, e
fa lei i passaggi. È stata provata dal 20 al 25 dicembre 2026 in
[Matleyx78/prova-orchestratore](https://github.com/Matleyx78/prova-orchestratore):
prove di guasto, quattro tornate con 28 catene su 28 arrivate a `pronta` senza
interventi operativi e con una sola decisione, dipendenza da un secondo
repository montato come sottomodulo, smistamento. Gli esiti sono nella #1165.
Manca la prova su un repository vero, con una CI lunga e codice C++: è il
pilota.

## Decisione

1. **Due motori, un interruttore.** La variabile di repository
   `MOTORE_CATENA` dice chi fa girare la catena: `github`, o la variabile
   assente, è l'ADR 0053 com'è oggi; `locale` è la macchina. Vale per tutto il
   repository, non per una singola issue. La cambia solo il responsabile, a
   mano: nessun ripiego automatico, perché due motori accesi insieme
   avvierebbero due agenti sullo stesso lavoro.
2. **Che cosa non cambia.** Ruoli, giri di revisione, classi, verbali,
   decisioni nella issue, riga `Avvia dopo il merge` e GitHub come unico
   registro del lavoro sono quelli dell'ADR 0053 e di
   [catena.md](../agenti/catena.md).
3. **I passaggi li fa solo la macchina.** Con `locale` gli script e i workflow
   (`avvia.sh`, `passa.sh`, *Dopo il merge*, *Liberati*) non scrivono
   menzioni: mandano un evento alla macchina. Un agente avviato dalla macchina
   non passa il lavoro a nessuno: finisce con un esito strutturato, che la
   macchina confronta con GitHub prima di decidere il passo successivo.
   L'esito è un indizio, non una prova.
4. **Ogni passo è scritto su GitHub.** La macchina scrive ogni transizione in
   un commento «**Macchina**: …» con un marcatore nascosto. Da lì riprende dopo
   una caduta, e un evento ripetuto non avvia due volte lo stesso lavoro.
5. **La CI la aspetta la macchina**, non l'agente. L'agente esegue una
   **pre-verifica** locale prima di ogni push. CI verde: revisione; rossa: al
   più tre correzioni dell'esecutore, poi l'analisi del revisore. Un guasto
   dell'infrastruttura si rilancia, non si corregge.
6. **Modello e impegno** vengono dalla fascia del piano (riga **Impegno** della
   issue, altrimenti l'etichetta di difficoltà) e, per riferimenti, revisioni,
   correzioni e analisi, dal ruolo. La tabella è `modelli.toml` della macchina e
   la cambia solo il responsabile. Il modello usato davvero si legge dal
   registro della sessione e si scrive su GitHub; se non è quello richiesto, la
   catena si ferma.
7. **Un lavoro incompleto** ha un solo altro tentativo, con un impegno più
   alto; poi la catena prende `ferma`. Non va in revisione, nemmeno se una
   parte è già pubblicata, e non consuma un giro.
8. **Smistamento e caso diretto** restano quelli di catena.md, con dei limiti:
   per ogni catena al più uno smistamento per una fermata dell'esecutore e uno
   in revisione, nessuno al giro 3; dopo l'analisi di una CI rossa, se è un
   caso diretto, un solo altro tentativo.
9. **`pronta` su una pull request della catena la mette solo la macchina**,
   dopo aver controllato il modello e che nessun commit sia arrivato durante la
   revisione, perché il merge automatico unisce ciò che è `pronta`
   ([DECISIONI.md](../DECISIONI.md), 2026-12-12). Sulla issue di una revisione
   delle interfacce, che non ha pull request, la mette l'esecutore. Il merge
   automatico, `AAA-UNISCI` e la firma DCO non cambiano: la macchina non unisce
   niente.
10. **Quota e accessi.** Se la quota di un agente finisce o il suo accesso
    scade, la macchina sospende quell'agente, tiene il lavoro in coda e
    riprende da sola. Non è un lavoro fallito.
11. **Che cosa resta al responsabile:** l'avvio, le decisioni, la lettura delle
    pull request, il merge e gli allarmi. Una catena `ferma` riparte con un suo
    commento `/riavvia`.
12. **Avvio dalla chat.** Resta possibile e segue le regole di sempre: alla
    fine `scripts/passa.sh` consegna il lavoro alla macchina. Con `locale`
    Codex sul web è staccato da Tecnigrafo, revisione automatica compresa,
    quindi dalla chat lavora solo Claude, anche per ciò che non ha una issue,
    come la chiusura della tappa.
13. **Sicurezza.** La macchina prende i lavori da un repository privato, su
    runner registrati solo lì: un workflow di un repository pubblico non può
    eseguire niente sulla macchina. È isolata dalla rete interna, e ogni agente
    ha un utente suo, senza accesso alle credenziali del supervisore.
14. **Il pilota.** Alcune catene della **0.8.3**, solo in Tecnigrafo, a tappa
    aperta: la 0.8.3 non chiede niente a solid-space. È l'eccezione già decisa
    il 2026-12-12 alla regola che il metodo cambia nella pausa fra le tappe. Il
    numero di catene aperte insieme, oggi 8, si potrà cambiare con la variabile
    `LIMITE_CATENE`: per il pilota è **3**. La coppia di tappe con solid-space
    viene dopo.
15. **Quando vale.** Questo ADR porta solo le regole. `MOTORE_CATENA` passa a
    `locale` per ultima, quando:
    - script e workflow di Tecnigrafo leggono le due variabili (pull request
      successiva);
    - la macchina conosce Tecnigrafo e applica il punto 7 anche a un lavoro
      pubblicato in parte;
    - Codex sul web è staccato;
    - le catene già aperte sono chiuse o riprese a mano.

    Fino ad allora vale l'ADR 0053 e non cambia niente.
16. **Dove sono le regole.** Per gli agenti in [AGENTS.md](../../AGENTS.md),
    «Avviato dalla macchina», e in [catena.md](../agenti/catena.md), «Con la
    macchina della catena»; per il responsabile nella
    [guida](../GUIDA-RESPONSABILE.md), A2b. Installazione, configurazione e
    guasti della macchina sono in
    [docs/MACCHINA.md di prova-orchestratore](https://github.com/Matleyx78/prova-orchestratore/blob/main/docs/MACCHINA.md),
    dove sta anche il suo codice.

## Alternative considerate

- **Restare alle menzioni**, con `avvia-da-chat` per i lavori difficili di
  Codex: funziona, ma ogni volta aspetta il responsabile.
- **Codex CLI in GitHub Actions**: metterebbe le credenziali del piano nei
  segreti di un repository pubblico.
- **Runner della macchina registrato su Tecnigrafo**: un workflow del
  repository pubblico potrebbe eseguire codice sulla macchina.
- **Ripiego automatico su `github`** quando la macchina non risponde: durante
  un guasto di rete la macchina può essere ancora al lavoro, e partirebbe un
  secondo esecutore.
- **Scambio dei ruoli** quando un tentativo con impegno più alto non basta:
  dopo lo scambio tutti e due gli agenti hanno scritto codice e manca un
  revisore indipendente. Scartato il 2026-12-12.
- **`pronta` messa dal revisore, come con `github`**: il merge automatico
  potrebbe unire prima dei controlli del punto 9.
- **Un interruttore per singola issue**, per scegliere le catene del pilota:
  script, workflow e sentinella dovrebbero trattare i due motori nello stesso
  momento. Bastano il limite di catene e la variabile.

## Conseguenze

- Le catene possono avanzare di notte. Con il merge automatico, una pull
  request può essere unita prima che il responsabile la legga, come già oggi.
- La macchina è un punto unico di guasto: se è spenta, le catene aspettano. La
  sentinella lo segnala e il lavoro pubblicato resta su GitHub.
- I limiti dei piani Max e Pro sono condivisi fra la macchina e le chat del
  responsabile.
- Le regole hanno due varianti. Un cambio dei passaggi va scritto in
  catena.md in modo che valga con tutti e due i motori.
- Da guardare nel pilota: la durata di compilazione e pre-verifica, il messaggio
  vero di fine quota, il rinnovo automatico dell'accesso di Codex, le correzioni
  delle schede e le revisioni delle interfacce, provate finora solo con i test.
