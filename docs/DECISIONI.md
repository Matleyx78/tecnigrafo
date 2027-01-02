# Decisioni del responsabile

Decisioni del responsabile che cambiano le regole o le tappe, in ordine di data.
Stavano nella sezione "Decisioni" di [ROADMAP.md](ROADMAP.md) fino al
2026-10-31; si sono spostate qui perché la ROADMAP la leggono gli agenti
all'inizio di ogni sessione, e a loro la storia delle decisioni non serve: le
regole che ne derivano sono già in [AGENTS.md](../AGENTS.md),
[LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md) e nei piani delle tappe.

Una decisione nuova si aggiunge in fondo, con la data, un titolo in grassetto e
i rimandi ai documenti che cambia.

- **2026-10-16 — Prova manuale su macOS non obbligatoria.** Il responsabile non
  dispone di un Mac. macOS resta un sistema supportato: la CI lo compila e ne
  esegue tutti i test a ogni pull request, come per Windows e Linux. La prova
  manuale su macOS (scorciatoie con `Cmd`, menu, schermi Retina, trackpad) si fa
  quando un revisore che lo usa è disponibile, e il suo esito, o la sua mancanza,
  si scrive nelle note di rilascio. Vale dalla tappa 0.2 (vedi "Modifiche al
  piano" in [tappe/0.2](tappe/0.2-comandi-e-annullamento.md)).
- **2026-10-16 — Impianto dell'interfaccia nella tappa 0.6.** Il responsabile
  sceglie: ribbon come in AutoCAD, con la possibilità per l'utente di passare
  all'interfaccia classica a menu e barre; pannelli agganciabili; icone tutte
  nostre in un unico stile; tema chiaro o scuro a scelta; scorciatoie
  personalizzabili. Le aree di lavoro si decideranno insieme agli ambienti del 3D.
  Il lavoro entra nella tappa 0.6, che introduce i primi pannelli, secondo
  l'[ADR 0009](adr/0009-interfaccia-grafica.md) (proposto, da accettare
  all'apertura della tappa).
- **2026-10-18 — Modalità di controllo, con la tappa 0.4 come banco di prova.**
  Il responsabile sceglie la verifica automatica proposta nell'[ADR 0011](adr/0011-modalita-di-controllo.md)
  (proposto, da accettare all'apertura della tappa 0.4):
  per ogni pacchetto che cambia il comportamento, un altro agente scrive prima i
  casi di verifica, e il lavoro è finito quando la CI conferma che il programma li
  rispetta. Di norma i riferimenti li scrive Gemini; Claude lavora ai pacchetti
  medi e impegnativi, Codex a quelli facili e medi
  ([LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md)). La tappa 0.4 comincia con i
  quattro pacchetti che costruiscono il sistema di verifica (ADR 0011, punto 13);
  alla sua chiusura si valuta se il metodo ha alleggerito il lavoro. I file DXF e,
  in futuro, STEP presi da raccolte pubbliche non si copiano nel repository: si
  scaricano con hash fissato (ADR 0011, punto 6). Cambia di conseguenza il rischio
  annotato nella scheda della [tappa 0.5](tappe/0.5-file-e-dxf.md).
- **2026-10-18 — Piano della tappa 0.4 e scelte collegate.** Il piano dettagliato
  della [tappa 0.4](tappe/0.4-entita-base.md) è in preparazione, con gli ADR
  0012–0015 proposti e l'[ADR 0011](adr/0011-modalita-di-controllo.md) esteso
  alle **domande al modello**, che danno riferimenti anche alla geometria non
  ancora raggiungibile dai comandi, in 2D e in futuro per superfici e solidi. Il
  responsabile sceglie: font incluso **Liberation Sans** (licenza OFL, ADR 0013);
  **`Esc` conserva il lavoro già completato** in `LINE`, `PLINE` e `TEXT`, come
  in AutoCAD (ADR 0015, che sostituisce in parte l'ADR 0005); interlinea del
  testo 5/3 dell'altezza, da rivedere. La [tappa 0.5](tappe/0.5-file-e-dxf.md)
  eredita il disegno di tutti gli allineamenti del testo, dell'obliquo e della
  specchiatura, e la gestione di quota, spessore ed estrusione diversi dai
  valori predefiniti (ADR 0012 e 0013).
- **2026-10-18 — Accettazione degli ADR senza attesa.** Il responsabile accetta un
  ADR quando lo ritiene pronto, senza aspettare un tempo minimo; i 7 giorni di
  discussione pubblica restano solo prima di poterlo respingere, perché chi lo
  propone abbia il tempo di sostenerlo. Regola in
  [GOVERNANCE.md](../GOVERNANCE.md); cambia di conseguenza il prerequisito della
  [tappa 0.4](tappe/0.4-entita-base.md).
- **2026-10-19 — Idea #106 approvata per intero.** Il responsabile approva i
  cinque punti nati dall'analisi del metodo di ArtCraft:
  [catalogo di parità](parita/comandi.md) dei comandi di AutoCAD, aggiornato
  dalla pull request di chiusura di ogni tappa; AddressSanitizer e UBSan in CI
  ([ADR 0016](adr/0016-sanitizer-in-ci.md), job `Linux (ASan, UBSan)`);
  cartella di build separata per ogni agente (`TG_BUILD_SUFFIX`, in
  [AGENTS.md](../AGENTS.md)). Fuzzing del lettore DXF ed ezdxf come oracolo
  entrano nella scheda della [tappa 0.5](tappe/0.5-file-e-dxf.md).
- **2026-10-19 — Agenti: CI verde prima di fermarsi, pacchetti più leggeri.**
  Un agente si ferma quando la pull request ha tutti i controlli verdi, e
  aspetta la CI con un solo comando che blocca (`gh run watch`), non con
  controlli ripetuti che consumano token ([AGENTS.md](../AGENTS.md), "Quando
  fermarsi"). Dalla tappa 0.5 il piano divide il lavoro in pacchetti più leggeri:
  una scheda autosufficiente per pacchetto (`docs/tappe/X.Y/PN-<nome>.md`), un
  modulo e al massimo una quindicina di file ciascuno, e per ognuno la fascia di
  modello e l'impegno suggeriti ([LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md),
  "Preparare il piano"). La tappa 0.4 finisce con i pacchetti attuali.
- **2026-10-21 — Fasce di modello, Gemini a lotti, controllo locale in un
  comando** (#140). La tabella delle fasce nomina i modelli disponibili e li
  abbina per capacità con una misura indipendente dai produttori (Intelligence
  Index di Artificial Analysis): Gemini 3.8 Flash sta nella fascia leggera e fa
  riferimenti ordinari, revisioni, chiusura della tappa e pacchetti facili; i
  riferimenti con calcoli delicati vanno a un agente di fascia forte
  ([LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md)). Riferimenti e revisioni
  si fanno a lotti, più pacchetti in una sessione
  ([AGENTS.md](../AGENTS.md), "Lavoro a lotti"), con Antigravity CLI configurato
  per non chiedere conferma a ogni comando
  ([AMBIENTE-SVILUPPO.md](AMBIENTE-SVILUPPO.md), sezione 6). Le prove locali si
  fanno con `scripts/controlla.sh`, gli stessi passi della CI in un comando, con
  il log completo di ogni passo salvato; la CI non cambia. Vale dalla tappa 0.5.
- **2026-10-22 — Valutazione della modalità di controllo (ADR 0011, punto 13).**
  La tappa 0.4 ha fatto da banco di prova per la modalità di controllo a due
  livelli. Il metodo si è dimostrato efficace: la presenza di casi di verifica
  indipendenti scritti prima del codice ha impedito regressioni, ha reso
  oggettivo il criterio di "fatto" e ha permesso la collaborazione ordinata di
  agenti diversi (Claude, Codex, Gemini) su rami paralleli. I casi contestati
  (in R10, R14, R15, R13) hanno confermato che i riferimenti agiscono da
  specifica eseguibile e si correggono indipendentemente dal codice. Dalla tappa
  0.5 il metodo resta la regola di lavoro ordinaria, con i miglioramenti già
  deliberati (pacchetti più leggeri a schede autosufficienti, fasce di modello
  e lavoro a lotti per i riferimenti).
- **2026-10-22 — Piano della tappa 0.5.** Il piano dettagliato della
  [tappa 0.5](tappe/0.5-file-e-dxf.md) è pubblicato e la tappa è aperta,
  con il milestone `v0.5` e le issue #153–#178, e gli ADR
  [0017](adr/0017-modulo-io-e-dxf.md)–[0022](adr/0022-allineamenti-obliquo-specchiatura-testo.md)
  accettati. Il responsabile sceglie: `SAVE` conserva la versione del DXF
  aperto, disegni nuovi e `SAVEAS` scrivono R2018, e un `.cadx` contiene sempre
  R2018 (conversione dalle versioni precedenti); zlib per la compressione e
  contenitore ZIP scritto da noi, al posto di miniz (ADR 0019); ezdxf solo in
  CI, con le risposte stampate nel log da cui chi scrive i riferimenti le
  copia (ADR 0020), al posto del primo pacchetto di riferimenti previsto dalla
  scheda. Per ora lavora una sola sessione di Claude.
- **2026-10-25 — Descrizione dei comandi e server MCP nella tappa 0.6**
  (idea #224, approvata). Entrano nella [scheda della tappa 0.6](tappe/0.6-layer-e-proprieta.md)
  due lavori: una **descrizione dei comandi** leggibile da una macchina nel
  `CommandRegistry` (richieste, opzioni, tipi di valore), da fare finché i
  comandi sono pochi; e **`tecnigrafo-mcp`**, eseguibile di sviluppo senza Qt e
  non installato, che espone agli agenti il modulo `script` con il protocollo
  MCP, solo su stdio, senza porte di rete. È il canale dal vivo previsto
  dall'[ADR 0011](adr/0011-modalita-di-controllo.md), punto 10, e richiede un
  ADR nuovo. Il responsabile sceglie: per il JSON una **libreria già pronta**
  (per esempio nlohmann/json, licenza MIT), da decidere in quell'ADR come nuova
  dipendenza (ADR 0002); le **domande al modello** `.tgq` si espongono come
  strumenti separati, spenti di norma e attivabili con un'opzione al lancio. Il
  codice degli strumenti MCP sta in una libreria comune, che riuserà il
  programma distribuito quando l'utente potrà pilotare il disegno aperto con il
  proprio assistente IA, solo in locale e con il canale acceso da lui; lì le
  domande al modello non si espongono mai. Questa strada entra nella
  [scheda della tappa 0.8](tappe/0.8-quote-retini-blocchi.md), con un suo ADR;
  i dettagli si fissano quando si prepara quella tappa. Una chat dentro Tecnigrafo e il linguaggio
  naturale nella riga di comando restano possibili ma con l'intenzione di
  scartarli.
- **2026-10-25 — Piano della tappa 0.6.** Il piano dettagliato della
  [tappa 0.6](tappe/0.6-layer-e-proprieta.md) è in preparazione, con gli ADR
  [0023](adr/0023-layer-e-proprieta.md)–[0027](adr/0027-server-mcp-di-sviluppo.md)
  e l'[ADR 0009](adr/0009-interfaccia-grafica.md) accettati. Il
  responsabile sceglie: tratti dei tipi di linea calcolati in `core`, con
  riferimenti propri; tipi di linea predefiniti con i nomi ISO
  (`ACAD_ISO02W100`, `ACAD_ISO10W100`) e le definizioni degli altri
  programmi; rinominare un layer nominato in dati non gestiti aggiorna entità
  e blocchi e avvisa per il resto; temi, icone, scorciatoie e pannelli
  verificati con i test Qt e la prova manuale, senza riferimenti; nlohmann/json
  solo nel modulo `mcp`. I layer bloccati sbiaditi passano alla
  [tappa 0.9](tappe/0.9-stampa-e-distribuzione.md), con la trasparenza.
- **2026-10-25 — Apertura della tappa 0.6.** Il piano dettagliato e le schede
  dei pacchetti della [tappa 0.6](tappe/0.6-layer-e-proprieta.md) sono
  pubblicati (#226), con il milestone `v0.6` e le issue #227–#262. Dopo
  l'accettazione il responsabile conferma tre ritocchi: un comando può non
  avere domande (ADR 0026, punto 3); la generazione continua delle polilinee
  entra nel modello con P10; i pacchetti di `app` vanno uno dopo l'altro.
  P14 dipende anche da P10, perché i suoi riferimenti salvano e riaprono il
  disegno.
- **2026-10-25 — Versione minima di Qt 6.8.** La prova di SARibbon (0.6-P3)
  ha mostrato che la libreria non compila con Qt 6.4 su Linux. Il responsabile
  alza la versione minima a **Qt 6.8** e la CI Linux usa Qt 6.8.3 con
  `install-qt-action`, come Windows e macOS; Debian 12 e Ubuntu 24.04 restano
  fuori dai sistemi con Qt dei pacchetti di sistema
  ([ADR 0028](adr/0028-versione-minima-di-qt.md), che sostituisce in parte l'ADR
  0002). SARibbon resta alla v2.9.5, senza modifiche.
- **2026-10-25 — Handle di un disegno nuovo; ADR corretti prima del codice.**
  Gli handle da 1 a 256 di un disegno nuovo sono riservati agli oggetti di
  partenza, con una mappa fissa che scende da 256, e la prima entità è 257:
  aggiungere un oggetto di partenza non sposta più gli identificativi delle
  entità né i rapporti dei casi di verifica. Un file letto porta i suoi
  handle. Il responsabile corregge direttamente l'ADR 0023, punto 1, perché
  nessun codice lo attua ancora, e aggiunge l'eccezione a `GOVERNANCE.md`:
  un ADR accettato e non ancora attuato si può correggere, con la riga
  **Corretto:** nell'intestazione. Le conseguenze sul piano della tappa 0.6
  (pacchetto R4, schede P4, P10 e P16) sono nella sua sezione "Modifiche al
  piano".
- **2026-10-26 — Tipi di linea ISO verificati con un DXF di AutoCAD.** Il
  pacchetto 0.6-P8 (#234) ha trovato che ezdxf 1.4.5 non ha i tipi
  `ACAD_ISO02W100` e `ACAD_ISO10W100`, e si è fermato come chiedeva la
  scheda. Il responsabile conferma i nomi e le definizioni degli altri
  programmi, e le fa verificare con il DXF di AutoCAD
  `autocad-colori-layer-tipilinea` (ora con entrambi i tipi), letto con ezdxf:
  [ADR 0029](adr/0029-verifica-dei-tipi-di-linea-iso.md), in stato *Proposto*,
  che sostituisce in parte l'ADR 0025, punto 2. Le conseguenze sul piano sono
  nella sezione "Modifiche al piano" della
  [tappa 0.6](tappe/0.6-layer-e-proprieta.md).
- **2026-10-28 — solid-space, il kernel di Tecnigrafo.** Il responsabile decide
  che il kernel geometrico di Tecnigrafo è
  [solid-space](https://github.com/Matleyx78/solid-space), in un repository
  separato ma parte integrante del progetto: OCCT resta la base per ciò che fa
  bene, dietro la facciata di solid-space, che aggiunge predicati robusti,
  solver, naming e robustezza delle operazioni
  ([ADR 0030](adr/0030-solid-space-kernel-di-tecnigrafo.md), *Proposto*, che
  sostituisce in parte gli ADR 0001 e 0002). Ogni bisogno nasce da Tecnigrafo
  come richiesta ([RICHIESTE-A-SOLID-SPACE.md](RICHIESTE-A-SOLID-SPACE.md)):
  si cerca quando si prepara il piano, ma può emergere anche durante la tappa;
  comanda il piano di Tecnigrafo, e solid-space risponde con obiettivi
  raggiungibili. Cambiano di conseguenza la scheda della
  [tappa 0.7](tappe/0.7-modifiche.md) (l'ADR delle tolleranze copre solo il
  lato di Tecnigrafo, dopo la valutazione di solid-space) e quella della
  [fase 2](tappe/2.x-modellatore-3d.md) (solver, naming e feature di
  solid-space al posto di OCCT e PlaneGCS collegati direttamente). Le richieste
  della 0.7 si scrivono con il suo piano dettagliato.
- **2026-10-29 — Un flusso unico con solid-space.** Il responsabile cambia la
  cucitura tra i due progetti e corregge l'ADR 0030 (riga **Corretto:**),
  insieme all'ADR 0007 di solid-space. La richiesta si scrive solo in
  solid-space, anche con `scripts/richiesta.sh`
  ([RICHIESTE-A-SOLID-SPACE.md](RICHIESTE-A-SOLID-SPACE.md)); a ogni tappa di
  Tecnigrafo che chiede qualcosa corrisponde una tappa di solid-space, e le due
  avanzano insieme; la valutazione porta il contratto (le intestazioni
  pubbliche), e le schede dei pacchetti che ne dipendono si scrivono dopo; il
  sottomodulo entra con un pacchetto P0 all'inizio della 0.7, e lo aggiorna il
  pacchetto che usa il pezzo nuovo; `core` usa anche il nuovo componente
  `geom2d`; i valori geometrici attesi vengono dall'archivio dei casi di
  solid-space. La tappa si apre con `scripts/apri-tappa.sh`, e il Project
  «Tecnigrafo» mostra i due repository sulla stessa tavola. Il piano della 0.7
  si rifà con queste regole: la pull request #330 resta materiale da cui
  attingere.
- **2026-10-29 — Piano della tappa 0.7.** Il piano dettagliato della
  [tappa 0.7](tappe/0.7-modifiche.md) è in preparazione, rifatto con il flusso
  unico a partire dalla bozza della pull request #330, che si chiude senza
  unirla. Gli ADR [0031](adr/0031-modifiche-alle-entita.md)–[0036](adr/0036-tolleranze-di-tecnigrafo.md)
  sono accettati. Le quattro richieste a solid-space
  ([Matleyx78/solid-space#20](https://github.com/Matleyx78/solid-space/issues/20)–[#23](https://github.com/Matleyx78/solid-space/issues/23))
  hanno l'esito 3 e il loro contratto nel nuovo componente `geom2d` (ADR
  0008–0012 di solid-space), quindi tutte le schede sono scritte: la prima metà
  parte all'apertura con P0, che porta il sottomodulo; la seconda usa le
  funzioni di solid-space, e ogni suo pacchetto parte quando è unito il
  pacchetto di solid-space che gli serve. La facciata di `core` passa a
  solid-space l'unità del disegno in metri, da `INSUNITS` (ADR 0036); i
  riferimenti delle facciate prendono i valori geometrici dall'archivio dei
  casi di solid-space e verificano la traduzione, quelli dei comandi i comandi.
  I riferimenti con calcoli delicati di Tecnigrafo dei pacchetti di Claude li
  scrive Gemini 4 Argon, con l'etichetta nuova `agente:gemini-argon` e una
  sessione sua sullo stesso PC di Gemini 3.8 Flash
  ([GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md), B7).
  Il responsabile ha preparato in AutoCAD LT sei DXF di prova, da cui vengono i
  riferimenti dei comandi ([tappe/0.7/dxf-di-prova.md](tappe/0.7/dxf-di-prova.md)).
  Prepararli ha mostrato che negli script AutoCAD usa sequenze di domande
  diverse per alcuni comandi: Tecnigrafo le riconosce, insieme alla selezione
  scritta ([ADR 0032](adr/0032-richieste-di-oggetti-e-sequenze-degli-script.md)).
  Il responsabile sceglie, il 2026-10-28:
  - `TRIM` ed `EXTEND` nei due modi, rapido e standard;
  - snap a intersezione acceso per difetto;
  - `EXPLODE` che rifiuta le polilinee con quota o spessore;
  - criterio di chiusura riscritto per le entità a cui AutoCAD applica ogni
    comando.

  Entrano nella scheda l'idea [#61](https://github.com/Matleyx78/tecnigrafo/issues/61)
  (finestra chiusa trascinando), `Invio` alla prima domanda di `LINE` e `CIRCLE`
  tangente-tangente-raggio. Le opzioni di `PLINE` *Width*, *Halfwidth*, *Length*
  e le varianti dell'arco passano a dopo la 1.0, perché le larghezze non si
  disegnano ancora. L'idea [#62](https://github.com/Matleyx78/tecnigrafo/issues/62)
  resta per la tappa 0.9. La soglia dei tre punti allineati di `core` resta
  nella 0.7 e si sostituisce dopo con la regola di solid-space (ADR 0036,
  punto 7).
- **2026-10-29 — L'elenco dei casi in attesa.** Il responsabile scrive
  l'eccezione che già si applicava: `tests/verifica/in-attesa.txt` è l'unico
  file che più pacchetti toccano senza essere legati da "Dipende da"
  ([LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md)); la stessa eccezione è
  scritta in solid-space (Matleyx78/solid-space#30).
- **2026-10-31 — Claude Max, Copilot Pro e la quota di Gemini 4 Argon.** Il
  responsabile ha il piano Max di Claude e Copilot Pro, e la quota settimanale
  di Gemini 4 Argon basta a uno o due pacchetti di riferimenti. Decide, dalla
  tappa 0.8 (la 0.7 resta com'è):
  - Claude prende tutti i pacchetti impegnativi e la maggior parte dei medi, con
    Opus anche per i medi; può lavorare in più sessioni nello stesso momento con
    la sola etichetta `agente:claude` (`agente:claude-2` resta solo sulle issue
    già aperte);
  - Codex scrive i riferimenti con calcoli delicati dei pacchetti di Claude, in
    fascia forte, e fa i pacchetti facili e medi che il piano non dà a Claude;
  - Gemini 4 Argon non ha pacchetti nel piano: se ha quota, il responsabile gli
    passa un pacchetto di Codex cambiandone l'etichetta;
  - Copilot serve solo come revisione mirata delle pull request impegnative,
    chiesta dal responsabile; non prende pacchetti e non apre pull request.

  Regole in [LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md) ("Chi fa cosa",
  "Modello e impegno") e in [GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md) (B7,
  B9). Dalla stessa analisi nasce l'idea
  [#426](https://github.com/Matleyx78/tecnigrafo/issues/426): la CI controlla i
  riferimenti prima del merge.
- **2026-10-31 — La CI controlla i riferimenti prima del merge.** Il
  responsabile approva l'idea
  [#426](https://github.com/Matleyx78/tecnigrafo/issues/426) e la fa entrare
  fuori tappa, come miglioramento dei test ([ROADMAP.md](ROADMAP.md), "Cosa si
  può fare fuori dalla tappa aperta"). Le regole sono nell'[ADR
  0037](adr/0037-controllo-anticipato-dei-riferimenti.md), che il responsabile
  accetta lo stesso giorno; il lavoro in tre schede in
  [tappe/fuori-tappa/](tappe/fuori-tappa/): la forma dei casi e l'eco degli
  script ([F1](tappe/fuori-tappa/F1-forma-dei-casi.md), #430), la parte già
  verificabile degli script
  ([F2](tappe/fuori-tappa/F2-parte-gia-verificabile.md), #431) e delle domande
  ([F3](tappe/fuori-tappa/F3-domande-gia-verificabili.md), #432). Le richieste
  annunciate, terzo controllo dell'idea, si decidono con il piano della tappa
  0.8.
- **2026-10-31 — L'elenco dei casi in attesa diventa una cartella.** Il
  responsabile sostituisce `tests/verifica/in-attesa.txt` con
  `tests/verifica/in-attesa/`, un file per blocco di riferimenti
  (`0.7-R16.txt`): il pacchetto di riferimenti aggiunge il suo file e quello di
  lavoro lo cancella, quindi nessun file è condiviso e cade l'eccezione alla
  regola "Dipende da" scritta il 2026-10-29, perché con un file solo le pull
  request in parallelo andavano in conflitto una dopo l'altra. È la stessa
  decisione di solid-space (Matleyx78/solid-space#95). L'[ADR
  0011](adr/0011-modalita-di-controllo.md), punti 7 e 9, è corretto con una
  riga **Corretto:** e non sostituito; [AGENTS.md](../AGENTS.md),
  [LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md), `docs/verifica/` e i piani
  della tappa 0.7 lo seguono. La regola della CI (un caso in lista che passa fa
  fallire la CI) non cambia. Issue
  [#425](https://github.com/Matleyx78/tecnigrafo/issues/425).
- **2026-11-01 — Dipendenze verso solid-space e chiusura delle richieste.** Il
  2026-11-01 R14 (#356) e R22 (#372) della tappa 0.7 risultavano bloccate con
  tutti i loro pacchetti di solid-space già uniti: in "Dipende da" citavano
  ancora le richieste Matleyx78/solid-space#20–#23, che restano aperte fino
  alla fine, e la sostituzione con i pacchetti, prevista dal piano, non aveva
  un momento preciso. Il responsabile decide:
  - le richieste si sostituiscono con i pacchetti di solid-space appena si apre
    la tappa di solid-space, nel piano, nel testo delle issue e nelle relazioni
    «bloccata da» ([GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md), B6, passo 5;
    [RICHIESTE-A-SOLID-SPACE.md](RICHIESTE-A-SOLID-SPACE.md), punto 3). Per la
    0.7 è fatto lo stesso giorno, con la pull request
    [#449](https://github.com/Matleyx78/tecnigrafo/pull/449); le copie
    storiche #326–#329 sono chiuse;
  - una richiesta si chiude quando sono unite le issue di Tecnigrafo che usano
    per primi il pezzo nuovo, elencate nella colonna «Si chiude con» della
    tabella «Richieste a solid-space» del piano, perché il suo «quando è
    soddisfatta» si osserva nella CI di Tecnigrafo; non più quando sono uniti
    tutti i suoi pacchetti di solid-space (GUIDA-RESPONSABILE.md, B11 e B12;
    [tappe/0000-modello.md](tappe/0000-modello.md));
  - la riga «Sblocca:» delle pull request di solid-space resta un promemoria:
    fa fede "Dipende da";
  - lo script `scripts/dipendenze.py`, fuori tappa come strumento del
    responsabile, controlla e allinea le dipendenze tra piano, issue, relazioni
    e Project, e propone le sostituzioni
    ([F4](tappe/fuori-tappa/F4-dipendenze.md), #450).
- **2026-11-01 — Le schede seguono la revisione del contratto di solid-space.**
  Il responsabile porta in Tecnigrafo la decisione di
  [Matleyx78/solid-space#125](https://github.com/Matleyx78/solid-space/pull/125):
  appena gli ADR di valutazione sono accettati, il pacchetto `[X.Y-C]` di
  solid-space, di un agente diverso da chi ha scritto l'ADR (di norma Codex),
  controlla il contratto con la lista di `docs/CONTRATTI.md`. Per ogni buco
  apre una issue `contratto`; il responsabile decide e una sola pull request
  applica le decisioni. Senza buchi, basta il verbale e il responsabile chiude
  la revisione. Tecnigrafo scrive le schede che usano il contratto solo quando
  `[X.Y-C]` è chiusa, non alla sola accettazione delle valutazioni.
  - Non si prende un pacchetto, anche di riferimenti, se una issue `contratto`
    aperta in solid-space nomina nel titolo un'intestazione che usa.
  - Chi trova un buco si ferma prima di scrivere codice o casi, senza scegliere
    una risposta, e scrive nella issue del proprio pacchetto il testo della
    issue `contratto` da aprire: che cosa manca, un esempio con i dati, le
    scelte possibili. La apre il responsabile e decide lui.
  - Prima della pull request, chi sposta il sottomodulo controlla in
    `docs/DECISIONI.md` di solid-space e nelle intestazioni i cambiamenti dopo
    il commit di partenza della scheda: si adegua o si ferma.
  - Le pull request chiudono le issue con la parola chiave inglese
    `Closes #N`: «Chiude» non le chiude. Questa modifica delle regole non ha
    issue da chiudere.

  Corregge l'[ADR 0030](adr/0030-solid-space-kernel-di-tecnigrafo.md), punto 13
  e conseguenze, con una nuova riga **Corretto:**; aggiorna
  [AGENTS.md](../AGENTS.md), [GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md)
  (nuovo B3a, senza rinumerare B4–B12),
  [LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md),
  [tappe/0000-modello.md](tappe/0000-modello.md) e
  [RICHIESTE-A-SOLID-SPACE.md](RICHIESTE-A-SOLID-SPACE.md). La revisione
  `[X.Y-C]` vale dalla prossima tappa di solid-space; i blocchi e il controllo
  prima della pull request valgono subito, anche per i pacchetti rimasti della
  [tappa 0.7](tappe/0.7-modifiche.md), di cui si chiarisce il passaggio storico
  sulle schede scritte prima della revisione.
- **2026-11-01 — Raccordi, cerchi e spigoli oltre il dominio; curva parallela
  non rappresentabile.** Il responsabile porta nella tappa 0.7 due decisioni di
  solid-space prese dopo che le schede e i riferimenti R17, R19, R20 e R21
  erano scritti:
  - `fillet` e `tangentCircleNear` danno la diagnosi `outOfDomain` sul raggio
    (dato 2) anche quando il centro del cerchio, o lo spigolo del raggio 0,
    cade oltre `kMaxCoordinate`: due rette quasi parallele che si incontrano
    lontanissimo (Matleyx78/solid-space#66, #70, #122, #126; ADR 0011 di
    solid-space, righe **Corretto:**). Tecnigrafo lo tratta con il nuovo
    esito `CornerOutcome::OutOfDomain` in `fillet`, `filletSegments` e
    `circleTangentTangentRadius` (P19); `filletPolyline` lascia il vertice
    com'è e lo conta in `tooShort`. `FILLET` e `CIRCLE` *Ttr* scrivono
    `Lines are nearly parallel.` e non cambiano il disegno (P20). `CHAMFER` dà
    lo stesso esito e lo stesso messaggio quando `intersect` omette lo
    spigolo oltre il dominio (`omittedBeyondDomain`), distinto da `Lines are
    parallel.` (P21). Un raggio scritto dall'utente oltre `kMaxCoordinate`
    dà la stessa diagnosi, ma è un dato fuori dal dominio: la facciata lo
    riconosce prima di chiamare solid-space e dà `None` (ADR 0035, punto 23);
  - `offsetCurve` può dare `failed` per un arco quasi intero che i suoi
    estremi arrotondati e un bulge non rappresentano, e `offsetPolyline` ha il
    nuovo motivo `OffsetFailure::notRepresentable`
    (Matleyx78/solid-space#127). `failed` dà `Failed` anche per linea, arco e
    cerchio, dove il contratto non lo dà mai, perché un arco arriva a
    solid-space come `Arc`; per la polilinea non cambia niente. P17 aspetta
    però Matleyx78/solid-space#130 (0.2-P19, bulge ricostruito, riferimenti
    Matleyx78/solid-space#129): oggi `offsetCurve` sbaglia in silenzio sugli
    archi quasi interi, e R19 di solid-space può spostare di qualche ulp casi
    del suo archivio. In "Dipende da" di P17 la #130 prende il posto della
    Matleyx78/solid-space#63, che ne è una dipendenza. R17 (#362), già chiusa,
    non si riapre: i suoi casi non cambiano.

  Correggono l'[ADR 0035](adr/0035-taglio-offset-raccordi-unione.md), punti
  12–15, con una riga **Corretto:**; cambiano le schede
  [P17](tappe/0.7/P17-curva-parallela.md), [P19](tappe/0.7/P19-raccordi-core.md),
  [P20](tappe/0.7/P20-fillet.md) e [P21](tappe/0.7/P21-chamfer.md), il
  catalogo delle domande ([verifica/domande.md](verifica/domande.md), esito
  `out-of-domain`) e il piano della [tappa 0.7](tappe/0.7-modifiche.md) in
  "Modifiche al piano". I riferimenti già uniti non cambiano.
- **2026-11-01 — Buchi nelle schede e revisione delle interfacce.** Gemella
  della decisione di solid-space dello stesso giorno
  (Matleyx78/solid-space#134), dopo che due pacchetti di Codex si sono fermati
  su un buco: R19 di solid-space (Matleyx78/solid-space#132) e P15 qui (#359).
  Il meccanismo di arresto ha funzionato; il problema è a monte, e il buco di
  P15 non sta nel contratto di solid-space ma nella scheda: `intersect` e
  `cutsAlong` decidono esattamente quali tagli sono distinti e il loro ordine,
  ma `partOf` riceve solo punti e stazioni arrotondati. È il nuovo punto 11
  della lista di
  [CONTRATTI.md di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/CONTRATTI.md),
  che con il punto 10 (scelte libere entro un errore) vale anche per le
  interfacce di Tecnigrafo. Da qui:
  - **Buco nella scheda.** Quando il contratto di solid-space determina la
    risposta ma un'interfaccia di Tecnigrafo no (intestazione, ADR e scheda
    non la determinano, o si contraddicono), l'agente si ferma come per un
    buco nel contratto, prima di scrivere codice o casi e senza scegliere, e
    scrive nella issue del pacchetto che cosa manca, un esempio e le scelte
    possibili. Nessuna issue in solid-space: decide il responsabile, qui, e la
    scheda si corregge prima di riprendere il pacchetto.
  - **Revisione delle interfacce.** Le schede che introducono tipi o funzioni
    nuove in `core` si controllano con la lista, punti 1–11, prima che i loro
    pacchetti partano: un pacchetto di revisione nella tabella, di un agente
    diverso da chi ha scritto le schede (di norma Codex), da cui quei pacchetti
    dipendono. Nella tappa 0.7 è P25 (#464), per le schede P15–P23, a partire
    da `curve_parts.hpp` di P15.
  - **Correzioni del contratto di solid-space.** Una sua pull request con
    **Revisione del contratto: da fare** si unisce solo dopo il verbale della
    revisione, anche quella che applica le decisioni di un pacchetto
    `[X.Y-C]`.

  Il buco della #359 resta aperto: lo decide il responsabile a parte. Cambiano
  [AGENTS.md](../AGENTS.md) ("Se serve qualcosa a solid-space" e "Lavoro a
  lotti"), [LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md),
  [GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md) (A3, B1, B3a, B4 e C),
  [tappe/0000-modello.md](tappe/0000-modello.md) e il piano della
  [tappa 0.7](tappe/0.7-modifiche.md) in "Modifiche al piano", con la nuova
  scheda [P25](tappe/0.7/P25-revisione-interfacce.md) e la dipendenza da P25
  nelle schede P15–P23. Nessun ADR cambia.
- **2026-11-01 — Buchi delle schede P15–P23: le decisioni.** Il responsabile
  decide il buco di P15 (#359) e i diciotto buchi B1–B18 del verbale della
  revisione delle interfacce (P25, #464), una decisione per commento, sempre
  con la scelta A. Tutti restano in Tecnigrafo: nessuna richiesta a
  solid-space, perché il contratto determina già le risposte.
  - [#359](https://github.com/Matleyx78/tecnigrafo/issues/359#issuecomment-6563748188), P15: `partOf` non deduce niente da punti e stazioni
    arrotondati. Lo stesso posto e il passaggio per l'inizio (vertice 0, angolo
    0) li decide il chiamante, che li ha esatti: dalla lista di
    `HostCuts::cuts` per `TRIM` ed `EXTEND`, dalla costruzione per `FILLET` e
    `CHAMFER`; `partOf` li riceve con un'indicazione esplicita
    (`PartCourse`).
  - [B1](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563748337), P15: gli estremi nuovi sono esattamente i punti ricevuti solo
    per linee e vertici di polilinea; un arco ha gli angoli di `atan2`, entro
    l'errore. Se i due angoli di un arco (o i due vertici di un segmento
    curvo) coincidono, il pezzo corto è vuoto e quello lungo non
    rappresentabile, mai un cerchio: `partOf` ha tre esiti, e nei comandi
    «non rappresentabile» vuol dire operazione non riuscita (ADR 0035, punto
    23). Come Matleyx78/solid-space#132 e #148.
  - [B2](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563748494), P15, P16, P19, P21: il prolungamento è una funzione distinta,
    `extendTo`, che per l'inizio di un arco percorre il cerchio all'indietro
    fino a un taglio `AfterEnd`; il chiamante sceglie fra le due funzioni
    guardando la `Location`.
  - [B3](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563748656), P15, P16: primo e ultimo segmento di una polilinea aperta sono i
    non puntiformi, come in P14; i vertici puntiformi all'estremo seguono il
    nuovo estremo e conservano gli altri dati.
  - [B4](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563765170), P16: un pezzo di polilinea è degenere quando lo sono tutti i
    suoi segmenti, ciascuno con `isDegenerate` del segmento.
  - [B5](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563774381), P17, P18: quando `sideOf` non dà un lato per un'entità che non è
    un testo, l'esito è `Failed`; `NoSide` resta per `Side::On`.
  - [B6](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563795446), P19, P20, P21: *Trim* vale solo fra entità distinte; sui
    segmenti di una polilinea e con *Polyline* la polilinea cambia sempre. Da
    confermare con una prova in AutoCAD prima di P20 (smentita: rivista il
    2026-11-02, vedi la decisione di quel giorno).
  - [B7](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563795913), P19: le tangenti a una polilinea vanno per segmento, un vertice
    comune compare una volta sola, sul segmento che segue, e un segmento
    rifiutato non toglie i punti degli altri.
  - [B8](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563818910), P21: con *Angle* la retta parte dal primo punto verso lo
    spigolo, ruotata dell'angolo verso la parte tenuta della seconda linea;
    una sola distanza zero dà `None`; precondizione in `core` sui valori, e
    messaggio di AutoCAD in `CHAMFER`.
  - [B9](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563819053), P21: un clic proiettato esattamente sullo spigolo dà
    `AmbiguousPick`.
  - [B10](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563871532), P22: con i due estremi di una candidata coincidenti con la
    catena vince il suo inizio.
  - [B11](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563871709), P22, P23: archi dello stesso cerchio danno il cerchio meno il
    vuoto più grande, confrontando gli angoli memorizzati. Da confermare con
    una prova in AutoCAD prima di P22 (smentita: rivista il 2026-11-02, vedi la
    decisione di quel giorno).
  - [B12](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563871873), P22: la polilinea unita scrive nei vertici le larghezze
    effettive e prende dalla sorgente la generazione del tipo di linea.
  - [B13](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563872048), P22: la coincidenza si decide sugli estremi degli archi come
    li calcola Tecnigrafo, con esito libero nella fascia dell'errore, come
    Matleyx78/solid-space#152.
  - [B14](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563795579), P19, P20, P21: con il taglio attivo un `first` o `second`
    vuoto con `Done` cancella l'entità, nella stessa operazione.
  - [B15](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563795747), P19, P21: `filletPolyline` e `chamferPolyline` visitano i
    vertici originali in ordine, ognuno sulla polilinea già modificata.
  - [B16](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563871203), P22, P23: una linea o un arco nascono solo se tutte le entità
    sono linee allineate o archi del cerchio della sorgente; altrimenti la
    catena. Da confermare con una prova in AutoCAD prima di P22.
  - [B17](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563871378), P22: la catena si ferma quando si chiude.
  - [B18](https://github.com/Matleyx78/tecnigrafo/issues/464#issuecomment-6563765305), P16: con `HostCuts::complete` falso e nessun taglio,
    `TRIM` ed `EXTEND` non riescono nei due modi e l'oggetto resta; con dei
    tagli si usano.

  Correggono l'[ADR 0035](adr/0035-taglio-offset-raccordi-unione.md), punti
  5, 6, 13, 15, 17 e 18, con una riga **Corretto:**; cambiano le schede
  [P15](tappe/0.7/P15-snap-intersezione.md)–[P23](tappe/0.7/P23-join.md), il
  catalogo delle domande ([verifica/domande.md](verifica/domande.md):
  `offset`, `fillet`, `tangents`, `chamfer` e `join`),
  [dxf-di-prova.md](tappe/0.7/dxf-di-prova.md) ("Che cosa resta da
  controllare", punti 4–6) e il piano della [tappa 0.7](tappe/0.7-modifiche.md)
  in "Modifiche al piano". P25 (#464) si chiude; P15–P23 si riprendono dopo il
  merge.
- **2026-11-02 — B6 e B11 riviste dopo le prove in AutoCAD.** Le prove a mano
  del giorno ([#467](https://github.com/Matleyx78/tecnigrafo/issues/467),
  [dxf-di-prova.md](tappe/0.7/dxf-di-prova.md), punti 4 e 5) hanno smentito due
  decisioni del 2026-11-01 sui buchi del verbale di P25
  ([#464](https://github.com/Matleyx78/tecnigrafo/issues/464)): B6 e B11. Il
  responsabile le rivede ([#468](https://github.com/Matleyx78/tecnigrafo/issues/468))
  scegliendo per tutte e due la **strada A, come AutoCAD**. Restano in
  Tecnigrafo: nessuna richiesta a solid-space.
  - **B6**, P19, P20, P21: *Trim No* vale anche per le polilinee. Con
    `TRIMMODE` 0 AutoCAD lascia la polilinea com'è e il raccordo o lo smusso
    nasce come entità a sé, in tutti e quattro i casi provati (`FILLET` e
    `CHAMFER`, sui due segmenti di una polilinea e con *Polilinea*).
    `filletSegments`, `filletPolyline`, `chamferSegments` e `chamferPolyline`
    ricevono di nuovo `trim`; con *Trim No* la polilinea resta invariata e la
    geometria nuova va in `added`, e per questo `PolylineCorners` ha un elenco
    di entità aggiunte; con *Trim No* ogni vertice si giudica sui segmenti
    originali, perché la polilinea non cambia (la visita di B15 su una
    polilinea che non si modifica); le proprietà dell'arco o della linea
    nuova sono quelle della polilinea (ADR 0035, punto 16: la prima entità
    scelta, che qui è la stessa).
  - **B11**, P22, P23: gli archi dello stesso cerchio si coprono come AutoCAD
    (punto 5: sorgente 0°→90° e arco 270°→45°). Ogni arco si misura in senso
    antiorario dall'inizio della sorgente, da `a` (il suo inizio meno l'inizio
    della sorgente, in [0, 2π)) fino ad `a` più la sua ampiezza, sugli angoli
    memorizzati; il risultato va dall'inizio della sorgente al più lontano di
    questi estremi, in `join` e in `joinToSource`. Se il più lontano arriva al
    giro intero (2π o oltre), gli archi formano un cerchio: `join` lo dice con
    il campo `formsCircle` di `JoinResult` (la forma la fissa la scheda P22), e
    `JOIN` interattivo (P23) chiede `Arc segments combined form a circle.
    Convert to circle? [Yes/No] <Yes>:` (testo inglese, ADR
    0035, punto 22): con *Yes* il cerchio, con *No* niente si unisce e il
    disegno non cambia. *cLose* di `joinToSource` resta com'è. Decadono il
    vuoto più grande e il pareggio fra vuoti di B11; B13 resta dove la catena
    confronta estremi di archi. I casi degli archi di `join/linee-e-archi` (R22)
    danno lo stesso risultato con la regola nuova.
  - **Prova 7**, prima di P22: il responsabile approva la proposta di una prova
    in AutoCAD con due casi sullo stesso cerchio di centro 0,0 e raggio 10
    (sorgente 0°→90° con l'arco 200°→300°, che dà 0°→300°; con l'arco
    300°→30°, che chiede il cerchio) e della domanda del cerchio nella
    sequenza degli script. Se AutoCAD smentisce, B11 si rivede prima di P22.

  Correggono l'[ADR 0035](adr/0035-taglio-offset-raccordi-unione.md), punti 13,
  15 e 17–19, con una riga **Corretto:** (nessun codice unito attua i punti
  corretti); cambiano le schede [P19](tappe/0.7/P19-raccordi-core.md),
  [P20](tappe/0.7/P20-fillet.md) e [P21](tappe/0.7/P21-chamfer.md) (B6),
  [P22](tappe/0.7/P22-unione-core.md) e [P23](tappe/0.7/P23-join.md) (B11, e le
  loro "Regole della tappa", che danno per fatte le prove dei punti 4–6), il
  catalogo delle domande ([verifica/domande.md](verifica/domande.md): `fillet`,
  `chamfer` e `join`), [dxf-di-prova.md](tappe/0.7/dxf-di-prova.md) (la prova 7)
  e il piano della [tappa 0.7](tappe/0.7-modifiche.md) in "Modifiche al
  piano". P19–P21 si riprendono dopo il merge; P22 e P23 dopo il merge e dopo
  la prova 7.
- **2026-11-02 — Prova 7 in AutoCAD: la regola degli archi di B11 è confermata.**
  Il responsabile ha fatto la prova a mano proposta nella
  [#468](https://github.com/Matleyx78/tecnigrafo/issues/468)
  ([dxf-di-prova.md](tappe/0.7/dxf-di-prova.md), punto 7). Sullo stesso cerchio,
  con sorgente 0°→90°: l'arco 200°→300° dà l'arco 0°→300°, e l'arco 300°→30°
  chiede se convertire in cerchio (con «No» non unisce niente e non scrive
  messaggi; con «Sì» dà il cerchio). **La sequenza degli script fa la stessa
  domanda del cerchio**, con lo stesso messaggio finale: P23 la fa in tutte e
  due le sequenze, con *cLose* senza domanda. P22 e P23 non aspettano più
  nessuna prova. Cambiano l'[ADR 0035](adr/0035-taglio-offset-raccordi-unione.md)
  (punto 19 e le righe che aspettavano la prova), le schede
  [P22](tappe/0.7/P22-unione-core.md) e [P23](tappe/0.7/P23-join.md),
  [dxf-di-prova.md](tappe/0.7/dxf-di-prova.md) (l'esito e due script, in
  `dxf-di-prova/`) e il piano della [tappa 0.7](tappe/0.7-modifiche.md).

## 2026-11-02 — Testi inglesi dei messaggi (prova 3)

- Il responsabile chiude la prova 3 di [dxf-di-prova.md](tappe/0.7/dxf-di-prova.md):
  non c'è un AutoCAD inglese, e i messaggi di Tecnigrafo non devono ripetere
  AutoCAD parola per parola. Si traducono i messaggi osservati in italiano
  (compreso `<n> arcs joined and converted to circle`) e si scrivono nello
  stesso stile i pochi che nessuna prova ha mostrato; la tabella è nel punto 3
  di quel file. L'ADR 0035, punto 22, è corretto (nessun codice lo applica
  ancora). I pacchetti P5, P16, P18, P20, P21 e P23 non hanno più testi da
  controllare.
- **2026-11-02 — Un metodo per i buchi trovati dagli agenti.** P22
  ([#373](https://github.com/Matleyx78/tecnigrafo/issues/373)) si è fermato su
  quattro buchi dopo la revisione delle interfacce (P25,
  [#464](https://github.com/Matleyx78/tecnigrafo/issues/464)); due vengono
  dalle decisioni stesse: B10 vale solo quando la catena cresce dalla fine, e
  la regola di B11 rivista può dare un arco con angoli uguali. L'arresto
  funziona; mancava un controllo sulla correzione. Il responsabile fissa il
  metodo, in sei passi
  ([GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md), B10a): smistare i buchi
  (scheda, contratto, non si sa), decidere nella issue un buco per commento,
  una sola pull request di correzione, rilettura con la lista, merge,
  ripresa del pacchetto. Le cose nuove sono due:
  - **ogni decisione ha il suo esempio**, con la risposta scelta, nella scheda
    ("Test richiesti"), e una regola si scrive per tutti i casi che tocca; se
    la risposta si vede con una domanda del catalogo, un pacchetto di
    riferimenti con la lettera la mette in un caso;
  - **la correzione si rivede prima del merge**: la pull request comincia con
    **Revisione della correzione: da fare**, e un agente diverso da chi l'ha
    scritta (di norma Codex) rilegge le sole regole nuove o corrette con la
    lista di CONTRATTI.md di solid-space, più due domande (vale anche al
    contrario? che cosa succede quando il calcolo arriva esattamente al
    limite?), con un **Verbale della revisione della correzione**. Il
    responsabile unisce solo dopo il verbale (A3).

  Vale da subito, anche per la correzione dei buchi della #373. Cambiano
  [AGENTS.md](../AGENTS.md) ("Le correzioni delle schede si rivedono"),
  [GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md) (A3, tabella di B, B4, il
  nuovo B10a, C) e [LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md) (sezione
  5). Nessun ADR cambia.
- **2026-11-02 — Chi rivede una pull request può commentarla.** La prima
  rilettura con il metodo di B10a (Codex sulla
  [#476](https://github.com/Matleyx78/tecnigrafo/pull/476)) si è fermata: il
  controllo automatico dell'agente ha letto «non modificarla» come divieto
  anche dell'etichetta e dei commenti, cioè di tutto ciò che la revisione deve
  scrivere. Le frasi per la rilettura dicono ora che cosa si può fare
  (prendere in carico, commentare, togliere l'etichetta) e che cosa no
  (commit, cambi a file, ramo, titolo o descrizione). Cambiano
  [AGENTS.md](../AGENTS.md) ("Le correzioni delle schede si rivedono") e
  [GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md) (A3, frase per la revisione
  del contratto in solid-space; B10a, passo 4). Nessuna regola cambia nella
  sostanza.
- **2026-11-02 — Buchi della scheda P22: le decisioni.** P22
  ([#373](https://github.com/Matleyx78/tecnigrafo/issues/373#issuecomment-6576564686))
  si è fermato su quattro buchi. Il responsabile decide:
  1. **Verso quando la catena cresce dall'inizio: B.** Vince l'inizio della
     candidata, che diventa il vertice comune con la catena: dalla fine si
     aggiunge com'è, dall'inizio si gira. Con un solo estremo coincidente, il
     vertice comune è quello e la candidata si orienta allo stesso modo. B10
     resta, scritta per tutti e due i lati.
  2. **Polilinee chiuse: A.** Una polilinea chiusa diversa dalla sorgente non
     ha estremi liberi, non entra nella catena e si scarta.
  3. **Ordine degli estremi delle linee allineate: C.** L'ordine viene da
     solid-space, con una funzione nuova del contratto, come chiede l'ADR
     0035, punto 1. È un buco nel contratto:
     [Matleyx78/solid-space#158](https://github.com/Matleyx78/solid-space/issues/158),
     in cui il responsabile sceglie l'opzione 2 (dati i segmenti allineati,
     solid-space dà i due estremi del segmento unito, con i pareggi
     nell'ordine dei segmenti). P22 la cita in "Dipende da" e aspetta la pull
     request di solid-space che la applica.
  4. **Arco con angoli uguali: A.** Se `normalizeAngle(σ + il più lontano)`
     dà σ, gli archi formano un cerchio, con `formsCircle` vero, come se il
     più lontano fosse arrivato al giro intero.

  La rilettura di Codex (il
  [verbale](https://github.com/Matleyx78/tecnigrafo/pull/476#issuecomment-6577193793))
  ha trovato un buco nuovo nel punto 4,
  [B476-1](https://github.com/Matleyx78/tecnigrafo/pull/476#issuecomment-6577208775):
  il calcolo comprende la sorgente, quindi un arco sorgente quasi intero
  darebbe il cerchio anche da solo. Il responsabile sceglie **A**: serve almeno
  un altro arco che si unisca; con la sola sorgente il risultato è
  `std::nullopt`, la sorgente non cambia e non compare nessuna domanda.
  *cLose* resta l'eccezione.

  È la prima correzione con il metodo dello stesso giorno (B10a della guida):
  ogni decisione ha il suo esempio in "Test richiesti" della scheda, e la pull
  request si rivede con la lista prima del merge. Correggono
  l'[ADR 0035](adr/0035-taglio-offset-raccordi-unione.md), punto 17, con una
  riga **Corretto:**; cambiano la scheda [P22](tappe/0.7/P22-unione-core.md) e
  il piano della [tappa 0.7](tappe/0.7-modifiche.md) in "Modifiche al piano".
  Il catalogo delle domande e i riferimenti di R22 non cambiano: nessun caso
  cade nei quattro punti.
- **2026-11-03 — Operazione snellimento, passo 3: Tecnigrafo rimanda a
  solid-space.** Durante il congelamento
  ([#478](https://github.com/Matleyx78/tecnigrafo/issues/478)), dopo l'[ADR 0013
  di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/adr/0013-esatto-dove-serve.md)
  («Esatto dove serve») e i commenti delle sue intestazioni che lo seguono, il
  responsabile decide che i documenti di Tecnigrafo non ripetono più il
  contratto di solid-space: lo citano.
  - **Dove.** I 54 blocchi dell'[inventario di
    Codex](https://github.com/Matleyx78/tecnigrafo/issues/478#issuecomment-6579550558),
    negli ADR [0030](adr/0030-solid-space-kernel-di-tecnigrafo.md),
    [0035](adr/0035-taglio-offset-raccordi-unione.md) e
    [0036](adr/0036-tolleranze-di-tecnigrafo.md) e nelle schede
    [P15](tappe/0.7/P15-snap-intersezione.md)–[P22](tappe/0.7/P22-unione-core.md)
    e [P25](tappe/0.7/P25-revisione-interfacce.md), diventano un rimando
    all'intestazione (la funzione o il tipo), all'ADR di solid-space, a
    CONTRATTI.md o all'archivio dei casi. Le righe **Corretto:** dello 0035 che
    descrivevano solid-space diventano un rimando solo. Restano scritte per
    intero le regole di Tecnigrafo: comandi, messaggi, che cosa si tiene,
    l'ordine della catena di `JOIN`, la proiezione, i pixel, il confronto dei
    casi.
  - **Quale versione.** Un rimando vale nella versione dell'intestazione
    fissata dal sottomodulo, o in quella al cui commit la issue del pacchetto
    lo sposta (ADR 0030, punto 9); chi sposta il sottomodulo rilegge le
    intestazioni come dice AGENTS.md ("Quando fermarsi", punto 1).
  - **Le ripetizioni già diverse dal contratto** si correggono con il rimando:
    vale il contratto. Sono il lato di un arco orario (ADR 0035, punto 10,
    `side.hpp`), la grandezza M e il dominio degli errori (ADR 0036, contesto),
    il confronto dei casi (ADR 0036, punto 4: l'errore di un valore costruito
    e gli esiti liberi nelle fasce, dalla revisione della
    [#479](https://github.com/Matleyx78/tecnigrafo/pull/479)), i casi `failed`
    della curva parallela (P17) e l'attribuzione di B13 alla #152 (P22).
  - **Eccezione redazionale a [GOVERNANCE.md](../GOVERNANCE.md).** Il punto 1
    dello 0035, che P14 attua, e il punto 5 dello 0036 cambiano solo nella
    descrizione: il rimando la sostituisce, la regola resta identica. Il
    punto 4 dello 0036 invece si corregge (sopra), perché contraddiceva il
    contratto. I punti
    6–8 dello 0030, che P0 attua, non cambiano. Ogni ADR toccato ha una riga
    **Corretto:** con la data di oggi.
  - **La [PR #473](https://github.com/Matleyx78/tecnigrafo/pull/473) si chiude
    senza unirla.** Se ne tiene ciò che è di Tecnigrafo e serve ancora: il
    messaggio unico di `OutOfDomain` per `FILLET`, `CIRCLE` *Ttr* e `CHAMFER`,
    **`Result is beyond the drawing limits.`**, al posto di `Lines are nearly
    parallel.` (decisione del responsabile del 2026-11-02, nella chat di
    quella pull request), perché la diagnosi nasce da più costruzioni, non
    solo da rette quasi parallele; la dipendenza di P19 da
    [Matleyx78/solid-space#145](https://github.com/Matleyx78/solid-space/issues/145)
    (0.2-P20, dominio delle tangenze), al posto di #70, già unito; i due
    esempi nuovi dei test di P17 e P19 (un raggio costruito oltre 2^50, due
    parallele lontane). Si lasciano la riga **Corretto:** dello 0035, il
    commit `11108db` come punto di partenza delle schede, la dipendenza di
    P17 da #145 (dopo l'ADR 0013, 0.2-P20 non tocca più `offset.hpp`) e le
    ripetizioni del contratto corretto.
  - **Gli estremi degli archi in `JOIN`** (P22, B13): si prendono da
    `endpoints()` di `curves.hpp` di solid-space, sulla curva della
    traduzione di P14, come chiede il suo commento, e non da un coseno e un
    seno di Tecnigrafo. La scheda diceva «la stessa funzione usata altrove»;
    la fascia vicino al confine della tolleranza resta libera (ADR 0013 di
    solid-space, punto 4). Una diagnosi di `endpoints()`, e un estremo che
    `endpoints()` restituisce oltre `kMaxCoordinate` (possibile per dati
    validi, che `coincident` non accetta), seguono l'ADR 0035, punto 23: in
    `join` e in `joinToSource` un'entità diversa dalla sorgente non si unisce,
    non entra in `consumed` e conta tra le scartate; se è la sorgente, il
    risultato è `std::nullopt`. Il controllo vale per tutti e due gli estremi,
    per coordinate positive e negative e per ogni verso, prima di ogni
    chiamata a `coincident` (revisione della
    [#480](https://github.com/Matleyx78/tecnigrafo/pull/480), R480-1).
  - **P25** ([#464](https://github.com/Matleyx78/tecnigrafo/issues/464)) è
    chiusa dal 2026-11-01 e resta chiusa: la sua scheda rimanda ai punti 10 e
    11 di CONTRATTI.md invece di trascriverli. La rilettura di questa
    operazione la fa la revisione della correzione delle sue pull request,
    non una P25 riaperta.

  Cambiano gli ADR 0030, 0035 e 0036 (righe **Corretto:** del 2026-11-03), le
  schede P15–P22 e P25, il piano della [tappa 0.7](tappe/0.7-modifiche.md)
  ("Modifiche al piano" e la riga di P19), il catalogo delle domande
  ([verifica/domande.md](verifica/domande.md)) e la tabella dei messaggi di
  [dxf-di-prova.md](tappe/0.7/dxf-di-prova.md). La issue #363 (P17) è
  bloccata da Matleyx78/solid-space#130 invece che da #63; la #367 (P19) da
  #145 invece che da #70.
- **2026-11-03 — Operazione snellimento, passo 4: AGENTS.md diventa un nucleo.**
  Durante il congelamento
  ([#478](https://github.com/Matleyx78/tecnigrafo/issues/478)), come in
  solid-space, il responsabile decide che [AGENTS.md](../AGENTS.md) contiene
  solo un nucleo che ogni agente legge sempre, sotto le 1000 parole (dove si
  scrive, presa in carico, regole che non si possono violare, quando fermarsi,
  prima di dichiarare finito, commit e pull request), più una tabella
  "Se ... leggi anche ..." con segni oggettivi: titolo della issue, etichetta,
  cartelle o file toccati, ramo. Il resto delle regole sta in
  [agenti/](agenti/), con gli stessi otto nomi di file nei due repository:
  `pacchetto.md`, `riferimenti.md`, `revisione.md`, `lotti.md`,
  `contratto.md`, `altro-repository.md`, `comandi.md`, `chiusura.md`. Nessuna
  regola si perde: le sezioni conservano i titoli di prima, così i rimandi
  «AGENTS.md, "<titolo>"» degli altri documenti restano validi. `GEMINI.md`
  rimanda al nucleo e alla tabella e tiene solo le note proprie di Gemini.
  Tre regole nuove:
  - **Niente compilazione locale per documenti, commenti e riferimenti.** Una
    pull request che tocca solo documenti, commenti o casi di riferimento non
    si compila e non si eseguono i casi in locale: la verifica la fa la CI;
    `scripts/controlla.sh --solo formato` resta permesso. Per i riferimenti cade la
    possibilità di eseguire i casi in locale; la loro validità la dicono i
    controlli anticipati
    ([ADR 0037](adr/0037-controllo-anticipato-dei-riferimenti.md)).
  - **La fascia di una soglia non blocca.** In revisione, un caso che sta entro
    un errore dichiarato dal confine di `kMaxCoordinate` o da un'altra soglia
    del contratto si chiude dichiarando la fascia
    ([ADR 0013 di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/adr/0013-esatto-dove-serve.md),
    punto 4), senza bloccare il merge e senza decisione del responsabile: chi
    rivede lo segnala come non bloccante e l'autore scrive la fascia nella
    scheda nella stessa pull request, senza un altro giro.
  - **Buchi visibili e no anche nelle schede.** La regola dell'ADR 0013 di
    solid-space, punto 3, vale anche per i buchi delle schede di Tecnigrafo:
    un buco visibile (esito o diagnosi, numero o ordine delle entità, una
    coordinata oltre la tolleranza della regola) lo decide il responsabile;
    uno non visibile non ferma, lo sceglie chi implementa (la scelta più
    semplice), lo scrive nella scheda o nel commento, lo fissa con un test e
    lo segnala nella pull request.

  Cambiano [AGENTS.md](../AGENTS.md), `GEMINI.md` e i nuovi file di
  [agenti/](agenti/). `CLAUDE.md` non cambia; nessun ADR cambia.
- **2026-11-03 — Operazione snellimento: revisioni, aggiornamenti, regole di
  metodo.** A fine congelamento
  ([#478](https://github.com/Matleyx78/tecnigrafo/issues/478)) il responsabile
  decide, nella chat di coordinamento dell'operazione, tre regole di metodo:
  - **Il secondo giro di una revisione guarda solo il commit di correzione.**
    Se la correzione rimette un testo di `main` o fa esattamente ciò che il
    revisore ha chiesto, basta il controllo del responsabile, senza un altro
    giro.
  - **Una pull request si aggiorna su `main` con un merge.** Sempre «Update
    with merge commit» (o `gh pr update-branch <numero>`), mai il rebase.
  - **Le regole di metodo cambiano solo alla chiusura della tappa**, salvo un
    vero blocco: un lavoro che non può andare avanti con le regole attuali, e
    lo stabilisce il responsabile. Le proposte si raccolgono durante la tappa
    in una issue per tappa, «[X.Y] Proposte di metodo», con l'etichetta
    `proposta`, e si decidono nella pull request di chiusura.

  Cambia [GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md) (A3, punti 3 e 7;
  B10a, passo 4; B12), che nella stessa pull request si allinea anche alle
  decisioni dei passi 3 e 4. Nessun ADR cambia.

- **2026-11-03 — Revisione P15: angoli invertiti e identificativo dello snap.**
  Il responsabile decide A:a e B:a nella
  [#487](https://github.com/Matleyx78/tecnigrafo/pull/487#issuecomment-6609308810).
  In [P15](tappe/0.7/P15-snap-intersezione.md) l'inversione si tratta come
  l'uguaglianza di B1, con confronti esatti sugli angoli calcolati, senza
  tolleranza: ampiezza della parte maggiore dell'originale per un arco o un
  segmento curvo; inizio dopo la fine con `Direct`, prima con `AcrossStart`
  per un cerchio. `Empty` per il pezzo esatto corto, `NotRepresentable` per
  il lungo. In una parte di polilinea con più segmenti, il tratto curvo
  invertito prende bulge 0 conservando i punti ricevuti. In `extendTo` il
  nuovo angolo che oltrepassa l'altro estremo dà `NotRepresentable`
  (ampiezza diretta minore dell'originale), a inizio e fine, nei due versi
  dei segmenti curvi. I due esempi della revisione entrano nei test della
  scheda, insieme ai casi opposti. Per `findSnap`, il punto di una coppia
  porta il maggiore dei due identificativi; un'autointersezione porta
  quello della polilinea. Cambiano scheda P15, commenti delle interfacce,
  implementazione e test nella stessa PR; nessun ADR o riferimento cambia.

- **2026-11-03 — P15: correzione angolare minima, decisione C completa.**
  Il responsabile nella [#487](https://github.com/Matleyx78/tecnigrafo/pull/487#issuecomment-6611988842)
  sostituisce le regole caso per caso di **A:a e C:A**, compresa la parità,
  con una sola regola: quando gli angoli calcolati contraddicono `PartCourse`
  o il contenimento del pezzo esatto nell'arco originale, vince la correzione
  angolare minima fra collasso dei due angoli (B1) e riporto di uno o tutti e
  due gli angoli agli estremi originali, oppure al taglio 0/2π del cerchio
  dal lato richiesto da `PartCourse`. Si minimizza la somma degli spostamenti angolari circolari;
  confronti esatti sui valori calcolati, senza soglie; a parità prevale
  l'inizio originale, poi quello del pezzo. Vale per `Arc`, cerchio con
  `Direct` e `AcrossStart`, segmenti curvi nei due versi ed `extendTo`:
  per il prolungamento l'intervallo consentito è il complemento dell'arco,
  con scelta fra prolungamento minimo e chiusura non rappresentabile, sempre
  preferendo l'inizio originale in parità. I casi nuovi della stessa classe
  si risolvono con questa regola. Restano B1 per il collasso e B:a per lo
  snap. Cambiano nella stessa PR implementazione, commenti di `partOf` ed
  `extendTo`, [scheda P15](tappe/0.7/P15-snap-intersezione.md) con esempi e
  test; nessun ADR, riferimento o sottomodulo cambia.

- **2026-11-03 — P15, terzo verbale: fascia del cerchio al taglio 0/2π.**
  Il responsabile [sceglie a](https://github.com/Matleyx78/tecnigrafo/pull/487#issuecomment-6613739609)
  sul punto 1 del [terzo verbale](https://github.com/Matleyx78/tecnigrafo/pull/487#issuecomment-6613603556).
  Quando i due posti esatti di un cerchio stanno entro l'errore dichiarato
  dal taglio 0/2π, da lati opposti, l'esito della correzione angolare minima
  è libero e deterministico, e può essere il pezzo opposto a quello esatto,
  sia con `Direct` sia con `AcrossStart`: è una fascia ai sensi dell'[ADR
  0013 di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/adr/0013-esatto-dove-serve.md),
  punto 4. Su `Circle{{0,0},5}`, `Direct` da `(5,-1e-14)` a `(5,1e-14)` dà
  `Done`, arco 0→circa 2e-15 radianti; scambiando i punti, `AcrossStart` dà
  `Done`, arco circa 2e-15→0. Il test fissa questi esiti dentro la fascia,
  non quelli esatti. Il punto 2 allinea la formulazione della decisione C:
  si riportano **uno o tutti e due gli angoli**, come fa già `correctAngles`
  e come fissa `MinimumCorrectionKeepsAlmostTheWholeOriginalArc`.
  Cambiano commento di `partOf`, scheda P15, questa voce e test; algoritmo,
  metrica e spareggi (punto 3), ADR, riferimenti e sottomodulo restano invariati.

- **2026-11-04 — P22: `isStraight` sul segmento d'ingresso.** Codex si è
  fermato su P22 ([#373](https://github.com/Matleyx78/tecnigrafo/issues/373#issuecomment-6627971604))
  perché la scheda non diceva su quale corda chiedere `isStraight` quando un
  estremo del segmento si sposta sul vertice comune («nel punto dell'entità che
  segue»): la freccia, |bulge| · corda / 2, cambia con la corda. Il
  responsabile sceglie **A**: decide il segmento com'è nella sua entità, con
  gli estremi e il bulge con cui entra nella catena (girato se l'entità si
  gira), prima dello spostamento, anche alla chiusura; dalla fine e
  dall'inizio, in `join` e in `joinToSource`, nelle due unità. Nell'esempio di
  Codex, in millimetri, il segmento (0,0)→(1e-7,0) con bulge 10 ha freccia
  5e-7 e diventa dritto, anche se con il vertice comune (1.05e-6,0) la
  freccia sarebbe 5.25e-6. Cambiano la scheda [P22](tappe/0.7/P22-unione-core.md)
  e il piano della [tappa 0.7](tappe/0.7-modifiche.md) in "Modifiche al
  piano"; nessun ADR cambia (l'ADR 0035, punto 17, non dice su quale corda si
  decide). La decisione cambia una risposta della domanda `join`, quindi si
  aggiunge R22b (Gemini) e P22 dipende anche da lei (guida, B10a, passo 5).

  Sulla revisione della correzione ([#492](https://github.com/Matleyx78/tecnigrafo/pull/492#issuecomment-6629266301)):
  - **R492-1:** un ARC nella catena si tratta come il suo segmento, con gli
    estremi di `endpoints()` e il bulge della sua ampiezza, e `isStraight`
    decide su quello, com'è nella sua entità, con la stessa regola dei
    segmenti di polilinea;
  - **R492-2:** non è una decisione nuova, vale l'ADR 0035, punto 23. Il
    pezzo costruito, con il vertice comune e il bulge deciso in ingresso, si
    controlla; se solid-space lo rifiuta, la candidata non si unisce e conta
    tra le scartate (con una diagnosi sulla sorgente, `std::nullopt`), come
    per R480-1.
  - **R492-3 e R492-4** ([decisione del responsabile](https://github.com/Matleyx78/tecnigrafo/pull/492#issuecomment-6630178016),
    applicazioni di regole che esistono): il pezzo che lo spostamento sul
    vertice comune riduce esattamente a un punto si toglie con i suoi dati, e
    gli altri conservano i loro (ADR 0036, punto 5; scelta C); un ARC che
    solid-space legge come giro intero è un cerchio, non ha estremi liberi e
    non si unisce, come un CIRCLE (scelta A);
  - **fascia del segmento di un ARC** (punto 10 del secondo verbale, non
    bloccante, senza decisione del responsabile; guida, «La fascia di una
    soglia»): quando costruzioni lecite degli estremi e del bulge danno frecce
    dai due lati di epsilon, l'esito di `isStraight` è libero e
    deterministico, e nessun riferimento lo impone.

- **2026-11-04 — Procedura «SITUAZIONE GENERALE».** Quando il responsabile
  scrive «SITUAZIONE GENERALE», l'agente segue la
  [procedura](agenti/situazione-generale.md) e consulta in sola lettura
  Tecnigrafo e solid-space. Il riepilogo indica lo stato dei lavori, che cosa
  li blocca e quali azioni del responsabile possono sbloccarli.

- **2026-11-04 — P19: parte conservata dal raccordo (B2 della
  [#367](https://github.com/Matleyx78/tecnigrafo/issues/367)).**
  Con *Trim* attivo solid-space indica, per ciascuna curva aperta, la parte
  da tenere o l'estremo da prolungare. La issue `contratto`
  [Matleyx78/solid-space#184](https://github.com/Matleyx78/solid-space/issues/184) è decisa e la
  [Matleyx78/solid-space#185](https://github.com/Matleyx78/solid-space/pull/185) la scrive nel contratto: le
  regole sono nel commento di `fillet` in `tangency.hpp` (regola 5, `KeptPart`,
  `Fillet::keepFirst` e `Fillet::keepSecond`) e qui non si ripetono. P19
  dipende da [Matleyx78/solid-space#190](https://github.com/Matleyx78/solid-space/issues/190)
  (0.2-P22), che le realizza, con i riferimenti Matleyx78/solid-space#189
  (0.2-R22). Cambiano la scheda [P19](tappe/0.7/P19-raccordi-core.md) e il
  piano della [tappa 0.7](tappe/0.7-modifiche.md) in "Modifiche al piano".

  Sull'esito `radiusTooLarge` di `fillet`, deciso nella
  [Matleyx78/solid-space#187](https://github.com/Matleyx78/solid-space/issues/187)
  ([decisione del responsabile](https://github.com/Matleyx78/tecnigrafo/pull/494#issuecomment-6632305280)
  sul buco segnalato nella #494): in Tecnigrafo diventa un esito nuovo,
  `CornerOutcome::RadiusTooLarge`, in `fillet` e `filletSegments`; `FILLET`
  scrive `Radius is too large.` e non cambia il disegno; `filletPolyline`
  lascia il vertice com'è e lo conta in `tooShort`, come gli altri esiti senza
  raccordo. Esempio: L1 (2,0)→(5,0), L2 (0,0)→(0,30), scelte in (3,0) e
  (0,20), raggio 10. Cambiano le schede P19 e [P20](tappe/0.7/P20-fillet.md)
  e la tabella dei messaggi di [dxf-di-prova.md](tappe/0.7/dxf-di-prova.md).

- **2026-11-04 — Che cosa blocca una revisione
  ([#489](https://github.com/Matleyx78/tecnigrafo/issues/489)).** Il revisore
  serve a portare il lavoro al merge, non a fermarlo: blocca solo un errore
  vero o una regola persa. Se una regola esistente risponde, la applica e va
  avanti; i dubbi di forma li scrive come non bloccanti. Prima di dichiarare un
  buco controlla se una regola esistente lo decide già (dati fuori dal dominio,
  [ADR 0035](adr/0035-taglio-offset-raccordi-unione.md), punto 23; pezzi
  degeneri, [ADR 0036](adr/0036-tolleranze-di-tecnigrafo.md), punto 5; fasce,
  ADR 0013 di solid-space, punto 4): se sì, lo scrive come applicazione di
  quella regola e non blocca il merge; con queste regole si trattano anche i
  dati privi di senso pratico (lunghezze sotto la tolleranza, ampiezze di un
  ulp). Una garanzia del contratto si verifica con i test, non con
  dimostrazioni matematiche: il revisore che teme un ramo non coperto chiede un
  test che lo raggiunga, non un lemma. La decisione toglie un blocco vero, che
  fermava P19 (#367); la stessa regola vale in solid-space. Cambia
  [agenti/revisione.md](agenti/revisione.md), "Che cosa blocca una revisione".

- **2026-11-04 — Prova di Copilot su una issue.** Il responsabile assegna a
  Copilot (cloud agent di GitHub Copilot Pro) una issue facile o media, per
  misurare quanti crediti IA consuma. È una prova, non cambia "Chi fa cosa" di
  [LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md) né la decisione del
  2026-10-31: se Copilot entrerà nel piano, lo si decide alla chiusura della
  tappa. Il suo ambiente è in `.github/workflows/copilot-setup-steps.yml`; le
  differenze dal nucleo (presa in carico, CI, `Assisted-by`) sono in
  `.github/copilot-instructions.md`.

- **2026-11-05 — Esiti di `FILLET` e `CHAMFER` non riusciti
  ([#507](https://github.com/Matleyx78/tecnigrafo/pull/507),
  [#508](https://github.com/Matleyx78/tecnigrafo/pull/508)).** Tre decisioni
  del responsabile sui casi limite di R20 e R21:
  - dopo un raccordo o uno smusso non riuscito (nessun raccordo, infiniti,
    punto ambiguo, entità non ammessa, raggio o distanza troppo grande, oltre
    il dominio) il comando finisce, senza modifiche; con *Multiple* torna la
    prima domanda. Esempio: due parallele, `CHAMFER` con i clic sulle due,
    `Lines are parallel.` e `Command:`;
  - una distanza di smusso, o la lunghezza, più lunga della parte tenuta della
    sua linea dà il messaggio di AutoCAD, `Chamfer distance too large.` (il
    testo della schermata di AutoCAD trovata nella revisione della #508), con un
    esito nuovo, `CornerOutcome::DistanceTooLarge`, in `chamfer` e
    `chamferSegments`; prima era `None`, con `Lines are parallel.`. Esempio:
    linee (200,0)→(210,0) e (200,0)→(200,10), clic in (205,0) e (200,5),
    distanze 15 e 15. Lo stesso con *Angle*, quando il secondo punto
    costruito cade dalla parte tenuta della seconda linea ma oltre la sua fine
    (decisione sulla [#508](https://github.com/Matleyx78/tecnigrafo/pull/508)):
    prima linea (0,0)→(10,0), seconda (0,0)→(0,1), clic in (8,0) e (0,0.5),
    lunghezza 5 e angolo 45°, secondo punto in (0,5). Con una distanza zero e
    l'altra troppo lunga prevale invece B8, `None`, in tutti e due gli ordini
    (decisione sulla #508): le stesse linee con distanze 0 e 15;
  - in `CHAMFER` il valore predefinito della seconda distanza è la prima
    distanza appena scritta.

  Cambiano le schede [P19](tappe/0.7/P19-raccordi-core.md) (solo
  l'enumeratore), [P20](tappe/0.7/P20-fillet.md) e
  [P21](tappe/0.7/P21-chamfer.md), la tabella dei messaggi di
  [dxf-di-prova.md](tappe/0.7/dxf-di-prova.md), il catalogo delle
  [domande](verifica/domande.md) (esito `distance-too-large`) e il piano della
  [tappa 0.7](tappe/0.7-modifiche.md) in "Modifiche al piano".
- **2026-11-06 — P21, precedenza della prima lunghezza in Angle.** Nella
  [#525](https://github.com/Matleyx78/tecnigrafo/pull/525#issuecomment-6683170915)
  il responsabile conferma che una lunghezza maggiore della parte tenuta della
  prima linea dà `DistanceTooLarge` prima di cercare il secondo punto. Vale
  anche quando la seconda retta è parallela alla retta dello smusso o la
  interseca nello spigolo o dalla parte opposta. La
  [scheda P21](tappe/0.7/P21-chamfer.md) riporta la regola e l'esempio di test.

- **2026-11-06 — P23, opzione `cLose` di `JOIN` negli script.**
  Nella [#375](https://github.com/Matleyx78/tecnigrafo/issues/375#issuecomment-6684760832)
  il responsabile conferma che *cLose* converte l'arco senza domanda di
  conferma e resta disponibile dopo la scelta di altri archi: si ripete
  `Select arcs to join to source or [cLose]:` fino a Invio o alla scelta
  dell'opzione. Il messaggio è `Arc converted to circle.` se nessun altro
  arco è assorbito. Nella [#528](https://github.com/Matleyx78/tecnigrafo/pull/528#issuecomment-6685063558)
  il responsabile decide `<n> arcs joined and converted to circle` se
  *cLose* assorbe altri archi, contando la sorgente e gli archi assorbiti.
  In entrambi i casi si aggiunge il suffisso delle scartate quando serve,
  omettendo l'eventuale punto prima della virgola. Cambiano la [scheda P23](tappe/0.7/P23-join.md), la tabella dei
  messaggi delle [prove DXF](tappe/0.7/dxf-di-prova.md) e il
  [piano della tappa 0.7](tappe/0.7-modifiche.md).
- **2026-11-06 — P24, messaggi della tabella e fine dei comandi negli script.**
  Nella [#530](https://github.com/Matleyx78/tecnigrafo/pull/530#issuecomment-6689130590)
  il responsabile conferma ciò che fa il codice in due punti in cui i
  documenti erano rimasti indietro. `OFFSET` con distanza nulla o negativa
  scrive `Value must be positive and nonzero.`, come il raggio di `CIRCLE`
  *Ttr*, e *Ttr* senza cerchio possibile scrive `Circle does not exist.`: la
  tabella dei messaggi delle [prove DXF](tappe/0.7/dxf-di-prova.md) è corretta.
  Negli script di AutoCAD `FILLET` finisce dopo *Radius* e dopo *Trim*,
  `CHAMFER` dopo *Distance*, *Angle*, *Trim* e *mEthod*, come già dicono le
  schede [P20](tappe/0.7/P20-fillet.md) e [P21](tappe/0.7/P21-chamfer.md): la
  decisione completa la tabella del punto 8
  dell'[ADR 0032](adr/0032-richieste-di-oggetti-e-sequenze-degli-script.md), che
  nomina solo *Radius*, *Distance* e *Angle*; è corretta anche la tabella
  delle sequenze in [verifica/script.md](verifica/script.md). Il [manuale dei
  comandi](manuale/comandi.md) descrive tutti e due i punti.
- **2026-11-07 — La pausa tra le tappe e le decisioni della pausa dopo la 0.7.**
  Nella chat del 2026-11-07, dopo l'analisi delle issue aperte dei due
  repository, il responsabile decide:
  - **Immagini della CI.** I due progetti si fissano a `windows-2025-vs2026` e
    `macos-26`, con Linux `ubuntu-24.04`. È annullata la scelta della #526 del
    2026-11-06 (`windows-2025` e `macos-15`), che non considerava la decisione
    del 2026-11-05 di solid-space né la prova della sua #199 (sulle immagini
    precedenti il codice di solid-space non compila); in solid-space resta la
    decisione del 2026-11-05 sulle immagini più recenti. Lo applica il primo
    pacchetto della [tappa 0.7.5](tappe/0.7.5-correzione-di-rotta.md).
  - **La pausa tra le tappe.** La decisione del 2026-11-03 («le regole di
    metodo cambiano solo alla chiusura della tappa […] e si decidono nella pull
    request di chiusura») era scritta male. Si intende: chiuse le tappe, con
    tutto fermo, il responsabile decide le idee aperte, le proposte di metodo e
    le correzioni dei documenti; una pull request di soli documenti per
    repository le applica; solo dopo si apre la tappa successiva. La pull
    request di chiusura non decide più le proposte
    ([GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md), nuovo B13 e B12;
    [ROADMAP.md](ROADMAP.md), "Chiudere una tappa";
    [LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md), sezione 8). Durante la
    tappa le regole non cambiano, salvo un vero blocco, come prima.
  - **Idee.** Entrano nella tappa 0.7.5, di cui c'è ora la
    [scheda](tappe/0.7.5-correzione-di-rotta.md): l'allineamento della CI
    ([#521](https://github.com/Matleyx78/tecnigrafo/issues/521)), l'analisi dei
    pacchetti medi ([#442](https://github.com/Matleyx78/tecnigrafo/issues/442))
    e l'**interfaccia** ([#483](https://github.com/Matleyx78/tecnigrafo/issues/483)):
    compilato alla fine della 0.7.5, Tecnigrafo deve presentarsi praticamente
    come le schermate di riferimento della #483 ed essere pronto per gli
    ambienti (disegno, parti, assiemi), con documenti in schede e ambiente
    attivo che guida ribbon, menu e comandi: passando da un disegno a un file
    di parti cambiano ribbon, icone e menu, perché i comandi sono altri. Se si
    chiede un ambiente che il documento attivo non può ospitare, il documento
    resta aperto nella sua scheda e se ne apre o crea uno del tipo giusto in una
    scheda nuova, come in Inventor (strada A, scelta fra due); la richiesta di
    salvare compare solo quando un documento modificato si chiude davvero.
    Entra nella 0.7.5 anche l'immissione dinamica vicino al cursore che si vede
    nel riferimento visivo; restano fuori i testi in italiano (0.9), i comandi
    che non esistono ancora e le schede *Modello*/*Layout* (dopo la 1.0). Icone e voci si
    rifanno per tutti i comandi già esistenti, compresi quelli di modifica della
    0.7; le icone dei comandi nuovi le disegna la tappa che li porta, con le
    regole fissate. Il riferimento visivo è il mockup del raccoglitore privato
    del responsabile, che l'ADR della decisione visiva descrive per intero. Il
    tempo che serve non è un vincolo: cade la durata indicativa di circa 10
    giorni del 2026-11-06. I lavori della 0.7.5 che toccano solid-space si
    fanno fuori tappa, come la #202 di solid-space.
    L'autohide dei pannelli
    ([#534](https://github.com/Matleyx78/tecnigrafo/issues/534)) si analizza e
    si decide in quel lavoro. `PEDIT`
    ([#535](https://github.com/Matleyx78/tecnigrafo/issues/535)) entra nella
    tappa 0.8, nella sua [scheda](tappe/0.8-quote-retini-blocchi.md), perché
    nella 0.7.5 non c'è posto. La
    [#522](https://github.com/Matleyx78/tecnigrafo/issues/522) aspetta il parere
    di Codex, poi segue la scheda della 0.7.5. La
    [#62](https://github.com/Matleyx78/tecnigrafo/issues/62) resta fuori, per la
    0.9. La [#61](https://github.com/Matleyx78/tecnigrafo/issues/61) è fatta
    nella 0.7 (P12, #354) e si chiude.
  - **Proposte di metodo**
    ([#486](https://github.com/Matleyx78/tecnigrafo/issues/486) e
    Matleyx78/solid-space#169): si applicano tutte. Le voci comuni hanno lo
    stesso testo nei due repository:
    - una dipendenza da una pull request si scrive come la issue che quella
      pull request chiude ([LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md),
      sezione 1; [tappe/0000-modello.md](tappe/0000-modello.md));
    - prefissi `PT`/`RT`/`CT` per Tecnigrafo e `PS`/`RS`/`CS` per solid-space,
      dalla tappa 0.8, senza rinominare l'esistente; servono prima gli script e
      i controlli, adeguati da un pacchetto della 0.7.5, che quindi usa ancora
      `P`/`R`/`C` (LAVORO-IN-PARALLELO.md, "Come leggere i riferimenti");
    - prima di fermarsi per un dubbio anche chi realizza cerca le regole
      esistenti, come chi rivede ([AGENTS.md](../AGENTS.md), "Quando
      fermarsi");
    - chi rivede usa un modello diverso dall'autore, e chi scrive i riferimenti
      un modello diverso da chi realizza; pull request e verbali dicono il
      modello (AGENTS.md, "Commit e pull request"; LAVORO-IN-PARALLELO.md, "Chi
      fa cosa" e sezione 6; [agenti/revisione.md](agenti/revisione.md));
    - i riferimenti delicati (curve parallele, raccordi, intersezioni) a un
      agente di fascia forte, di norma Codex; a Gemini 3.8 Flash solo i
      riferimenti ordinari e dei comandi (LAVORO-IN-PARALLELO.md, "Modello e
      impegno"). Completa la regola del 2026-10-31;
    - chi trova riferimenti che gli sembrano sbagliati li guarda tutti e si
      ferma una volta sola, con un solo commento
      ([agenti/pacchetto.md](agenti/pacchetto.md)).

    Il responsabile aggiunge una regola solo di Tecnigrafo: una tappa che
    aggiunge comandi li porta anche nell'interfaccia (icona, voci di menu,
    ribbon e barre, scorciatoia), con un pacchetto di `app` e un criterio di
    chiusura che la PR di chiusura controlla, perché nella 0.7 i comandi di
    modifica sono rimasti fuori da menu e ribbon (LAVORO-IN-PARALLELO.md,
    "Comandi nell'interfaccia" e sezione 8; tappe/0000-modello.md; scheda della
    0.8).

    Le proposte che sono codice o CI diventano lavori della 0.7.5: correggere
    `scripts/ci-attendi.sh`; il commit del sottomodulo automatico e sicuro
    (scelta del 2026-11-06, che vale anche per «gestire il commit del
    sottomodulo» di solid-space); gli estremi degli archi con `endpoints()`
    di solid-space, con il commento dello snap alle intersezioni. In
    solid-space la promessa «Symmetric» di `intersection.hpp` si tiene.
  - **Documenti da sistemare.** Le issue
    [#500](https://github.com/Matleyx78/tecnigrafo/issues/500) e
    Matleyx78/solid-space#192 sono vuote: si chiudono senza correzioni.
  - **Una chat su due repository.** Per questa pausa il responsabile ha
    autorizzato la chat di Tecnigrafo a scrivere anche in solid-space
    (commenti, chiusura di issue, una pull request), in deroga ad
    [AGENTS.md](../AGENTS.md), "Dove puoi scrivere", che non cambia.

  La [#526](https://github.com/Matleyx78/tecnigrafo/issues/526) si chiude: la
  sostituisce la scheda della tappa 0.7.5.
- **2026-11-07 — Decisioni del piano della tappa 0.7.5.** Nella chat del piano
  ([#537](https://github.com/Matleyx78/tecnigrafo/pull/537)) il responsabile
  decide:
  - **F5 fuori tappa**: gli strumenti accettano le tappe con tre numeri prima
    che la 0.7.5 si apra ([fuori-tappa/F5](tappe/fuori-tappa/F5-tappe-con-tre-numeri.md)).
  - **Attributi dei blocchi nella 0.8**, al livello (b) della
    [#522](https://github.com/Matleyx78/tecnigrafo/issues/522): `ATTDEF` e
    `ATTRIB` letti, rappresentati nel modello e riscritti, senza comandi per
    crearli o modificarli; le operazioni sugli inserimenti li tengono coerenti
    (spostare, copiare, cancellare ed esplodere un `INSERT` porta con sé i suoi
    `ATTRIB`, con handle nuovi sulle copie e un solo passo di annulla); le
    varianti non gestite si conservano e le operazioni che non le terrebbero
    coerenti si rifiutano. Chi prepara il piano della 0.8 legge anche la
    [#538](https://github.com/Matleyx78/tecnigrafo/issues/538), la prima
    analisi dei blocchi dell'elettrico. Cambia la
    [scheda della 0.8](tappe/0.8-quote-retini-blocchi.md).
  - **Richieste dei retini**: non si aprono ora, ma con il piano della 0.8,
    dopo la chiusura della 0.7.5 e la pausa, perché le valuti e le realizzi la
    tappa di solid-space che corrisponde alla 0.8; i loro testi sono in un commento della
    [#576](https://github.com/Matleyx78/tecnigrafo/issues/576).
  - **Revisione delle interfacce delle schede P24–P31** (0.7.5-P23), anche se
    non toccano `core`.
  - **Icone contate a coppie**: nei pacchetti delle icone un'icona a 16 e 32 px
    conta come un file per la misura del pacchetto.

  - **Modello della quota nella 0.8**: la quota della 0.8 è solo
    un'annotazione, ma il suo modello tiene separate tre cose, perché possa
    diventare associativa e, negli schizzi, un vincolo che comanda senza rifarla:
    come si mostra (stile, testo, frecce, posizione), che cosa misura (oggi
    punti di definizione, domani riferimenti a entità) e chi decide il valore
    (oggi la misura, domani un vincolo). I dati DXF standard restano nel DXF,
    quelli propri in `extensions.json`; rigenerare la geometria della quota non
    cancella i dati sconosciuti (parere di Codex nella #522, punto 5). Lo scrive
    l'ADR delle entità composte della 0.8.
  - **`NEW` e `OPEN` con i documenti in schede** (strada B, come AutoCAD): aprono
    sempre un documento nuovo, che diventa attivo, e non chiedono di salvare
    quello di prima, che resta aperto, anche se è un disegno appena creato e mai
    toccato (provato dal responsabile in AutoCAD LT il 2026-11-07: dopo *Nuovo*,
    *Apri* apre il file in un'altra scheda). Vale nel programma e negli script dei
    due livelli; il rapporto ha il campo `documents:` con più di un documento
    ([verifica/rapporto.md](verifica/rapporto.md)). I casi di verifica che
    cambiano, cioè tutti quelli che usano `NEW` o `OPEN`, si aggiornano con un
    pacchetto di riferimenti (0.7.5-R28b), prima del lavoro
    (0.7.5-P28b).
  - **Avvio sulla pagina *Start***, come AutoCAD: il programma parte senza
    documenti, e l'utente crea quello che gli serve fra i tipi registrati (oggi
    il disegno). Gli script partono come oggi da un disegno vuoto (0.7.5-P29).
  - **Pannelli che si nascondono da soli**
    ([#534](https://github.com/Matleyx78/tecnigrafo/issues/534)): sì, costruiti
    con Qt, senza librerie esterne (ADR 0009, punto 3): una puntina nella barra
    del titolo, la linguetta sul bordo, il riquadro sovrapposto dentro la
    finestra (0.7.5-P18). Il pacchetto di analisi 0.7.5-P17 si toglie.
- **2026-11-07 — Il piano della 0.8 dopo la chiusura della 0.7.5.** Il
  responsabile toglie dalla tappa 0.7.5 il pacchetto del piano della 0.8
  (0.7.5-P34, #576): il piano di una tappa si prepara dopo la chiusura della
  precedente e dopo la pausa (GUIDA-RESPONSABILE.md, B13 e B1), e lo scrive lui
  con Claude in chat. La 0.7.5 ne prepara le basi
  ([tappe/0.7.5-correzione-di-rotta.md](tappe/0.7.5-correzione-di-rotta.md),
  «Modifiche al piano»).
- **2026-11-07 — Qt 6.12.** Con le immagini nuove della CI (0.7.5-P1,
  [#579](https://github.com/Matleyx78/tecnigrafo/pull/579)) Qt 6.8.3 non
  collega su `macos-26`: l'SDK di macOS 26 non ha più il framework AGL, che la
  configurazione di Qt 6.8.3 aggiunge (QTBUG-137687). Il responsabile sceglie di
  passare alla versione stabile più recente, come per le immagini: **Qt 6.12.0
  su tutti e tre i sistemi, minima 6.12**. Su Windows aqtinstall 3.3.0 non
  installa Qt 6.11 e successive: finché non esce una versione pubblicata che lo
  fa, la CI usa aqtinstall da un commit fissato del suo ramo principale, con
  `py7zr` fissato. Scartate Qt 6.10.3 (serie chiusa, senza correzioni),
  l'aggiramento di AGL in CMake, un Xcode più vecchio e `macos-15`. Qt 6.12 si
  installa a parte anche su Debian 13. Lo scrive
  l'[ADR 0043](adr/0043-qt-6-12.md), che sostituisce in parte l'ADR 0028; lo
  applica 0.7.5-P1, la cui [scheda](tappe/0.7.5/P1-immagini-ci.md) è aggiornata.
- **2026-11-07 — Buchi delle schede P24–P31: le decisioni.** Il responsabile
  decide i buchi B1–B9 del verbale della revisione delle interfacce (0.7.5-P23,
  [#563](https://github.com/Matleyx78/tecnigrafo/issues/563)), una decisione per
  commento, letto anche con la revisione del verbale. Tutti restano in
  Tecnigrafo.
  - [B1](https://github.com/Matleyx78/tecnigrafo/issues/563#issuecomment-6711336484), P27: `U`, `UNDO` e `REDO` valgono in tutti gli ambienti, e
    `Invio` li ripete con la stessa regola; per questi nomi `environmentsOf`
    dà la lista vuota, che vuol dire «tutti gli ambienti».
  - [B2](https://github.com/Matleyx78/tecnigrafo/issues/563#issuecomment-6711336608), P28: il testo scritto e non ancora consegnato al runner (riga di
    comando e campi dell'immissione dinamica, con il campo attivo) è della
    sessione: si conserva lasciandola, torna tornandoci, anche da *Start*, e
    non arriva mai a un'altra sessione.
  - [B3](https://github.com/Matleyx78/tecnigrafo/issues/563#issuecomment-6711336738), P28b: un file è aperto al più in un documento; `SAVEAS`, `SAVE` e
    `QSAVE` rifiutano un nome aperto in un altro documento, prima della
    domanda di sostituzione, con `Cannot save <name>: it is open in another
    document.`
  - [B4](https://github.com/Matleyx78/tecnigrafo/issues/563#issuecomment-6711336858), P29: chiusa la scheda attiva diventa attiva quella a destra, se
    no quella a sinistra, se no *Start*; chiudere una scheda non attiva non
    cambia l'attiva.
  - [B5](https://github.com/Matleyx78/tecnigrafo/issues/563#issuecomment-6711336976), P29: chiudere la finestra chiude i documenti uno per uno,
    nell'ordine delle schede, come la crocetta di ciascuno; un *Cancel* o un
    salvataggio non riuscito ferma la chiusura, e i documenti già chiusi
    restano chiusi (ADR 0041, punto 3, come letto nella revisione del verbale).
  - [B6](https://github.com/Matleyx78/tecnigrafo/issues/563#issuecomment-6711337104), P30: si corregge la scheda secondo l'ADR 0041, punto 7, che
    resta com'è: il tipo di documento crea, apre e salva, e la cornice passa
    dal tipo. Per la misura del pacchetto il lavoro va in un pacchetto nuovo,
    [P30b](tappe/0.7.5/P30b-aprire-e-salvare-dal-tipo.md).
  - [B7](https://github.com/Matleyx78/tecnigrafo/issues/563#issuecomment-6711337203), P29, P30: un'azione ha gli ambienti in cui compare, con la lista
    vuota per «tutti» (le azioni globali), e un flag separato «richiede un
    documento»; niente «ambiente Start».
  - [B8](https://github.com/Matleyx78/tecnigrafo/issues/563#issuecomment-6711337347), P30, P31: l'ambiente scelto resta della sessione (ADR 0041,
    punto 1); che cosa succede con un comando in corso non si vede in questa
    tappa e lo sceglie chi implementa P31.
  - [B9](https://github.com/Matleyx78/tecnigrafo/issues/563#issuecomment-6711337477), P30, P31: l'indicatore dell'ambiente resta anche con *Start*,
    senza ambiente spuntato, e il suo menu funziona.

  Le schede si correggono anche con R1 (P24, P28b: il file e i recenti dopo
  `OPEN`) e con le note N1–N4 del verbale e della revisione, che non chiedono
  decisioni. Cambiano le schede [P24](tappe/0.7.5/P24-ciclo-di-vita-del-file.md),
  [P25](tappe/0.7.5/P25-tabelle.md),
  [P26](tappe/0.7.5/P26-protocollo-dei-comandi.md),
  [P27](tappe/0.7.5/P27-ambienti-nei-comandi.md),
  [P28](tappe/0.7.5/P28-sessione-per-documento.md),
  [P28b](tappe/0.7.5/P28b-new-e-open.md),
  [P29](tappe/0.7.5/P29-schede-e-pagina-iniziale.md),
  [P30](tappe/0.7.5/P30-ambiente-attivo-e-tipi.md) e
  [P31](tappe/0.7.5/P31-ambiente-non-ospitato.md), nasce P30b, e il piano della
  [tappa 0.7.5](tappe/0.7.5-correzione-di-rotta.md) lo scrive in "Modifiche al
  piano". Nessun ADR cambia. P23 (#563) si chiude.
- **2026-11-08 — Test e CI più rapidi: P35 e P36.** Il responsabile aggiunge alla
  [tappa 0.7.5](tappe/0.7.5-correzione-di-rotta.md) due pacchetti:
  [P35](tappe/0.7.5/P35-icone-calcolate-una-volta.md), le icone colorate
  calcolate una volta per tema, con il limite di `app_widgets` riportato a un
  valore che ferma solo un blocco vero; e
  [P36](tappe/0.7.5/P36-tidy-e-ccache.md), il confronto giusto per scegliere
  il tidy nelle pull request e ccache nei job Linux. Decide:
  - **ccache ammesso nella CI**, nei job Linux: è uno strumento della CI, non
    una dipendenza del programma;
  - **un cambio di `.github/workflows/ci.yml` fa ancora il tidy completo**
    nella pull request, come oggi;
  - dividere `app_widgets` ed eseguire i test in parallelo si decide dopo, con
    i tempi misurati da P35 e P36.
- **2026-11-08 — Su Windows la CI usa le Qt ottimizzate: P37.** Il responsabile
  aggiunge alla [tappa 0.7.5](tappe/0.7.5-correzione-di-rotta.md)
  [P37](tappe/0.7.5/P37-windows-qt-ottimizzate.md): nel job Windows la build
  Debug resta Debug per il nostro codice, asserzioni comprese, ma si collega al
  runtime normale di MSVC e alle Qt ottimizzate, come già succede su Linux
  (diagnostica della [#599](https://github.com/Matleyx78/tecnigrafo/pull/599):
  `app_widgets` da 93,6 s a 8,17 s). Accetta di perdere su Windows i controlli
  del runtime di debug di MSVC e le asserzioni interne delle Qt: gli errori di
  memoria li cerca il job ASan su Linux. Dividere `app_widgets` non serve più;
  eseguire i test in parallelo si decide dopo P36, con i tempi del job ASan.
- **2026-11-08 — Test in parallelo nella CI: P38.** Con i tempi misurati dopo
  P36 e P37 il responsabile aggiunge alla
  [tappa 0.7.5](tappe/0.7.5-correzione-di-rotta.md)
  [P38](tappe/0.7.5/P38-test-in-parallelo.md). `ctest` si esegue in parallelo,
  con tanti processi quanti i processori della macchina, nella CI e in
  `scripts/controlla.sh`. I test non condividono più cartelle di lavoro fisse.
  Restano un processo per caso (`gtest_discover_tests`) e i `TIMEOUT` di oggi.
- **2026-11-08 — Confronto tra sistemi: eccezioni fino alle funzioni
  deterministiche.** Il primo giro del confronto tra sistemi
  ([0.7.5-P5](tappe/0.7.5/P5-confronto-e-controllo-incrociato.md),
  [ADR 0038](adr/0038-ci-dei-due-progetti.md), punto 5) trova 17 casi con le
  ultime cifre di alcuni numeri diverse tra Linux, Windows e macOS
  ([#546](https://github.com/Matleyx78/tecnigrafo/issues/546#issuecomment-6725181081)).
  Il responsabile sceglie di renderli identici, non di confrontarli con una
  tolleranza: solid-space fornirà funzioni trigonometriche deterministiche,
  uguali bit per bit su tutti i sistemi, e `core` le userà. Il lavoro si fa
  all'inizio della tappa 0.8 ([#620](https://github.com/Matleyx78/tecnigrafo/issues/620)).
  Fino ad allora i 17 casi sono eccezioni di
  [verifica/sistemi.md](verifica/sistemi.md), ognuna con il rimando alla #620;
  il confronto dà errore per un'eccezione il cui caso è già uguale su tutti i
  sistemi, così il pacchetto della 0.8 deve togliere le righe.
- **2026-11-08 — Analisi notturna con SonarQube Cloud
  ([#625](https://github.com/Matleyx78/tecnigrafo/issues/625)).** Il
  responsabile aggiunge a Tecnigrafo l'analisi di SonarQube Cloud già attiva in
  solid-space (sua decisione del 2026-11-03), fuori dai pacchetti della tappa.
  Si analizza solo il ramo `main`, ogni notte verso le 02:30 italiane (cron
  `47 1 * * *`, in UTC, mezz'ora dopo solid-space) e a mano con
  `workflow_dispatch`, nel workflow separato `.github/workflows/sonar.yml`, che
  non tocca `ci.yml` e non blocca le pull request. Nessuna analisi sulle pull
  request né sui push, nessuna copertura dei test per ora. L'azione
  `SonarSource/sonarqube-scan-action` è fissata a uno SHA preciso; il C++ si
  analizza dal `compile_commands.json` del preset `release`
  (`build/release/compile_commands.json`), senza Build Wrapper, con le Qt
  installate come nel job `linux-release`, così entra anche `app`. La
  configurazione sta in `sonar-project.properties`; solid-space
  (`third_party/**`) è escluso, perché ha la sua analisi. L'analisi automatica
  di Sonar è spenta e il token sta nel secret `SONAR_TOKEN`.
- **2026-11-10 — Pacchetti medi: le condizioni dell'analisi della #442 e le due
  misure.** Letta l'analisi di
  [0.7.5-P8](tappe/0.7.5/analisi-pacchetti-medi.md) (#549), il responsabile
  approva la raccomandazione «sì, con condizioni»: le condizioni 1–7 della
  sezione 5 e il modello di lavoro della sezione 3.9, «la fascia forte decide e
  controlla, la media realizza». In fascia forte restano i riferimenti con casi
  delicati, la revisione delle interfacce, i pacchetti che progettano
  un'interfaccia nuova e la revisione mirata delle pull request in fascia media
  che toccano parti delicate; va in fascia media il codice che traduce decisioni
  già scritte (nella scheda, nel contratto di solid-space o in un ADR) e coperte
  da riferimenti di fascia forte. Delle due varianti proposte per «Modello e
  impegno» vale la B.
  - **Quando valgono.** Dalla tappa 0.8. Le regole di metodo non cambiano a
    tappa aperta (2026-11-07, «La pausa tra le tappe»): il testo della sezione 6
    dell'analisi lo applica la pull request di documenti della pausa dopo la
    0.7.5, prima del piano della 0.8, che nasce già con le regole nuove.
  - **Riferimenti divisi per natura: ogni `RN` al suo `PN`.** La forma
    proposta dall'analisi (un solo pacchetto di riferimenti per tutte le parti
    di un pacchetto diviso, con un file di attesa per ogni pacchetto di lavoro)
    non si adotta: l'[ADR 0011](adr/0011-modalita-di-controllo.md), punto 7, e i
    nomi dei file che `tests/verifica/pending_list.cmake` accetta restano come
    sono. Ogni parte di un pacchetto diviso ha i suoi riferimenti; dove
    servono casi delicati e ordinari, si dividono in blocchi con la lettera
    (per esempio `RT14a` di fascia forte con i casi delicati e `RT14b` leggero
    con gli ordinari), come le regole di oggi già permettono. La pausa applica
    il punto «Riferimenti della stessa misura» in questa forma, non in quella
    della sezione 6 dell'analisi.
  - **Impegno registrato.** Da subito ogni pull request dichiara, nella sezione
    sull'uso dell'IA, strumento, modello e impegno: senza, la misura non si può
    fare (condizione 7). Il responsabile autorizza la riga nel modello di pull
    request in `.github/` ([AGENTS.md](../AGENTS.md), «Commit e pull request»;
    [GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md), A2). È un dato in più, non
    un cambio di metodo.
  - **Due misure.** Alla fine della 0.7.5 il pacchetto nuovo
    [0.7.5-P39](tappe/0.7.5/P39-misura-pacchetti.md) rende ripetibili gli
    script della sezione 7 dell'analisi e misura la tappa, quasi tutta di
    pacchetti medi. Alla fine della 0.8 l'ultimo pacchetto del suo piano rifà
    la misura con lo stesso script e propone la decisione definitiva: è un
    criterio di chiusura della [scheda della 0.8](tappe/0.8-quote-retini-blocchi.md).
    La qualità del codice impegnativo realizzato in fascia media è un'ipotesi
    finché la seconda misura non la conferma.
- **2026-11-10 — Icone a tratto da 1 px e correzioni della prova manuale
  (nuovo 0.7.5-P40).** Nella prova manuale della chiusura della 0.7.5
  ([#647](https://github.com/Matleyx78/tecnigrafo/pull/647)), su Debian sotto
  Wayland a scala 100%, i comportamenti passano e l'aspetto no: barra di
  accesso rapido a destra con la cornice del sistema, schede del ribbon più
  basse di *File*, riquadri dei pannelli a scomparsa che non si allargano,
  icone spesse e sfocate. Il responsabile decide:
  - **Tratto da 1 px.** Nelle due griglie, 16 e 32 px, il tratto è 1 px, con
    le linee orizzontali e verticali sulla mezzeria di un pixel
    (coordinata `n + 0,5`), così che coprano una riga o una colonna intera
    di pixel. Sostituisce il tratto dell'[ADR 0040](adr/0040-icone-a-ruoli.md),
    punto 3 (1,75 a 32 e 1,25 a 16), che resta scritto così com'è: fanno fede
    questa voce e [ICONE.md](ICONE.md). Il resto dell'ADR 0040 non cambia.
    Punti, tratteggi e margini seguono, come dice la scheda di P40.
  - **Un pacchetto solo, subito.** Le quattro correzioni e le icone
    ridisegnate sono un pacchetto unico,
    [0.7.5-P40](tappe/0.7.5/P40-correzioni-della-prova-manuale.md) (Claude,
    forte), anche se va oltre la quindicina di file
    ([LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md), «Preparare il piano»):
    le icone contano come un gruppo. La chiusura della 0.7.5 riprende dopo
    P40, con i punti 2, 4 e 7 della prova manuale ripetuti.
- **2026-11-11 — La pausa dopo la 0.7.5.** Nella chat del 2026-11-11, dopo
  l'analisi delle issue aperte dei due repository, il responsabile decide:
  - **Proposte di metodo**
    ([#600](https://github.com/Matleyx78/tecnigrafo/issues/600)), che si chiude:
    - *Galleria approvata*: non si adotta. L'interfaccia è migliorata molto e
      resta com'è; la grafica non deve frenare lo sviluppo, e la forma
      definitiva la darà una tappa dedicata prima degli installatori, con un
      metodo da trovare ([#655](https://github.com/Matleyx78/tecnigrafo/issues/655)).
    - *Regole della #442*: si applicano come deciso il 2026-11-10, anche in
      solid-space, con lo stesso testo per le voci comuni
      ([LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md), «Pacchetti leggeri» e
      «Modello e impegno»; [tappe/0000-modello.md](tappe/0000-modello.md),
      sezione 6; [tappe/0000-pacchetto.md](tappe/0000-pacchetto.md);
      [GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md), B1).
    - *Agenti*: dal 19 novembre Gemini (3.8 Flash e 4 Argon) e Copilot non ci
      sono più, e gli agenti sono Claude e Codex. Ogni pacchetto fa un giro a
      tre: un agente scrive i riferimenti, l'altro realizza il pacchetto, e
      chi ha scritto i riferimenti rivede la pull request (Codex, Claude, Codex
      oppure Claude, Codex, Claude), perché riferimenti fatti bene si sono
      dimostrati ciò che fa avanzare il lavoro. Riferimenti e revisioni si
      possono fare a lotti. La pull request di chiusura della tappa passa a
      Codex; i pacchetti facili seguono lo stesso giro. Le etichette
      `agente:gemini`, `agente:gemini-argon` e `agente:copilot` restano, ma non
      si assegnano; le istruzioni di Antigravity in
      [AMBIENTE-SVILUPPO.md](AMBIENTE-SVILUPPO.md) restano, segnate come non
      usate. I file di Copilot (`.github/copilot-instructions.md` e il workflow
      `copilot-setup-steps.yml`) si tolgono; l'[ADR 0043](adr/0043-qt-6-12.md),
      accettato, ne parla ancora, e fa fede questa voce.
    - *Codex che chiama `@claude` a fine pacchetto*: rimandata a quando anche
      Codex potrà prendere comandi dai commenti
      ([#656](https://github.com/Matleyx78/tecnigrafo/issues/656)).
  - **Idee per la 0.8** (nella [scheda](tappe/0.8-quote-retini-blocchi.md)):
    - *Tracciamento degli snap a oggetto*
      ([#653](https://github.com/Matleyx78/tecnigrafo/issues/653)): dentro
      acquisizione, guide orizzontali e verticali, incrocio di due guide e
      distanza scritta; fuori le guide polari dai punti acquisiti
      (`POLARMODE`), `TRACKPATH`, *Prolungamento* e *Parallelo*. Spento in un
      disegno nuovo; negli script il punto si acquisisce con una direttiva
      nuova, così `!move` non cambia significato.
    - *Funzioni trigonometriche deterministiche*
      ([#620](https://github.com/Matleyx78/tecnigrafo/issues/620)): sono
      quelle di `solid_space::robust`, che ha già `sinCos` e `atan2`, scritte
      senza librerie esterne. Un pacchetto all'inizio della 0.8 le usa al posto
      di `<cmath>` in `core`, `cmd` e `render`, e svuota le eccezioni; `tan`,
      `acos` e `hypot` si chiedono a `robust` con il piano, allo stesso modo.
    - *Blocchi, pensando all'elettrico*
      ([#538](https://github.com/Matleyx78/tecnigrafo/issues/538)): l'entità
      `SOLID` (diversa dal motivo SOLID dei retini) si legge, si disegna e si
      riscrive, insieme ai retini; `INSERT` inserisce un file DXF come blocco,
      come AutoCAD, perché le librerie di simboli sono un file per simbolo
      (anche in AutoCAD Electrical); un blocco con `ATTDEF` crea i suoi
      `ATTRIB` con i valori predefiniti, senza domande, come AutoCAD con
      `ATTREQ` = 0. La #538 resta aperta per l'elettrico dopo la 1.0.
    - *Errori e crash*
      ([#62](https://github.com/Matleyx78/tecnigrafo/issues/62)): nella 0.8 la
      traccia dello stack su Windows e l'avviso al riavvio dopo un crash; il
      resto nella 0.9.
  - **La 0.8 non si divide.** È densa, ma il piano cerca di far avanzare in
    parallelo il più possibile i flussi indipendenti; ed è la prima tappa con
    le regole nuove dei pacchetti, che una tappa densa mette meglio alla prova.
  - **Idee per la 0.9** (nella [scheda](tappe/0.9-stampa-e-distribuzione.md)):
    l'icona del programma
    ([#654](https://github.com/Matleyx78/tecnigrafo/issues/654)), dal disegno
    SVG del raccoglitore grafico, senza versione, con licenza CC0 e versioni
    semplificate per le misure piccole (l'immagine JPG non si usa); la parte
    generale della segnalazione di errori e crash (#62, ADR 0010).
  - **Altre idee.** La
    [#522](https://github.com/Matleyx78/tecnigrafo/issues/522) è esaurita
    (ADR 0041, decisioni per la 0.8, separazioni P24–P27, traccia 2.x rivista
    da P32) e si chiude; ciò che rimanda è nell'ADR 0041, punto 12, e nella
    [#634](https://github.com/Matleyx78/tecnigrafo/issues/634), che riguarda il
    dopo-1.0 e resta com'è.
  - **Una chat su due repository.** Per questa pausa il responsabile autorizza
    la chat di Tecnigrafo a scrivere anche in solid-space (una pull request,
    commenti), in deroga ad [AGENTS.md](../AGENTS.md), "Dove puoi scrivere",
    che non cambia.
- **2026-11-11 — L'aspetto dell'interfaccia si corregge fuori tappa, in locale
  (F6).** Nella chat del 2026-11-11, dopo l'analisi di fattibilità, il
  responsabile decide:
  - **È una correzione.** Portare l'aspetto dell'interfaccia al riferimento
    dell'[ADR 0039](adr/0039-decisione-visiva-dell-interfaccia.md) è una
    correzione della 0.7.5 ([ROADMAP.md](ROADMAP.md), "Cosa si può fare fuori
    dalla tappa aperta"), e si fa con il pacchetto fuori tappa
    [F6](tappe/fuori-tappa/F6-aspetto-dell-interfaccia.md)
    ([#658](https://github.com/Matleyx78/tecnigrafo/issues/658)), **in
    parallelo** alla tappa 0.8: la 0.8 si apre e avanza senza aspettarlo. È il
    metodo che la voce «La pausa dopo la 0.7.5» lasciava da trovare
    ([#655](https://github.com/Matleyx78/tecnigrafo/issues/655)); se dopo F6
    serva ancora una tappa dedicata, e la galleria approvata che la CI
    confronta, lo decide il responsabile alla chiusura di F6, e fino ad allora
    la #655 resta aperta.
  - **In locale, con il responsabile.** Si lavora sul suo PC Debian, in una
    cartella dedicata (`~/progetti/tecnigrafo-grafica`), con Claude Code:
    l'agente compila, lancia la galleria e guarda le immagini, il responsabile
    guarda la finestra, e si ripete finché l'area è a posto. Durante il lavoro
    non ci sono pull request né CI.
  - **Un ramo solo, che tocca solo la grafica.** Il ramo `f6-grafica` tocca
    `app/`, le icone e i loro test, mai `core`, `cmd`, `io` e gli altri
    moduli; il comportamento non cambia. SARibbon resta copiato senza
    modifiche. Dopo ogni pull request unita in `main` il ramo ne assorbe le
    novità con un merge commit.
  - **Un'unione sola, alla fine.** Dal ramo si unisce una volta, a lavoro
    approvato, con una sola pull request, anche se è grande da rivedere per
    Codex: niente unioni a pezzi, per non rischiare rotture nel resto di
    Tecnigrafo.
  - **Deroghe.** Per il solo F6, la scheda deroga ad [AGENTS.md](../AGENTS.md)
    ("Quando fermarsi", l'etichetta `AA-Presa in carico` tenuta per tutto il
    pacchetto) e alla misura dei pacchetti
    ([LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md), «Preparare il piano»),
    che non cambiano.
- **2026-11-11 — Piano della 0.8: le otto decisioni.** Nella chat del piano
  ([#661](https://github.com/Matleyx78/tecnigrafo/pull/661)) il responsabile
  decide, punto per punto della sezione 5 del
  [piano](tappe/0.8-quote-retini-blocchi.md):
  1. **`PEDIT` con *Multiple*.** In AutoCAD distanza di tolleranza e tipo di
     unione esistono solo dentro *Multiple*: senza, la decisione del
     2026-11-07 non avrebbe la sequenza di AutoCAD
     ([ADR 0050](adr/0050-pedit.md), punto 1).
  2. **Incrocio fra una guida del tracciamento e la guida polare** dal punto
     precedente, con l'intersezione di solid-space già nel contratto
     ([ADR 0049](adr/0049-tracciamento-degli-snap-a-oggetto.md), punto 4).
     Le guide polari dai punti acquisiti (`POLARMODE`) restano fuori.
  3. **`!hover x,y`** è la direttiva che acquisisce: descrive il gesto, come
     `!move` e `!click` (ADR 0049, punto 7).
  4. **Canale MCP spento a ogni avvio**, senza «accendi all'avvio» per ora; il
     **ponte `tecnigrafo --mcp` resta vivo** e si collega al programma a ogni
     richiesta, così l'assistente funziona appena il canale si accende, senza
     riavviarlo ([ADR 0051](adr/0051-canale-mcp-dell-assistente.md), punti 1
     e 3).
  5. **`MTEXT` e quote solo dalla riga di comando** nella 0.8. L'editor nella
     finestra, l'opzione *Mtext* delle quote e `TEXTEDIT` sono l'idea
     [#662](https://github.com/Matleyx78/tecnigrafo/issues/662), da pianificare
     dopo F6.
  6. **Testo e frecce delle quote strette come AutoCAD con `ISO-25`**
     (`DIMATFIT` 3, `DIMTMOVE` 0): le soglie e le posizioni si ricavano dai
     disegni di AutoCAD LT del responsabile; con altri valori di quelle
     variabili la quota non è rigenerabile
     ([ADR 0047](adr/0047-quote-e-stili-di-quota.md), punti 2 e 4). Sostituisce
     la proposta «testo sempre in mezzo».
  7. **L'ellisse entra nella 0.8**, «anche se è la strada più in salita»:
     entità `ELLIPSE`, comando `ELLIPSE`, inserimenti con scala diversa in X e
     in Y che generano ed esplodono in ellissi come AutoCAD, e una quarta
     richiesta a solid-space per selezione e intersezioni
     ([ADR 0052](adr/0052-ellisse.md)). `TRIM`, `EXTEND`, `OFFSET` e `FILLET`
     sulle ellissi restano fuori: idea
     [#663](https://github.com/Matleyx78/tecnigrafo/issues/663).
  8. **Otto simboli della libreria dell'elettrico e lo schema d'esempio come
     campioni di prova**, copiati in `Matleyx78/dxf-test-file`,
     `campioni-elettrico/` (CC0), dichiarati come campioni e non come la
     libreria, che resta in lavorazione in `tec-ss-grafica` fino a lavoro
     finito.
- **2026-11-11 — ADR della 0.8 accettati e richieste approvate.** Il
  responsabile accetta gli ADR [0044](adr/0044-entita-composte-e-geometria-generata.md)–[0052](adr/0052-ellisse.md)
  e approva i testi delle quattro richieste a solid-space del piano della 0.8
  (contorni e isole; parti di una curva in una regione; tangente, arcocoseno e
  `hypot`; l'ellisse in `geom2d`), scritti nei commenti di
  [#661](https://github.com/Matleyx78/tecnigrafo/pull/661), e chiede a Claude
  di aprirle: sono [solid-space#214](https://github.com/Matleyx78/solid-space/issues/214),
  [#215](https://github.com/Matleyx78/solid-space/issues/215),
  [#216](https://github.com/Matleyx78/solid-space/issues/216) e
  [#217](https://github.com/Matleyx78/solid-space/issues/217), tappa `ss-0.3`.
- **2026-11-12 — Schede della 0.8 dopo il contratto: tre decisioni.** Nella
  chat delle schede scritte dopo la revisione del contratto di solid-space
  (`[0.3-CS]`, Matleyx78/solid-space#222), il responsabile decide
  ([piano della 0.8](tappe/0.8-quote-retini-blocchi.md), «Modifiche al piano»):
  1. **Snap *Vicino* fuori dalla 0.8.** Tecnigrafo non lo ha per nessuna
     entità: l'ellisse non lo porta da sola (l'[ADR 0052](adr/0052-ellisse.md),
     punto 4, lo nominava). Il punto più vicino di solid-space serve nella 0.8
     alla scelta con un clic e alla domanda `closest`
     ([0.8-PT50](tappe/0.8/PT50-ellisse-selezione-snap.md)); lo snap, per tutte
     le entità insieme, è l'idea
     [#665](https://github.com/Matleyx78/tecnigrafo/issues/665).
  2. **Curve candidate del contorno rilevato:** le entità linea, arco, cerchio
     e polilinea del disegno, sui layer accesi e non congelati come la
     selezione. Non contano le forme generate di inserimenti e quote né le
     ellissi: un contorno fatto da un blocco non si rileva, una differenza da
     AutoCAD ([0.8-PT43](tappe/0.8/PT43-contorni-dei-retini.md); ADR 0048,
     punto 5).
  3. **Le righe del motivo lungo un lato del contorno si disegnano:** i tratti
     di bordo di `clipToRegion` fanno parte del retino come quelli interni
     ([0.8-PT42](tappe/0.8/PT42-righe-dei-motivi.md); ADR 0048, punto 3).
- **2026-11-12 — Direzioni cardinali esatte delle righe dei motivi.** Nella
  rilettura della correzione di PT40
  ([#751](https://github.com/Matleyx78/tecnigrafo/pull/751)) Codex trova un
  buco visibile: la direzione di una famiglia viene da `sinCos` dell'angolo in
  radianti, e a 90° il coseno del `double` di π/2 è circa `6e-17`, non 0. Una
  riga verticale di `NET` sul lato verticale di un contorno lo tocca solo
  nello spigolo e il tratto di bordo sparisce, o cade appena dentro, contro la
  decisione 3 del 2026-11-12 qui sopra. Il responsabile sceglie l'uscita **A**:
  la direzione di una famiglia (e di un retino) è quella di `sinCos`, ma una
  componente sotto `2^-48` in modulo diventa esattamente 0 e l'altra
  esattamente ±1, col suo segno. Vale anche dopo `ROTATE` e `MIRROR` e per lo
  scostamento calcolato dai `.pat`: la funzione è `cardinalSinCos` di
  [0.8-PT1](tappe/0.8/PT1-trigonometria-1.md) (voce successiva), usata da
  [0.8-PT30](tappe/0.8/PT30-retini-core.md) e
  [0.8-PT42](tappe/0.8/PT42-righe-dei-motivi.md). Scartata l'uscita B (angoli
  presi alla lettera, con il tratto di bordo verticale che a volte c'è e a
  volte no).
- **2026-11-12 — Quarti di giro esatti.** Nel secondo giro di rilettura di
  [#751](https://github.com/Matleyx78/tecnigrafo/pull/751) Codex trova che la
  voce precedente non basta: con `ROTATE` di 90° del retino e del suo
  contorno, `Similarity::matrix` usa ancora il coseno del `double` di π/2, il
  lato che era sull'asse y si inclina di `6e-16` mentre la riga resta esatta,
  e il tratto di bordo sparisce. Il responsabile sceglie l'uscita **A1**: la
  funzione con la soglia diventa `cardinalSinCos` in
  `tg/core/math.hpp` ([0.8-PT1](tappe/0.8/PT1-trigonometria-1.md)), e la usa
  anche `Similarity::matrix`, per tutte le entità: `ROTATE` e `MIRROR` di un
  multiplo di 90° danno coordinate esatte, e riga e lato restano
  coincidenti anche quando il contorno è fatto di entità separate. Scartate
  A2 (quarti esatti solo nella trasformazione del retino: due modi di
  ruotare) e B (direzione presa dalla matrice effettiva: il retino
  cambierebbe dopo salvataggio e rilettura del DXF, dove la direzione si
  ricalcola dall'angolo). Nel terzo giro Codex trova che la soglia proposta
  da Claude, `2^-40`, era troppo larga: raddrizzava anche angoli soltanto
  vicini a un quarto di giro, e a 16 km dall'origine gli spostamenti
  superavano la tolleranza (matrice e angolo della similitudine non
  concordavano più; `MIRROR` su un asse quasi diagonale spostava i punti
  dell'asse). Il responsabile approva la soglia **`2^-48`**: sta sopra il
  residuo di un quarto di giro scritto come `double` (circa `2^-50`) e sposta
  i punti al più di circa `2^-46` volte la grandezza dei dati, sotto la
  tolleranza relativa `2^-42`. Quei casi diventano una fascia dichiarata nel
  commento di `cardinalSinCos` (ADR 0013 di solid-space, punto 4).
- **2026-11-12 — Angoli in gradi ridotti a un giro.** Nel quarto giro di
  rilettura di [#751](https://github.com/Matleyx78/tecnigrafo/pull/751) Codex
  trova che un angolo del retino di molti giri (3600° in *Properties* di
  `-HATCH`) arriva a `cardinalSinCos` come circa 64 radianti, con l'errore
  della conversione da gradi sopra la soglia `2^-48`: il quarto di giro non
  si riconosce e il tratto di bordo sparisce. Il responsabile sceglie di
  ridurre l'angolo **in gradi**, con `std::fmod(gradi, 360)` (esatto), nel
  punto in cui entra, prima di convertirlo: la funzione è
  `reducedDegreesToRadians` di [0.8-PT1](tappe/0.8/PT1-trigonometria-1.md),
  usata dalla lettura dei gruppi 52 e 53
  ([0.8-PT31](tappe/0.8/PT31-retini-dxf.md); il DXF si riscrive con
  l'angolo ridotto, come già gli archi, e l'ADR 0018, punto 6, confronta i
  valori del modello) e dall'angolo digitato in `-HATCH`
  ([0.8-PT44](tappe/0.8/PT44-comando-hatch.md)). Ridurre dopo, in radianti,
  non basta: l'errore nasce nella conversione. Scartata l'altra uscita
  (angolo in radianti senza riduzione, con il quarto di giro riconosciuto
  solo fino a qualche decina di radianti).
- **2026-11-12 — Angoli digitati ridotti a un giro.** Partendo da
  [0.8-PT1](tappe/0.8/PT1-trigonometria-1.md), Codex si ferma su due casi
  ([#667](https://github.com/Matleyx78/tecnigrafo/issues/667)): `ROTATE` di
  3600000° lascia un estremo a `2^24` fuori di `2,5e-5`, oltre la tolleranza,
  mentre il punto 4 di PT1 promette quarti di giro esatti; una coordinata
  polare `1<1e308` dà un angolo infinito, che con PT1 farebbe scattare la
  precondizione di `sinCos`. Il responsabile decide di estendere la riduzione
  in gradi della voce «Angoli in gradi ridotti a un giro» agli angoli
  digitati: una richiesta `PromptKind::Angle` (`ROTATE`, la sua opzione
  *Reference*, la rotazione di `TEXT`) e l'angolo delle coordinate polari
  entrano con `reducedDegreesToRadians`. Per gli angoli calcolati (per
  esempio da due punti) vale la fascia dichiarata in `cardinalSinCos`.
- **2026-11-12 — Ingressi fuori dall'uso reale.** Dopo tre arresti nello
  stesso giorno su casi come 3600° o 3600000°, il responsabile rende stabile,
  in via eccezionale a tappa aperta, la regola già usata nella rilettura di
  [#751](https://github.com/Matleyx78/tecnigrafo/pull/751): un ingresso fuori
  da ogni uso reale non è un buco visibile, né per chi rivede né per chi
  realizza; basta che non arresti il programma, poi vale la fascia dichiarata
  o una diagnosi. Scritta in [revisione.md](agenti/revisione.md), «Che cosa
  blocca una revisione».
- **2026-11-13 — Inserimento di file, punto base e interlinea come AutoCAD.**
  Pubblicando i DXF di prova della 0.8
  ([tappe/0.8/dxf-di-prova.md](tappe/0.8/dxf-di-prova.md)) le cronologie di
  AutoCAD mostrano tre comportamenti diversi dalle schede; il responsabile
  sceglie per tutti e tre quello di AutoCAD. (1) `-INSERT` con il percorso di
  un file il cui nome è già un blocco del disegno inserisce la definizione che
  c'è, senza domande; `nome=percorso` ridefinisce il blocco senza domande,
  come AutoCAD da script, così gli script di AutoCAD funzionano uguali
  ([0.8-PT21](tappe/0.8/PT21-comando-insert.md)). (2) Il blocco preso da un
  file ha punto base (0,0) e le entità spostate di −`$INSBASE`, come le
  scrive AutoCAD ([0.8-PT19](tappe/0.8/PT19-file-come-blocco.md)). (1) e (2)
  correggono l'[ADR 0045](adr/0045-blocchi-e-attributi.md), punto 7.
  (3) L'interlinea di `MTEXT` resta per i testi successivi, come `TSPACETYPE`
  e `TSPACEFAC` ([0.8-PT15](tappe/0.8/PT15-comando-mtext.md)). Scartate le
  alternative: chiedere sempre se ridefinire (gli script di AutoCAD con
  `nome=file` si romperebbero alla domanda in più), tenere `$INSBASE` come
  punto base (dati diversi da quelli di AutoCAD per lo stesso disegno),
  interlinea a 1 per ogni testo (differenza da dichiarare).
- **2026-11-13 — Buchi della revisione della #756.** Il verbale di Codex
  sulla [#756](https://github.com/Matleyx78/tecnigrafo/pull/756) apre sei
  buchi visibili; il responsabile decide. (1) Un file con `$INSBASE` non
  nullo e un'entità che non si sa spostare (non gestita, conservata com'è):
  la definizione tiene come punto base `$INSBASE` e tutte le entità intatte,
  come prima; il disegno è lo stesso e niente si perde
  ([0.8-PT19](tappe/0.8/PT19-file-come-blocco.md)); scartato il rifiuto
  dell'inserimento. (2) In `-INSERT` il primo `=` separa sempre il nome del
  blocco dal percorso, come AutoCAD; un file con `=` nel nome non si inserisce
  così; scartata la precedenza al file letterale. (3) Quando il percorso di un
  file riusa una definizione che c'è, e per ogni blocco preso per nome, la
  scala proposta converte le unità della definizione in quelle del disegno,
  come AutoCAD; scartata la scala 1. (4) Con `nome=percorso`, `Esc` al punto
  d'inserimento conserva la ridefinizione e le tabelle importate, in un passo
  `Insert`, come AutoCAD (è il suo modo di ridefinire senza inserire);
  scartato l'annullamento di tutto il comando (2, 3 e 4 in
  [0.8-PT21](tappe/0.8/PT21-comando-insert.md)). (5) L'interlinea di `MTEXT`
  la ricorda ogni disegno, fra i valori dei comandi, e a ogni avvio riparte da
  *At least* 1, come `POLARANG` e `TRIMEXTENDMODE`; scartato il
  comportamento di AutoCAD (tipo nel profilo, comune ai disegni e conservato
  dopo il riavvio), che avrebbe chiesto il primo valore condiviso fra le
  schede e salvato nelle impostazioni. (6) L'interlinea scelta diventa
  corrente appena confermata, anche se poi `Esc` non crea il testo; scartato
  l'aggiornamento solo alla creazione del testo (5 e 6 in
  [0.8-PT15](tappe/0.8/PT15-comando-mtext.md)).
- **2026-11-13 — Buchi del secondo giro della #756.** Il secondo verbale di
  Codex apre quattro buchi visibili; il responsabile decide. (1) L'eccezione
  di PT19 (punto base `$INSBASE` con le entità intatte) vale solo per le
  entità dello **spazio modello** che non si sanno spostare: lo spazio carta
  non entra nel blocco, e un blocco annidato tiene le sue coordinate
  ([0.8-PT19](tappe/0.8/PT19-file-come-blocco.md)). (2) In `-INSERT` un
  secondo `=` è un errore, `Invalid file name.`: nessun nome di file con `=`
  si inserisce, e il primo resta il separatore di `nome=percorso`; scartato
  il percorso letterale dopo il primo `=`. (3) Con `nome=percorso` e un nome
  nuovo, `Esc` al punto conserva la definizione e le tabelle importate, in un
  passo `Insert`, come per la ridefinizione e come AutoCAD; scartato
  l'annullamento dell'importazione. (4) Un codice di unità del blocco fuori
  dalla tabella di `$INSUNITS` vale come unità sconosciuta (fattore 1) e si
  conserva; scartato il rifiuto dell'inserimento (2, 3 e 4 in
  [0.8-PT21](tappe/0.8/PT21-comando-insert.md)).
- **2026-11-13 — Pareggio fra le guide dello stesso punto.** Partendo da
  [0.8-PT34](tappe/0.8/PT34-otrack-cmd.md), Codex si ferma su RT34
  ([#728](https://github.com/Matleyx78/tecnigrafo/issues/728)): il punto 3
  risolve il pareggio fra guide con la più recente, ma l'orizzontale e la
  verticale dello stesso punto acquisito nascono con la stessa acquisizione;
  acquisito `(0,0)`, con il puntatore in `(8,8)` sono tutte e due a 8. Il
  responsabile decide che vince l'**orizzontale**, come l'orto a 45° esatti
  (ADR 0008, punto 5): il punto è `(8,0)`; scartata la verticale.
- **2026-11-13 — Rotazione di TEXT in [0°, 360°).** Il verbale di Codex
  sulla [#755](https://github.com/Matleyx78/tecnigrafo/pull/755) trova che,
  con la riduzione degli angoli digitati, `-90` digitato arriva a `TEXT` come
  270°, mentre il punto `(0,-10)` passa per `atan2` e dà −90°: la stessa
  direzione con due valori diversi per la domanda successiva e per il gruppo
  DXF 50. Il responsabile decide che il valore proposto e quello salvato
  nell'entità stanno sempre in **[0°, 360°)**, qualunque sia il percorso
  d'ingresso: tutti e due danno 270°, e un giro intero dà 0°, come AutoCAD
  ([0.8-PT1](tappe/0.8/PT1-trigonometria-1.md), punto 5). Scartata la
  rappresentazione distinta per percorso (270° da numero, −90° da punto).
- **2026-11-13 — Domanda di TEXT a 360°.** Il secondo verbale di Codex sulla
  [#755](https://github.com/Matleyx78/tecnigrafo/pull/755) trova che una
  rotazione memorizzata appena sotto 360° (per esempio `359.99996` digitato)
  appare come `<360>` nella domanda del `TEXT` successivo, perché il
  predefinito si mostra con quattro decimali. Il responsabile decide che il
  testo della domanda segue lo stesso intervallo [0°, 360°): quando
  l'arrotondamento scrive `360`, la domanda mostra `<0>`, come l'input
  dinamico; il valore memorizzato non cambia, e Invio e il gruppo DXF 50
  usano la rotazione memorizzata
  ([0.8-PT1](tappe/0.8/PT1-trigonometria-1.md), punto 5). Scartato `<360>`
  come arrotondamento ammesso.
- **2026-11-13 — Pareggio fra due incroci.** Dopo la correzione del pareggio
  fra le guide dello stesso punto, resta un caso che la regola della più
  recente non decide: acquisiti `(0,0)` e poi `(10,10)`, con il puntatore in
  `(5,5)` gli incroci `(0,10)` e `(10,0)` sono alla stessa distanza, e
  ognuno usa una guida di tutti e due i punti. Il responsabile decide che
  vince l'incrocio con la **guida orizzontale del punto più recente**, qui
  `(0,10)`; a pari orizzontale, quello con la verticale del punto più recente.
  Unisce le due regole già scelte (la più recente, poi l'orizzontale);
  scartata la precedenza alla verticale del più recente
  ([0.8-PT34](tappe/0.8/PT34-otrack-cmd.md), punto 3).
- **2026-11-13 — Direttive del tracciamento annunciate prima di PT34.** Codex
  si ferma di nuovo su RT34
  ([#728](https://github.com/Matleyx78/tecnigrafo/issues/728)): `!hover` e
  `!otrack` non sono né nel catalogo né fra le direttive annunciate, e un caso
  che le usa è non valido invece che in attesa. Il responsabile affida a
  Claude il pacchetto fuori tappa
  [F8](tappe/fuori-tappa/F8-annuncio-hover-otrack.md) (#760), che le descrive
  in [verifica/script.md](verifica/script.md) e le annuncia; PT34 le realizza
  e le toglie dall'elenco. Scartata l'attesa di PT34, che dipende da RT34.
- **2026-11-13 — Pareggio fra un incrocio di guide e uno con il polare.**
  Dalla rilettura della correzione di PT34
  ([#761](https://github.com/Matleyx78/tecnigrafo/pull/761)): con il polare
  acceso, l'incrocio di due guide acquisite e quello di una guida con la
  semiretta polare possono essere alla stessa distanza dal puntatore, e la
  regola dei due incroci non li ordina (quello con il polare ha una sola
  guida acquisita). Il responsabile decide che vince l'**incrocio delle due
  guide acquisite**, come nella priorità dell'ADR 0049, punto 5, dove le
  guide vengono prima del polare; scartato l'incrocio con il polare
  ([0.8-PT34](tappe/0.8/PT34-otrack-cmd.md), punto 3).
- **2026-11-14 — Pareggio fra due incroci con il polare.** Dal terzo giro
  della rilettura di [#761](https://github.com/Matleyx78/tecnigrafo/pull/761):
  due incroci con la stessa semiretta polare, ognuno con una sola guida
  acquisita, possono essere alla stessa distanza dal puntatore. Il
  responsabile decide che vince quello con la **guida del punto acquisito più
  di recente**, come la regola generale della più recente; scartata la
  precedenza all'incrocio più vicino al punto base
  ([0.8-PT34](tappe/0.8/PT34-otrack-cmd.md), punto 3).
- **2026-11-14 — Distanze confrontate al quadrato.** Nello stesso giro: dopo
  la radice due distanze diverse possono dare lo stesso `double`. Il
  responsabile decide che il tracciamento confronta le distanze **al
  quadrato** (`dx*dx + dy*dy`), senza radice; a quadrati uguali valgono le
  regole del pareggio. Scartato il confronto dopo la radice.
- **2026-11-14 — Revisione delle interfacce PT4.** Sul verbale di Codex nella
  [#669](https://github.com/Matleyx78/tecnigrafo/issues/669) (25 punti, nove
  schede), il responsabile approva lo smistamento proposto da Claude. Dodici
  punti li decide una regola che c'è già o sono buchi non visibili, che sceglie
  chi realizza (P1, P2, P5, P7, P9, P10, P13, P18, P19, P20, P22, P23); dove la
  scheda diceva altro si allinea: ingombro anche sui layer spenti, non sui
  congelati, come lo zoom estensioni di AutoCAD (PT6); figura del `SOLID` =
  regione del pittore (PT10); trasformazioni annidate composte prima (PT16);
  testo scomposto sulla sua base (PT17). Tredici decisioni, quasi tutte come
  AutoCAD:
  P3, selezione di un inserimento dalle forme visibili (clic: la più vicina;
  finestra: tutte dentro; blocco senza forme visibili solo con la finestra sul
  punto d'inserimento; retino pieno preso nel pieno, non nel foro); P4, snap
  *Intersezione* anche dentro lo stesso inserimento e snap inserimento sempre;
  P6, l'annullamento rimette la posizione del blocco, ridefinire con un nome
  uguale senza maiuscole tiene posizione e grafia; P8, limite della 0.8: tipo
  di linea che riparte a ogni forma e larghezza persa sui pezzi ellittici
  (idea [#762](https://github.com/Matleyx78/tecnigrafo/issues/762)); P11, un
  grip per i vertici uguali di un `SOLID`, collasso rifiutato; P12, cerchio
  con l'asse su X positivo, altrimenti asse in [0°, 180°); P14, il grip di un
  asse dell'ellisse ne cambia solo la lunghezza, con scambio se serve; P15,
  stile di testo corrente mancante → `Standard`, creato se manca; P16, `put`
  tiene handle e posizione; P17, un blocco usato non si toglie, profondità
  massima 64 livelli; P21, l'`ATTRIB` eredita i dati dell'`ATTDEF` e fra
  etichette uguali vale la prima; P24, EXPLODE di una quota con grafica grezza
  rifiutato; P25, EXPLODE con scala non uniforme rifiutato per `MTEXT`, quote
  e retini, `ATTDEF` trasformato come testo. Le schede corrette: PT6, PT7,
  PT8, PT10, PT11, PT16, PT17, PT29, PT30, PT48.
- **2026-11-14 — Revisione delle interfacce PT5.** Sul verbale di Codex nella
  [#670](https://github.com/Matleyx78/tecnigrafo/issues/670) (B01–B26), il
  responsabile approva lo smistamento proposto da Claude. Nove punti li decide
  una regola che c'è già o li sceglie chi realizza (B05, B09, B14, B17, B18,
  B19, B20, B23, B26). Diciassette decisioni, quasi tutte come AutoCAD:
  B01, codici di `MTEXT` decodificati una volta sola, sequenza senza `;`
  letterale con `\P` che va a capo; B02, `\~` misurato come uno spazio, riga
  di soli spazi senza testo; B03, `MTEXT` sempre leggibile dopo una
  riflessione, qualunque sia `MIRRTEXT`; B04, `MTEXT` vuoto preso sul punto
  d'inserimento; B06, stile di quota mancante → `Standard`, come gli stili di
  testo; B07, valori fuori dominio → quota conservata e non rigenerabile; B08,
  lineare di misura zero con testo `0`, allineata con origini uguali non
  rigenerabile; B10, `textPoint` = centro del testo, angolo esplicito assoluto
  e distinto dall'automatico; B11, `DIMSD1`/`DIMSD2` tolgono mezza linea e la
  freccia del loro lato, `DIMSCALE` solo sulle grandezze grafiche; B12,
  creazione non riuscita → messaggio e richiesta ripetuta; B13, punto su una
  semiretta → l'angolo dopo in senso antiorario, nel vertice non
  rigenerabile; B15, adattamento angolare con i quattro casi lungo l'arco,
  `DIMLFAC` e `DIMRND` non sugli angoli; B16, testo sulla curva = dentro,
  pareggio della diametrale a `point15`, assi di `DIMCEN` negativo come
  AutoCAD; B21, estremi alla stessa distanza → l'inizio, coincidenza prima
  della graduatoria per `fuzz`; B22, senza un incrocio isolato *Extend* non
  unisce e si prova il seguente, *Both* fa un ponte; B24, il prolungamento
  tiene la larghezza dell'estremo; B25, `added` conta i segmenti aggiunti,
  ponti compresi. Le schede corrette: PT13, PT22, PT23, PT24, PT26, PT27,
  PT30, PT32.
- **2026-11-14 — Secondo giro delle revisioni PT4 e PT5.** Dalla rilettura di
  Codex della [#763](https://github.com/Matleyx78/tecnigrafo/pull/763), sei
  buchi visibili nuovi; il responsabile approva le proposte di Claude, scelte
  fra le opzioni del verbale:
  P8, sotto una scala non uniforme le larghezze di una polilinea si perdono su
  tutti i pezzi, dritti ed ellittici, nel disegno e in EXPLODE (una `Line`
  non porta larghezza; l'impronta completa resta nell'idea #762); P14, gli
  assi dell'ellisse si scambiano anche quando il grip accorcia il maggiore
  sotto il minore, e a rapporto 1 esatto vale l'asse su X positivo (P12); P25,
  con un `MTEXT` (o quota, o retino) e un inserimento annidato non
  rappresentabile nello stesso blocco, vale sempre il messaggio degli
  oggetti che non si esplodono; B10, l'angolo esplicito del testo vale per
  ogni tipo e posizione, anche con `DIMTIH`/`DIMTOH` 1, e lo stile decide
  solo l'automatico; B11, l'adattamento si sceglie con due frecce e le
  soppressioni si applicano dopo; B16, con `DIMCEN` negativo e un raggio fino
  a `2·|DIMCEN|` niente linee d'asse, solo la croce. Gli altri rilievi del
  verbale erano errori della correzione o regole già decise, sistemati nella
  stessa pull request.
- **2026-11-14 — Catena degli agenti, a tappa aperta.** Dopo il giro di prove
  generale in [Matleyx78/prova-orchestratore](https://github.com/Matleyx78/prova-orchestratore)
  con tutti i tipi di lavoro, il responsabile applica subito la proposta della
  [#764](https://github.com/Matleyx78/tecnigrafo/issues/764), in via
  eccezionale a tappa aperta invece che nella pausa dopo la 0.8 (regola del
  2026-11-03 e del 2026-11-07), perché la ritiene molto più veloce del metodo
  attuale: un lavoro si avvia con un solo commento, gli agenti si passano il
  lavoro con `scripts/passa.sh` e `scripts/avvia.sh`, la revisione va a giri
  con le classi [bloccante], [decisione] e [facoltativa], le decisioni si
  scrivono sempre in una issue, il merge avvia le issue di
  `Avvia dopo il merge: #N` e una sentinella mette `ferma` sulle catene senza
  movimento da 60 minuti. Il lavoro a lotti non c'è più. Gli ambienti degli
  agenti nella catena li decide il responsabile. Solo lui avvia gli agenti, e
  l'automazione non ha limiti di quota. In solid-space arriva con una pull
  request sua. [ADR 0053](adr/0053-catena-degli-agenti.md);
  [agenti/catena.md](agenti/catena.md); [GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md), A2a.
- **2026-11-15 — Domande di PT32 annunciate prima del lavoro.** Codex si
  ferma su RT32 ([#724](https://github.com/Matleyx78/tecnigrafo/issues/724)):
  le funzioni di PT32 (`toPolyline`, `reversed`, `joinWithGaps`) non hanno
  una domanda al modello, `join` non conosce `fuzz`, il tipo di unione,
  `added` e `consumed`, e `PEDIT` è PT33, che dipende da PT32. Il responsabile
  sceglie, fra le due uscite proposte, le **domande al modello**: tre domande
  nuove, `to-polyline`, `reverse` e `pedit-join`, invece di cambiare `join`
  (una domanda si aggiunge, non si cambia). Le descrive e le annuncia il
  pacchetto fuori tappa
  [F9](tappe/fuori-tappa/F9-domande-pedit.md) (#771), come F8 per RT34; PT32
  le realizza. Scartato lo spostamento dei casi su RT33 e `PEDIT`, che
  avrebbe lasciato PT32 senza riferimenti scritti prima del lavoro.
  [verifica/domande.md](verifica/domande.md), «Polilinee (tappa 0.8)»;
  [PT32](tappe/0.8/PT32-unione-con-distanza.md), punto 5.
- **2026-11-15 — Quota delle polilinee unite verificata in PT33.** Claude si
  ferma su PT32 ([#725](https://github.com/Matleyx78/tecnigrafo/issues/725)):
  la regola «neanche le polilinee con quota diversa dalla sorgente» (PT32,
  punto 4) chiede un dato che non arriva né a `joinWithGaps`, che riceve solo
  le `Entity`, né alle domande, perché il lettore delle definizioni scarta
  `elevation=`. Il responsabile sceglie, nella
  [#724](https://github.com/Matleyx78/tecnigrafo/issues/724), di togliere la
  quota dal caso `pedit-modello/limiti` di RT32
  ([#775](https://github.com/Matleyx78/tecnigrafo/pull/775)) e di verificarla
  nel comando `PEDIT`, che vede gli `EntityExtras`: la regola passa a
  [PT33](tappe/0.8/PT33-comando-pedit.md) (punto 6 e un test), esce da PT32
  e dalla domanda `pedit-join` di [verifica/domande.md](verifica/domande.md).
  Scartati il lettore che conserva la quota e un parametro in più di
  `joinWithGaps`.
- **2026-11-15 — Correzioni della catena dopo il secondo pilota.** Dal pilota
  RT32 → PT32 il responsabile corregge [agenti/catena.md](agenti/catena.md):
  il revisore non aspetta la CI, perché la catena gli passa la pull request
  solo a CI finita; quando un caso di riferimento già unito si rivela
  sbagliato, la riga da copiare dice di riaprire la issue dei riferimenti e di
  scrivere lì, e la pull request di correzione porta `Closes` di quella issue
  oltre a `Avvia dopo il merge`, altrimenti il pacchetto resta ad aspettarla;
  se chi si ferma propone una correzione concreta (un dato, un valore), la
  riga da copiare la contiene già scritta, perché chi corregge applichi il
  dato esatto invece di interpretarlo (la decisione per la #775 diceva solo
  «spostando PAR più lontano»); chi corregge un caso lo ricontrolla con la
  scheda, passi seguenti compresi,
  prima di aprire la pull request (nella #775 lo spostamento dell'estremo
  sbagliato di `PAR` ha lasciato il caso `ordine-conteggi` com'era).
- **2026-11-15 — Campi delle tabelle nel rapporto scritti da chi li crea.**
  Claude si ferma su PT9 ([#674](https://github.com/Matleyx78/tecnigrafo/issues/674)):
  la scheda chiede di scrivere `text styles:`, `dimension styles:`,
  `blocks:` e di realizzare `!block`/`!endblock`, ma dopo PT6
  `TextStyleTable` e `DimStyleTable` non hanno campi e `BlockDefinition` ha
  solo il nome; i campi li aggiungono PT11, PT16 e PT22, che dipendono da PT9.
  Il responsabile sceglie: [PT9](tappe/0.8/PT9-rapporto-entita-nuove.md)
  fissa in [verifica/rapporto.md](verifica/rapporto.md) e
  [verifica/domande.md](verifica/domande.md) tutti i formati della scheda e
  realizza le righe dei sette tipi, la lettura, gli `ATTRIB` e la domanda
  `generated`; la scrittura di `text styles:` e `text style:` passa a
  [PT11](tappe/0.8/PT11-stili-di-testo.md), quella di `dimension styles:`,
  `dimension style:` e `dimension overrides:` a
  [PT22](tappe/0.8/PT22-stili-di-quota.md), `blocks:` e `!block`/`!endblock`
  a [PT16](tappe/0.8/PT16-blocchi-core.md), ciascuno con
  `script/src/report.cpp` e `tests/script/report_test.cpp` fra i suoi file
  (PT16 anche `script/src/question_table.cpp`, `script/src/questions.cpp` e
  `tests/script/questions_test.cpp`), come file comuni. Scartati l'aggiunta
  dei campi in `core` da parte di PT9, in anticipo sulle interfacce di quei
  pacchetti, e un pacchetto nuovo dopo PT11, PT16 e PT22.
- **2026-11-15 — Solo indirizzi noreply nei commit.** Alcuni commit scritti da
  agenti in sessioni cloud portavano come autore l'indirizzo personale del
  responsabile, preso dall'account dello strumento e non dalla configurazione
  del repository; lo squash and merge di GitHub lo ha copiato in una riga
  `Co-authored-by` del commit su `main`, dove resta pubblico. Il responsabile
  decide: autore, committer e righe `Co-authored-by` di ogni commit usano solo
  indirizzi noreply, e ogni agente controlla `git config user.email` prima del
  primo commit ([AGENTS.md](../AGENTS.md), "Commit e pull request"). La regola
  non basta da sola, perché nessuno la legge mentre lo strumento firma: il
  pacchetto fuori tappa
  [F10](tappe/fuori-tappa/F10-indirizzi-dei-commit.md) aggiunge alla CI un
  controllo che fa fallire una pull request con un commit firmato da un
  indirizzo diverso. Scartata la riscrittura della storia di `main`: romperebbe
  i rami e le pull request aperti.
- **2026-11-15 — Test di PT8 con un inserimento vero in PT16.** Nel primo
  giro di revisione di PT8 ([#779](https://github.com/Matleyx78/tecnigrafo/pull/779))
  la scheda chiede due test con un inserimento, che passi da `core::generate`
  e dalla scena; ma `supported(const Insert&)` è ancora `false`, `transformedShape`
  con una scala non uniforme è ancora vuota, e PT16, che rende `Insert`
  supportato, dipende da PT8. Il responsabile sceglie
  ([#673](https://github.com/Matleyx78/tecnigrafo/issues/673)): in
  [PT8](tappe/0.8/PT8-geometria-generata-render.md) l'evidenziazione e
  l'anteprima disegnano le stesse forme della scena, e le forme che darà un
  inserimento con scala `(2, 1)` di una polilinea con un arco e larghezza 2
  (una linea e un arco d'ellisse senza larghezza) passano al disegno della
  geometria generata, con il motivo tratteggiato che riparte all'inizio di
  ogni pezzo; le stesse verifiche con un inserimento vero le scrive
  [PT16](tappe/0.8/PT16-blocchi-core.md), con
  `tests/render/generated_drawing_test.cpp` fra i suoi file. Scartati il
  lasciare le schede come sono, senza che nessuno scriva i test con un
  inserimento vero, e l'anticipo in PT8 del supporto di `Insert` in `core`.
- **2026-11-15 — La riga per riprendere porta le regole della catena.** Nella
  prima decisione della catena in solid-space (PS7 → correzione dei riferimenti
  di RS7a, Matleyx78/solid-space#247) Codex ha ricevuto una riga con il solo
  dato da applicare: ha corretto i casi, ma non ha preso in carico la issue e
  ha lasciato il commit nel suo ambiente. Da qui, in tutti e due i progetti,
  la riga da copiare finisce sempre con la frase che rimanda ad AGENTS.md e a
  catena.md e chiede `git push` e `gh pr create`, come il commento di avvio,
  quando chiede di cambiare dei file ([agenti/catena.md](agenti/catena.md),
  "Fermarsi per una decisione"). La guida (A2a) dice che la catena è
  arrivata anche in solid-space (Matleyx78/solid-space#293).
- **2026-11-16 — Attivazione progressiva dei tipi 0.8 nell’oracolo ezdxf.**
  L’oracolo descrive subito entità, geometria generata, blocchi e stili dei tipi
  nuovi, ma `count` e `unhandled` seguono un elenco esplicito dei tipi già
  realizzati da Tecnigrafo, inizialmente vuoto. Il pacchetto che rende gestito
  un tipo aggiorna insieme l’elenco e le due risposte dei casi interessati, come
  eccezione a `pacchetto.md`, «In un pacchetto di lavoro», e all'ADR 0011 (casi
  scritti da un altro agente). L'elenco dichiara la tappa e non viene letto dal
  programma (ADR 0020). Cambiano [PT3](tappe/0.8/PT3-oracolo.md),
  [PT10](tappe/0.8/PT10-solid.md), [PT14](tappe/0.8/PT14-mtext-dxf.md),
  [PT18](tappe/0.8/PT18-blocchi-dxf.md), [PT25](tappe/0.8/PT25-quote-dxf.md),
  [PT31](tappe/0.8/PT31-retini-dxf.md) e [PT48](tappe/0.8/PT48-ellisse.md),
  secondo la decisione in [#675](https://github.com/Matleyx78/tecnigrafo/issues/675).
  Gli `ATTRIB` collegati restano nell’`INSERT` grezzo e fuori da `count` e
  `unhandled` finché `ATTRIB` non è attivo; poi compaiono in `count`, o in
  `unhandled` se non gestiti; le altre risposte restano invariate e i casi
  restano come su `main` fino a PT18: scheda e self-test corretti nella PR
  #794 e rivisti nel giro normale, senza PR separata, per eccezione del
  responsabile alla guida B10a. Nella stessa PR, `generated` scrive una
  risposta solo quando tutte le entità date da `virtual_entities()` sono
  forme; altrimenti scrive un commento `outside oracle scope` con i tipi non
  forma. Anche questa decisione corregge scheda e self-test nella PR #794 e
  viene rivista nel giro normale per la stessa eccezione.
  Nella stessa revisione il responsabile stabilisce che i gruppi essenziali
  assenti da un record `DIMSTYLE` hanno i predefiniti DXF di AutoCAD confermati
  in `dxf-di-prova.md` (`DIMASZ` 0,18, `DIMCEN` 0,09, `DIMDEC` 4, `DIMDSEP`
  `.`, `DIMEXE` 0,18, `DIMEXO` 0,0625, `DIMGAP` 0,09, `DIMTAD` 0, `DIMTIH`
  1, `DIMTOH` 1, `DIMTXT` 0,18 e `DIMZIN` 0), mentre per le altre variabili
  vale `ISO-25`. PT3 e PT22 applicano la regola nella PR #794, sempre con
  revisione nel giro normale.
- **2026-11-16 — Ripartizione delle verifiche dei retini di PT30.** Durante
  RT30 ([#720](https://github.com/Matleyx78/tecnigrafo/issues/720)) emerge che
  il formato di controllo attuale espone contorni, regione piena, selezione,
  snap, grip, ingombro e le trasformazioni dei campi pubblicati, ma non le
  famiglie `PatternLine` né `$MEASUREMENT`, necessario per interrogare il
  generatore dei motivi predefiniti nelle due unità. Il responsabile assegna
  quindi a RT30 soltanto i comportamenti osservabili dal formato attuale e
  mantiene obbligatori in `hatch_test.cpp` di
  [PT30](tappe/0.8/PT30-retini-core.md) tutti i test delle famiglie
  `PatternLine` e dei motivi predefiniti. Non si aggiungono formati, domande o
  dipendenze. Scartata l'estensione del sistema di verifica per esporre quei
  dati: anticiperebbe lavoro fuori dal perimetro di RT30.
- **2026-11-16 — Rigenerazione delle quote nei casi RT23 e fonte AutoCAD.**
  Dopo il blocco di RT23 nella
  [#706](https://github.com/Matleyx78/tecnigrafo/issues/706), il responsabile
  decide che [PT23](tappe/0.8/PT23-quote-lineari.md) realizza anche il
  collegamento del sistema di verifica alla rigenerazione: una `DIMENSION`
  definita in un file `.tgq` passa a `regenerated` con il documento, come una
  quota creata da un comando; se non è rigenerabile, la definizione è
  rifiutata con `Dimension cannot be regenerated by Tecnigrafo.`. Fino
  all'unione di PT24, `angular`, `radius` e `diameter` sono invece rifiutati
  con `DIMENSION is not supported yet.` finché `regenerated` li segnala come
  non ancora realizzati; `other` conserva il primo messaggio. La domanda
  `transform` usa la funzione con il documento e `grip` usa `moveGripIn` con
  il documento, rispondendo `invalid` a un esito `Invalid`. Il perimetro di
  PT23 include quindi `script/src/new_entities_format.cpp`,
  `script/src/entity_reader.cpp`, `script/src/questions.cpp` e
  `script/src/modify_questions.cpp`, come file comuni, con i relativi test.
  In `questions.cpp` la definizione viene rigenerata con il documento prima
  di `m_editor.add`.
  Non si introduce un pacchetto di infrastruttura separato e non si spostano
  le verifiche della grafica ai successivi pacchetti DXF o comandi.
  Per la grafica delle quote di `autocad-quote.dxf` di
  [dxf-test-file al commit `5170f1860953b5d076aa435bd65daa725d431745`](https://github.com/Matleyx78/dxf-test-file/blob/5170f1860953b5d076aa435bd65daa725d431745/autocad-quote.dxf),
  RT23 può leggere direttamente con ezdxf il blocco anonimo `*D` di ogni
  quota: `LINE` e `SOLID` per la geometria, `MTEXT` per posizione, altezza,
  rotazione e testo; ignora i `POINT` dei punti di definizione, che Tecnigrafo
  non disegna. È un'eccezione alla copia dal log dell'oracolo richiesta da
  `dxf-di-prova.md`, perché per queste quote il log segnala
  `outside oracle scope (MTEXT,POINT)`: la pull request dei riferimenti
  pubblica lo script usato e la sua uscita per poter ricontrollare i valori.
  Resta vietato eseguire Tecnigrafo per ricavare gli attesi. Questa prima
  pull request corregge soltanto la scheda PT23 e il registro delle decisioni:
  non chiude la #706 e, per istruzione esplicita del responsabile, non avvia
  automaticamente il lavoro al merge. Dopo la revisione di Claude e il merge
  sarà il responsabile a far riprendere RT23 per scrivere i casi.
- **2026-11-16 — Retini: chiusura dei contorni, domande dal documento, cerchio
  dei contorni a lati.** Su tre punti fermati da
  [PT30](tappe/0.8/PT30-retini-core.md) nella
  [#721](https://github.com/Matleyx78/tecnigrafo/issues/721):
  1. la chiusura di un contorno a lati dipende dall'unità del disegno
     (ADR 0036, punto 2), che `supported(const Hatch&)` non conosce, e un
     `SCALE` poteva rendere non supportato un retino che lo era. `supported`
     chiede solo che ogni contorno sia una polilinea chiusa o abbia almeno un
     lato; la chiusura, con la regola del documento, la controllano chi crea
     il retino: la lettura DXF di [PT31](tappe/0.8/PT31-retini-dxf.md), che
     lascia grezzo il retino con un contorno aperto, e `-HATCH` di
     [PT44](tappe/0.8/PT44-comando-hatch.md), i cui contorni sono chiusi per
     costruzione. La polilinea di un contorno a lati prende i punti dei lati
     così come sono. Scartate: la regola dei millimetri per ogni disegno, con
     il rifiuto delle trasformazioni che aprono un contorno; `supported` con
     la regola o il documento, che cambia l'interfaccia di PT6;
  2. le domande `bbox` e `snaps` passavano per le funzioni dell'entità senza
     documento, che per un retino danno un ingombro vuoto e un'asserzione.
     PT30 modifica anche `script/src/question_table.cpp`: per un'entità del
     documento `bbox` risponde `core::extent(document, record)` e `snaps` usa
     `core::appendSnapPoints(document, record, …)`; per i cinque tipi di prima
     della 0.8 le risposte non cambiano. Scartati un pacchetto a parte e il
     togliere da RT30 le righe di `bbox` e `snaps`;
  3. la polilinea del cerchio di un contorno a lati (un `Arc` di giro intero)
     è quella chiusa di due mezzi giri dal punto dell'angolo iniziale, bulge 1:
     `circle=5,4;2` dà `vertex=7,4 bulge=1 vertex=3,4 bulge=1`. La risposta di
     `? generated H` di RT30, che si aspettava `loop=edges circle=…` in una
     `REGION`, la corregge [#720](https://github.com/Matleyx78/tecnigrafo/issues/720).     
- **2026-11-16 — Gli scostamenti di F6 dal riferimento.** Nelle sessioni di
  [F6](tappe/fuori-tappa/F6-aspetto-dell-interfaccia.md)
  ([#658](https://github.com/Matleyx78/tecnigrafo/issues/658)), dal 2026-11-11
  al 2026-11-16, il responsabile ha approvato l'interfaccia area per area
  nella finestra vera e ha deciso dove resta diversa dalle immagini
  dell'[ADR 0039](adr/0039-decisione-visiva-dell-interfaccia.md), che restano
  scritte come sono; il verbale, con i motivi, è
  [F6-stato.md](tappe/fuori-tappa/F6-stato.md):
  - **Font.** Quello dell'interfaccia lo fissa Tecnigrafo (Segoe UI, Noto Sans,
    DejaVu Sans, 10 pt) e non segue il desktop; la riga di comando è a passo
    fisso.
  - **Ribbon.** I pulsanti grandi si chiamano *Layers Panel* e *Properties
    Panel*; gli interruttori del layer corrente restano a destra della sua
    combo; *Undo* e *Redo* sono solo nella barra di accesso rapido e nei menu.
  - **Barra di accesso rapido.** Niente menu ⌄ dopo *Redo*: sarebbe una
    funzione nuova, e non serve.
  - **Icone.** A due toni (`pt` sull'elemento che dice l'azione) dove il
    riferimento le ha monocrome; l'occhio invece della lampadina per lo stato
    acceso dei layer. Un'analisi delle regole delle icone, che il responsabile
    trova scarne, viene dopo F6.
  - **Pannelli.** In *Layers* restano le colonne *Lineweight* e *Plot*.
  - **Immissione dinamica.** Campi larghi uguali, campo attivo nel colore
    `icon.pt` invece di `accent`; «30» senza «°», perché il testo è di `cmd`.
  - **Barra di stato.** Coordinate `X: … Y: …` e scala in `px/unit`, non
    `x, y, z` e `1:1`.
  - **Rimandati.** La barra di navigazione (area 5) aspetta le azioni sposta e
    zoom, con un pacchetto loro; il segno sul grip del vertice corrente è
    l'idea [#799](https://github.com/Matleyx78/tecnigrafo/issues/799).
- **2026-11-17 — Estensione a RT24 della fonte AutoCAD per le quote.** Dopo il
  blocco di RT24 nella
  [#708](https://github.com/Matleyx78/tecnigrafo/issues/708), il responsabile
  estende a RT24 l’eccezione già concessa a RT23 per la grafica di
  `autocad-quote.dxf` di
  [dxf-test-file al commit `5170f1860953b5d076aa435bd65daa725d431745`](https://github.com/Matleyx78/dxf-test-file/blob/5170f1860953b5d076aa435bd65daa725d431745/autocad-quote.dxf).
  Per le quote angolari, radiali e diametrali RT24 può leggere direttamente
  con ezdxf i blocchi anonimi `*D`: `LINE`, `ARC` e `SOLID` danno la geometria,
  `MTEXT` dà posizione, altezza, rotazione e testo; i `POINT` sono ignorati.
  La pull request dei riferimenti pubblica lo script di estrazione e la sua
  uscita insieme ai casi, così che i valori siano ricontrollabili. Resta
  vietato eseguire Tecnigrafo per ricavare gli attesi. Scartata l’estensione
  dell’oracolo in un pacchetto separato: la lettura indipendente autorizzata
  non richiede modifiche all’oracolo né nuove dipendenze.
- **2026-11-17 — `importBlock` osservabile nei riferimenti di PT19.** Dopo il
  blocco di RT19 ([#700](https://github.com/Matleyx78/tecnigrafo/issues/700)),
  il responsabile decide che PT19 realizza anche la definizione verificabile
  `BLOCK-IMPORT` e le domande `import-*` del catalogo. La definizione chiama
  direttamente `io::importBlock` con una copia dichiarabile del documento
  bersaglio, non lo modifica e conserva anche l'errore. Le domande espongono
  definizione principale, blocchi annidati, le quattro tabelle, fattore di
  unità, `nextId`, handle e gruppi DXF conservati che li riferiscono. RT19 può
  così verificare l'intero `BlockImport`, compreso l'autoriferimento, senza
  anticipare `-INSERT` di PT21. Scartati lo spostamento dei riferimenti a PT21
  e un meccanismo indiretto non specificato.
- **2026-11-17 — Importazione di un blocco annunciata prima di PT19.** La
  definizione `BLOCK-IMPORT` e le dieci domande `import-*` servono già a RT19,
  ma prima di PT19 il lettore e la tabella delle domande le renderebbero non
  valide anche durante il controllo anticipato. Il pacchetto fuori tappa
  [F11](tappe/fuori-tappa/F11-annuncio-import-blocco.md) (#842) le annuncia:
  la definizione ferma il file con `not implemented yet` e le domande, presenti
  in `kQuestions` con funzione nulla, rispondono
  `error: question not implemented yet`. PT19 le realizza e toglie gli
  annunci; RT19 (#700) dipende da F11. Scartati sia lo spostamento di RT19
  dopo PT19, che avrebbe scritto i riferimenti dopo il lavoro, sia la divisione
  di PT19 in un primo pacchetto della tappa dedicato agli annunci e un secondo
  dedicato alla realizzazione.
- **2026-11-17 — Extras ordinati per ciascun contorno dei retini.** Dopo il
  blocco di [PT31](tappe/0.8/PT31-retini-dxf.md) nella
  [#723](https://github.com/Matleyx78/tecnigrafo/issues/723), il responsabile
  sceglie di aggiungere a `core::HatchLoop` un campo `core::RawGroups extras`.
  Conserva, distinti per ciascun contorno e nel loro ordine e posizione DXF, i
  gruppi non interpretati del contorno, in particolare 97 e 330; resta
  invariato nelle trasformazioni. PT31 può modificare
  `core/include/tg/core/hatch.hpp`, il codice `core` che dipende dal campo e i
  relativi test. Scartato l'uso di `core::EntityExtras::specific`, perché
  appartiene all'intera entità e perderebbe l'associazione e la posizione dei
  gruppi del singolo contorno.
- **2026-11-17 — Testo multiriga: righe con `%`, snap delle righe, domande
  dal documento.** Su tre punti fermati da
  [PT13](tappe/0.8/PT13-mtext-core.md) nella
  [#687](https://github.com/Matleyx78/tecnigrafo/issues/687) il responsabile
  sceglie le uscite A (decisione scritta nella
  [#686](https://github.com/Matleyx78/tecnigrafo/issues/686)):
  1. il `Text` generato per una riga misura e mostra `displayText(value)`
     (ADR 0013, punto 5), quindi `value` non può essere la riga semplice
     quando questa contiene `%%c`: il `value` è la riga scritta in modo che
     `displayText` la ridia uguale. Ogni `%` della riga che, con i due
     caratteri che lo seguono, forma `%%c`, `%%d`, `%%p` o `%%%` (anche
     maiuscole) si scrive `%%%`: la riga `%%c` ha `value="%%%%c"`, e il
     riquadro resta quello di tre caratteri. La risposta di
     `? generated Twice` di `mtext/codici-letterali` la corregge la #686.
     Scartati `value="%%c"`, che si mostra `⌀` contro PT5, punto B01, e un
     segnale nuovo in `Text` che cambia un'interfaccia di `core`;
  2. le righe di un `MTEXT` non danno punti di snap propri: in
     `core::appendSnapPoints(document, …)` un `MTEXT` dà solo quelli di
     `appendOwnSnapPointsOf`; in `findSnap` una riga entro l'apertura rende
     candidato il punto d'inserimento del `MTEXT`, come l'inserimento di un
     testo, alla distanza dal riquadro della riga. PT13 modifica anche
     `core/src/generated.cpp` e `core/src/document_query.cpp`, con i loro
     test, come eccezione all'ADR 0044, punto 1. Scartati un segnale generale
     in `GeneratedItem` e il lasciare lo snap delle righe, contro l'ADR 0046;
  3. le domande `distance`, `inside` e `crosses` passano per il documento
     (`recordArgument`, `core::distance`, `core::isInside` e
     `core::intersects` con il record), come `bbox` e `snaps` in PT30
     (2026-11-16, punto 2): PT13 modifica anche
     `script/src/question_table.cpp`, solo per queste tre domande; per i
     cinque tipi di prima della 0.8 le risposte non cambiano. Scartato un
     pacchetto a parte prima di PT13.
- **2026-11-17 — Domande di PT43 annunciate prima del lavoro.** Codex si
  ferma su RT43 nella pull request #855: le domande `hatch-boundary` e
  `hatch-contours` della scheda [PT43](tappe/0.8/PT43-contorni-dei-retini.md),
  punto 5, non sono né nel catalogo né in `kQuestions`, e i casi risultano
  non validi invece che in attesa. Il responsabile sceglie la prima uscita
  proposta, un pacchetto di soli annunci sul modello di F9 e F11: il pacchetto
  fuori tappa [F12](tappe/fuori-tappa/F12-annuncio-domande-contorni.md) (#859)
  le descrive in [verifica/domande.md](verifica/domande.md), «Retini (tappa
  0.8)», esattamente come le specifica PT43, punto 5, e le annuncia in
  `kQuestions` con funzione nulla, così rispondono
  `error: question not implemented yet`. PT43 le realizza e toglie
  l'annuncio; RT43 (#739) dipende da F12 e lo riprende il responsabile dalla
  chat di Codex. Scartata la divisione di PT43 in un pacchetto di annunci e
  uno di lavoro, e l'avvio di PT43 prima dei riferimenti, contro l'ADR 0011.

- **2026-11-17 — Gli MTEXT con estrusione verso il basso restano grezzi.**
  Per PT14 ([#689](https://github.com/Matleyx78/tecnigrafo/issues/689)) il
  responsabile decide che un `MTEXT` con estrusione `(0,0,-1)` resta non
  gestito e si conserva grezzo, come quelli con le altre estrusioni diverse da
  `(0,0,1)`. `core::MText` non può rappresentare il testo specchiato: inoltre
  il gruppo 10 e il vettore 11/21 sono nel sistema globale e non possono essere
  convertiti come geometria OCS. Scartata la rappresentazione leggibile ma non
  corrispondente al DXF. La scheda
  [PT14](tappe/0.8/PT14-mtext-dxf.md) richiede il caso verso il basso fra i test.
  Anche l'oracolo ezdxf classifica non gestito un `MTEXT` con estrusione
  `(0,0,-1)`. Questo estende all'oracolo l'eccezione del 2026-11-16: PT14 può
  modificare `ezdxf_attesi.py` e, solo per il self-test di questa regola,
  `controlla_casi.py`.

- **2026-11-18 — Entità esplose con i loro extras.** Claude si ferma su PT29
  ([#719](https://github.com/Matleyx78/tecnigrafo/issues/719)): la scheda
  vuole che le entità esplose entrino nel disegno con le loro proprietà ed
  `extras` e che le entità grezze del blocco si copino, ma `edit::Editor` non
  può aggiungere né gli extras di un'entità nuova né un'entità grezza, e la
  regola di [PT7](tappe/0.8/PT7-tabelle-edit.md) vieta di toccare
  `editor.*`. Il responsabile sceglie l'uscita A: PT29 aggiunge, come
  eccezione a quella regola, `core::EntityId Editor::addRecord(core::EntityRecord)`
  (handle e chiave d'ordine nuovi, proprietà ed extras del record) e
  `core::EntityId Editor::addRaw(core::RawEntity)` (handle e chiave d'ordine
  nuovi, gruppo 5 riscritto con il nuovo handle), annullabili come `add()`,
  con i test in `tests/edit/editor_test.cpp`; `io/src/dxf_write.cpp` riscrive
  il proprietario (330) delle entità grezze del disegno con lo spazio
  modello, come `setOwner` fa per i blocchi, con un test in `tests/io`. La
  scheda [PT29](tappe/0.8/PT29-explode-blocchi-quote.md) lo scrive nei punti
  3 e 4. Scartata l'uscita B, che rifiutava l'esplosione di ogni blocco con
  extras oltre ai gruppi 102 o con entità grezze, cioè di quasi ogni blocco
  letto da un DXF (gruppo 330).

- **2026-11-18 — Versioni `X.Y.Z`: correzioni e completamenti.** Con la tappa
  0.8.1 ([#888](https://github.com/Matleyx78/tecnigrafo/issues/888)) il
  responsabile precisa la regola delle versioni con tre numeri: una versione
  `X.Y.Z` contiene correzioni di bug **e completamenti**, cioè parti di
  funzioni già presenti che una tappa ha lasciato fuori esplicitamente, o
  lacune rispetto ad AutoCAD che il responsabile giudica importanti per l'uso
  reale; mai funzioni di un'area nuova. La 0.8.1 non è quindi un'eccezione. Per
  una tappa con tre numeri il tag è `vX.Y.Z` e la versione nel `CMakeLists.txt`
  è `X.Y.Z`, come si era già fatto a mano per la 0.7.5
  ([ROADMAP.md](ROADMAP.md), "Cosa si può fare fuori dalla tappa aperta" e
  "Chiudere una tappa"; [GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md), B12).
- **2026-11-19 — PT29 aspetta PT21 e PT26.** Claude si ferma su PT29
  ([#719](https://github.com/Matleyx78/tecnigrafo/issues/719)) con il codice
  scritto: i due casi di RT29 preparano il disegno con `-INSERT` (PT21,
  [#705](https://github.com/Matleyx78/tecnigrafo/issues/705)) e `DIMLINEAR`
  (PT26, [#713](https://github.com/Matleyx78/tecnigrafo/issues/713)), che non
  erano fra le dipendenze di PT29, e falliscono prima di `EXPLODE`. Il
  responsabile sceglie l'uscita B: «Dipende da» di
  [PT29](tappe/0.8/PT29-explode-blocchi-quote.md) e la tabella del piano
  aggiungono PT21 e PT26, e il pacchetto riprende dal ramo già pubblicato
  quando sono uniti tutti e due. Scartate l'uscita A (PT29 lascia in
  `tests/verifica/in-attesa/0.8-RT29.txt` una riga per caso con l'issue del
  comando che manca, e PT21 e PT26 la tolgono) e l'uscita C (RT29 riscrive i
  casi senza i comandi di altri pacchetti).

- **2026-11-19 — Perimetro delle entità grezze di PT29 e spazio carta.**
  Codex ferma il primo giro di revisione della pull request di PT29
  ([#907](https://github.com/Matleyx78/tecnigrafo/pull/907)) su due buchi: per
  annullare `Editor::addRaw` servono operazioni su `core::Document` non
  elencate nella scheda, e riscrivere il gruppo 330 di ogni entità grezza
  sposterebbe nello spazio modello quelle appartenenti a un `BLOCK_RECORD`
  `*Paper_Space…`. Il responsabile sceglie entrambe le uscite A: PT29 include
  `core/include/tg/core/document.hpp`, `core/src/document.cpp` e
  `tests/core/document_test.cpp`, con `Document::addRaw` e
  `Document::removeRaw` limitate a rendere annullabile e ripristinabile
  `Editor::addRaw`; `io/src/dxf_write.cpp` non riscrive il 330 delle entità
  grezze appartenenti ai `BLOCK_RECORD` `*Paper_Space…`, che restano nello
  spazio carta secondo l'ADR 0006. I test di `Document` e della scrittura DXF
  fissano entrambe le regole. Scartato lasciare quei file fuori dal perimetro
  o spostare nello spazio modello le entità grezze dello spazio carta.

- **2026-11-19 — Scala di `-INSERT` e domande dopo il punto come AutoCAD.**
  Claude si ferma su PT21
  ([#705](https://github.com/Matleyx78/tecnigrafo/issues/705)): i casi di
  RT21 moltiplicano per il fattore delle unità anche la scala scritta, mentre
  la scheda lo faceva solo per quella proposta, e finiscono il comando al
  punto d'inserimento, mentre AutoCAD dopo il punto chiede scala e rotazione.
  Il responsabile sceglie la B, come AutoCAD: la scala proposta è sempre
  `<1>` e ogni fattore di scala, scritto o proposto, si moltiplica per il
  fattore delle unità; dopo il punto d'inserimento `-INSERT` chiede scala X
  (con *Corner*/*XYZ* e l'angolo opposto, la cui diagonale parte dal punto
  d'inserimento), scala Y e rotazione, salvo quelle già date con *Scale* e
  *Rotate* ([0.8-PT21](tappe/0.8/PT21-comando-insert.md)). Corregge la
  decisione del 2026-11-13, «Buchi della revisione della #756», punto 3: la
  conversione delle unità non sta nella scala proposta ma nella scala
  dell'inserimento. Scartate la scheda com'era (proposta uguale al fattore,
  valore scritto senza conversione) e la regola mista dei casi (proposta
  uguale al fattore e valore scritto moltiplicato anche lui). I casi di RT21
  ([#704](https://github.com/Matleyx78/tecnigrafo/issues/704)) si correggono
  a parte; il pacchetto riparte con il loro merge.
- **2026-11-19 — Le proposte di metodo della 0.8.** Il responsabile decide le
  proposte della [#764](https://github.com/Matleyx78/tecnigrafo/issues/764)
  (commento «Decisioni del responsabile sulle proposte della 0.8»), da
  applicare nella pausa; le voci comuni valgono anche in solid-space
  ([solid-space#301](https://github.com/Matleyx78/solid-space/issues/301)).
  Nella pull request dei documenti:
  - *Analisi di una CI rossa*: se causa e correzione stanno solo nei file del
    pacchetto, non cambiano scheda, ADR, contratto, caso di riferimento o
    regola, e la strada è una sola, il revisore passa le correzioni
    all'esecutore senza `decisione`, con una riga di motivo; si ferma sempre
    alla seconda analisi sulla stessa pull request
    ([agenti/catena.md](agenti/catena.md)).
  - *Prima del merge*: se dopo l'ultima CI verde su `main` è entrato altro che
    tocca codice o `tests/verifica/`, si aggiorna con `main` e si aspetta la
    CI; niente protezione di `main`
    ([GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md), A3).
  - *Preparazione della tappa*: prova a secco dei riferimenti in ogni scheda,
    con la riga delle risposte condivise (il paragrafo «Risposte condivise» a
    sé non si scrive); onda 0 per gli strumenti mancanti; pacchetti trasversali
    in testa, in coda solo con un motivo; fino a 8 catene in parallelo come
    obiettivo; DXF di prova pubblicati prima dell'apertura; revisione del piano
    dell'altro agente in un solo giro, con sei punti; le prove in AutoCAD LT dei
    rami da registrare restano un'abitudine, non una regola
    ([LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md), "Preparare il piano";
    [tappe/0000-pacchetto.md](tappe/0000-pacchetto.md);
    [tappe/0000-modello.md](tappe/0000-modello.md), sezione 6;
    [agenti/revisione.md](agenti/revisione.md), "Revisione del piano";
    [GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md), B1, B4, B4a, B6).
  - *Regole numeriche* in un documento unico,
    [REGOLE-NUMERICHE.md](REGOLE-NUMERICHE.md), raccolto una volta da questo
    registro; ogni regola nuova si scrive lì.
  - *Pacchetti che estendono una fonte di verifica* a più di due tipi o tabelle
    nuove: si dividono, un pacchetto per gruppo di tipi
    ([LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md), "Modello e impegno").
  - *Autoprove*: raccolgono e stampano tutti i controlli falliti prima di
    uscire ([agenti/comandi.md](agenti/comandi.md)); la correzione di
    `controlla_casi.py` va nell'onda 0 della 0.8.1, con il pacchetto che
    estende l'oracolo per la `SPLINE`.

  Nella pull request di codice e CI, a parte: Claude pubblica con `RELAY_PAT`;
  `scripts/ci-attendi.sh` riconosce `action_required` e si ferma senza
  `decisione`; «Submodule pointer» in un workflow suo, con `edited`; issue
  automatica «main rosso». Alla chiusura della 0.8.1 si contano gli arresti
  per strumenti mancanti e per dipendenza, e si confrontano con la 0.8.
- **2026-11-20 — Home di F6 con i comandi della 0.8.** Riallineando
  [F6](tappe/fuori-tappa/F6-aspetto-dell-interfaccia.md)
  ([#800](https://github.com/Matleyx78/tecnigrafo/pull/800)) dopo
  [PT39](tappe/0.8/PT39-icone-e-voci-1.md) e
  [PT45](tappe/0.8/PT45-icone-e-voci-2.md), la scheda Home non stava più in
  1600 px. Il responsabile sceglie la disposizione di AutoCAD: in *Draw* i
  quattro pulsanti grandi del riferimento e *Ellipse* e *Hatch* piccoli con la
  sola icona; in *Annotation* *Text* con una tendina che offre anche
  *Multiline Text*; il gruppo *Block* in una scheda sua, *Insert*. Le icone
  di *Linear* e *Aligned* si ridisegnano con le frecce. Scartati: lasciare
  Home com'era, che sta solo da circa 1900 px; compattare Home tenendo
  *Block*, che non bastava. Il verbale è in
  [F6-stato.md](tappe/fuori-tappa/F6-stato.md), "Dopo PT39 e PT45".
- **2026-11-21 — Sottomodulo al tag alla chiusura.** Alla chiusura di una
  tappa di solid-space, la pull request di chiusura della tappa gemella di
  Tecnigrafo porta `third_party/solid-space` al tag della versione appena
  pubblicata: ogni versione di Tecnigrafo punta così a una versione pubblicata
  di solid-space. La chiusura della 0.8 (#914) l'ha già fatto con `v0.3.0`
  (proposta del 20 novembre nella
  [#764](https://github.com/Matleyx78/tecnigrafo/issues/764);
  [LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md), "Chiudere la tappa";
  [ROADMAP.md](ROADMAP.md), "Chiudere una tappa";
  [GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md), B12).
- **2026-11-21 — Grafica a lato in ogni tappa.** La prova di F6
  ([#658](https://github.com/Matleyx78/tecnigrafo/issues/658)), che ha
  viaggiato a lato della 0.8, è stata positiva. In ogni tappa di Tecnigrafo si
  può aprire un pacchetto fuori tappa che lavora solo sull'aspetto
  dell'interfaccia e corre in parallelo ai pacchetti; alla fine si riallinea
  con `main`, porta l'aspetto anche sui comandi nuovi e si unisce una volta
  sola (commento del responsabile del 20 novembre nella
  [#888](https://github.com/Matleyx78/tecnigrafo/issues/888);
  [ROADMAP.md](ROADMAP.md), "Cosa si può fare fuori dalla tappa aperta"). È
  la decisione che la voce del 2026-11-11 «L'aspetto dell'interfaccia si
  corregge fuori tappa, in locale (F6)» lasciava alla chiusura di F6: la tappa
  dedicata alla grafica non serve più, la galleria approvata confrontata dalla
  CI resta fuori, e la
  [#655](https://github.com/Matleyx78/tecnigrafo/issues/655) si chiude.
- **2026-11-21 — Pareggio fra due semirette del polare.** Nella revisione del
  documento delle regole numeriche
  ([#916](https://github.com/Matleyx78/tecnigrafo/pull/916)) Codex trova che
  l'[ADR 0033](adr/0033-nuovi-snap-e-tracciamento-polare.md), punto 9, dice
  solo che fra due semirette vince la più vicina: con base `(0,0)`, passo 90°
  e puntatore `(5,5)` le due sono alla stessa distanza. Il responsabile
  conferma il comportamento del programma dalla tappa 0.7, già fissato da un
  test: vince la semiretta in senso orario, e il punto va su `(5,0)`
  ([REGOLE-NUMERICHE.md](REGOLE-NUMERICHE.md), sezione 4, «Orto e polare»).
  Scartata un'altra regola, che avrebbe chiesto un pacchetto per cambiare
  codice e test.
- **2026-11-21 — Una chat per i due repository, nella pausa dopo la 0.8.** Per
  applicare le decisioni della
  [#764](https://github.com/Matleyx78/tecnigrafo/issues/764) anche in
  solid-space
  ([solid-space#301](https://github.com/Matleyx78/solid-space/issues/301)), il
  responsabile autorizza la chat del progetto che lavora su Tecnigrafo a
  scrivere anche in solid-space, con una pull request di documenti e una di
  codice e CI, seguendo l'AGENTS.md di solid-space. È una deroga per questa
  pausa, come quella del 2026-11-11; [AGENTS.md](../AGENTS.md), «Dove puoi
  scrivere», non cambia.
- **2026-11-21 — Codice e CI della pausa dopo la 0.8.** Applicato il gruppo 2
  delle decisioni del 2026-11-19: `claude.yml` passa `RELAY_PAT` anche
  all'azione, così i push di Claude partono come quelli del responsabile;
  `scripts/ci-attendi.sh` riconosce `action_required`, scrive una volta «CI da
  approvare» nella pull request e dopo 20 minuti esce con 6; «Submodule
  pointer» sta in `.github/workflows/puntatore.yml`, con `edited`, e `ci.yml`
  parte solo con `opened`, `synchronize` e `reopened`;
  `.github/workflows/main-rosso.yml` apre e chiude la issue «main rosso». Le
  fermate per approvazione e per `main` rosso sono senza `decisione`
  ([AGENTS.md](../AGENTS.md), «Quando fermarsi»;
  [agenti/catena.md](agenti/catena.md), «Fermate senza decisione»).
- **2026-11-21 — 0.8.1 e 0.8.2 divise fra kernel e no.** Nella pausa dopo la
  0.8 il responsabile ridistribuisce il contenuto delle due tappe con tre
  numeri ([#888](https://github.com/Matleyx78/tecnigrafo/issues/888)): tutto
  ciò che non chiede nulla a solid-space va nella 0.8.1, le curve nella 0.8.2.
  - **0.8.1**, senza richieste a solid-space (salta B2–B5 di
    [GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md)): pannello delle proprietà
    e `QSELECT` per i tipi della 0.8 e `-HATCHEDIT`
    ([#913](https://github.com/Matleyx78/tecnigrafo/issues/913)), comandi
    degli attributi, editor del testo con i formati e `TEXTEDIT`
    ([#662](https://github.com/Matleyx78/tecnigrafo/issues/662)), griglia,
    snap alla griglia e icona dell'UCS
    ([#664](https://github.com/Matleyx78/tecnigrafo/issues/664)), snap
    *Vicino*, *Prolungamento* e *Parallelo*
    ([#665](https://github.com/Matleyx78/tecnigrafo/issues/665)), segno sul
    vertice corrente di *Current Vertex*
    ([#799](https://github.com/Matleyx78/tecnigrafo/issues/799)), *Last* e
    *Previous*, calamita degli snap, prefisso `#`, contorni evidenziati in
    `-HATCH`, alias brevi, `ELLIPSE` nel manuale, e `RECTANG` e `POLYGON`,
    spostati dalla 0.8.2 perché non chiedono nulla al kernel.
  - **0.8.2**, con la tappa gemella di solid-space: `SPLINE` completa
    ([#888](https://github.com/Matleyx78/tecnigrafo/issues/888)), ellissi nei
    comandi di modifica
    ([#663](https://github.com/Matleyx78/tecnigrafo/issues/663)), `BREAK` e
    `LENGTHEN` nuovi, contorni dei retini con ellissi e spline, tipi di linea
    e larghezze continui negli inserimenti stirati
    ([#762](https://github.com/Matleyx78/tecnigrafo/issues/762)). Stanno
    insieme perché l'offset dell'ellisse è una spline e la lunghezza d'arco
    serve a #762, a `LENGTHEN` e alla spline: tagliare in mezzo lascerebbe
    pezzi per dopo.
  - **Prestazioni di solid-space**
    ([solid-space#304](https://github.com/Matleyx78/solid-space/issues/304)):
    fuori tappa in solid-space, mentre lavora la 0.8.1, come correzione di
    una tappa chiusa; la gemella della 0.8.2 aggiunge anelli curvi proprio a
    `detectBoundary` e `clipToRegion`.
  - **Onda 0:** la correzione di `controlla_casi.py` resta nell'onda 0 della
    0.8.1; l'oracolo `ezdxf` per la `SPLINE` va nell'onda 0 della 0.8.2.
    Corregge la voce del 2026-11-19, «Le proposte di metodo della 0.8»,
    *Autoprove*.

  Le schede sono [0.8.1](tappe/0.8.1-completamenti.md) e
  [0.8.2](tappe/0.8.2-curve.md). Scartato tenere le curve nella 0.8.1: tutto
  avrebbe aspettato il contratto più pesante, il bug #913 compreso.
- **2026-11-21 — Testo formattato, griglia, snap e attributi della 0.8.1.**
  Le decisioni del responsabile sul perimetro della
  [0.8.1](tappe/0.8.1-completamenti.md), una per voce:
  1. *Formati del testo* (#662): sì, nel disegno e nell'editor: grassetto,
     corsivo, sottolineato, sopralineato, barrato; altezza, colore, fattore di
     larghezza, obliquo, spaziatura; frazioni impilate (`a/b`, `a#b`, `a^b`).
     Un `\f` con un nome qualsiasi si disegna con Liberation Sans, con le
     varianti Bold, Italic e BoldItalic della stessa famiglia e licenza del
     Regular (ADR 0013, un font solo), e il nome resta nel valore. Restano
     fuori le colonne e le tabulazioni o rientri di paragrafo (`\p…;`), che si
     conservano. Un ADR nuovo aggiorna l'impaginazione dell'ADR 0046; le quote
     con testo formattato cambiano grafica come in AutoCAD. Scartato l'editor
     senza formati, che avrebbe dovuto perdere i codici o mostrarli grezzi.
  2. *Stato di griglia e snap* (#664): nel disegno, come AutoCAD. `GRIDMODE`,
     `GRIDUNIT`, `SNAPMODE`, `SNAPUNIT` e `UCSICON` stanno nella voce
     `*ACTIVE` della `VPORT`, letti e scritti, con il resto della voce intatto
     (ADR 0006), e nel formato nativo; `F7` e `F9` cambiano il disegno
     corrente, non entrano nell'annullamento e lo segnano modificato. Un
     disegno nuovo prende i valori di `acadiso.dwt` (griglia accesa, snap
     spento, passi 10, `UCSICON` acceso), da confermare in AutoCAD LT.
     Scartata la preferenza del programma.
  3. *Passo della griglia* (#664): `GRIDUNIT` fisso; griglia adattiva
     (`GRIDDISPLAY` bit 2, acceso) e suddivisione (bit 4, spento); linee
     principali ogni `GRIDMAJOR` (5); nella `VPORT` i gruppi 60 e 61, da
     verificare sui DXF di prova, con gli altri bit conservati. Il passo
     automatico di oggi sparisce. Fuori la griglia a punti (`GRIDSTYLE`).
  4. *Assi* (#664): per difetto l'icona dell'UCS come AutoCAD (frecce X rossa
     e Y verde con le lettere, grandezza fissa in pixel, nell'origine o
     nell'angolo in basso a sinistra se l'origine è fuori vista o con
     *Noorigin*); `UCSICON` è un dato del disegno (gruppo 74 della `VPORT`);
     la scelta fra icona e rette di oggi è una preferenza del programma; l'icona
     riceve origine, due direzioni e due lettere dal sistema di riferimento
     attivo, così servirà anche allo schizzo del 3D. Misura e forma da una
     schermata di AutoCAD LT.
  5. *Verifica e perimetro di `SNAP` e `GRID`* (#664): nessuna direttiva nuova;
     gli script usano `SNAPMODE`, `SNAPUNIT`, `GRIDMODE` e `SNAP`, i punti si
     danno con `!click`, i tasti con `!key F7` e `!key F9`; il nodo è
     deterministico ([REGOLE-NUMERICHE.md](REGOLE-NUMERICHE.md), sezione 3);
     uno snap a oggetto trovato vince sulla griglia e le coordinate scritte
     non si toccano; griglia con orto e polare da provare in AutoCAD LT; il
     rapporto ha una riga di stato e una domanda `grid`. Dentro passo X e Y
     (*Aspect*), *ON*/*OFF*, `SNAPBASE`; fuori stile isometrico e snap polare,
     conservati; con `SNAPANG` diverso da 0 griglia e snap restano diritti, e
     il manuale lo dice.
  6. *Snap* (#665): priorità a tre livelli (snap di punto entro l'apertura;
     poi centro e inserimento; poi *Vicino*), che estende l'ADR 0033, punto 5;
     *Vicino* spento per difetto, `nea` in `!osnap` e nelle domande, anche
     sulla geometria generata; centro contro *Vicino* sul bordo di un cerchio
     da provare in AutoCAD LT. *Prolungamento* e *Parallelo* entrano nella
     0.8.1; fuori *Nodo* (manca l'entità `POINT`) e l'intersezione apparente.
  7. *Attributi*: `-ATTDEF` e `TEXTEDIT` su un `ATTDEF`; domande
     all'inserimento con `ATTREQ`, predefinito 0 come la decisione del
     2026-11-11, da verificare in AutoCAD LT (in AutoCAD vale 1); pannello
     Proprietà con gli attributi dell'inserimento; `TEXTEDIT` e doppio clic su
     un inserimento aprono una finestra con etichette e valori; `-ATTEDIT` uno
     per uno e globale; `ATTSYNC` (si aggiungono gli attributi nuovi, si
     tolgono gli spariti, chi ha la stessa etichetta tiene il valore e
     riprende posizione e proprietà); `ATTDISP`; `BATTMAN`, con le operazioni
     annullabili sulla definizione (ordine, modifica, rimozione), insieme ad
     `ATTSYNC`. Fuori `EATTEDIT` completo, estrazione dei dati e attributi
     multiriga. Completa l'ADR 0045, punto 6, «Restano fuori». Scartato
     `BATTMAN` nel pacchetto di grafica a lato: non è solo aspetto.
  8. *Proprietà* (#913): nomi dei tipi con un test che li impone; proprietà
     proprie di `ELLIPSE`, `SOLID` (con *Current Vertex*), `MTEXT`, `ATTDEF`,
     `INSERT` (anche il nome, che sostituisce la definizione), quote (stile,
     testo sostitutivo, rotazione del testo) e `HATCH` (motivo, scala, angolo,
     origine, stile delle isole); `-HATCHEDIT` con *Properties*, *Origin* e
     *Style*. Fuori le opzioni sui contorni e sull'associatività, l'ordine di
     disegno e le sovrascritture delle variabili di quota nel pannello.
  9. *Voci piccole*: *Last* (ultima entità creata visibile) e *Previous*
     (ultimo gruppo del documento), anche negli script; calamita accesa per
     difetto, nelle Impostazioni (bit 4 di `AUTOSNAP`), che muove solo il
     cursore; `#` e `*` per l'assoluto con l'immissione dinamica; in `-HATCH`
     contorni e isole trovati, o oggetti scelti, evidenziati fino a `Invio` o
     `Esc`; #799 come la issue, anche per i vertici del `SOLID`; alias di
     AutoCAD dei comandi della 0.8 e della 0.8.1, controllati sull'`acad.pgp`
     di AutoCAD LT; `RECTANG` con *Chamfer*, *Fillet*, *Width*, *Area*,
     *Dimensions*, *Rotation*, *Elevation* e *Thickness* (gruppi 38 e 39);
     `POLYGON` da 3 a 1024 lati, *Inscribed*, *Circumscribed* ed *Edge*.
- **2026-11-21 — Curve della 0.8.2.** Le decisioni del responsabile sul
  perimetro della [0.8.2](tappe/0.8.2-curve.md):
  1. *Ellissi nei comandi di modifica* (#663): `FILLET` con la regola dell'ADR
     0035, punto 13, estesa all'ellisse (gli archi d'ellisse si tagliano ai
     punti di tangenza, l'ellisse intera no, da verificare in AutoCAD LT);
     `TRIM` ed `EXTEND` con l'ellisse come limite e come oggetto (l'ellisse
     intera tagliata diventa un arco d'ellisse, l'arco si prolunga lungo la sua
     ellisse); `OFFSET` di un'ellisse o di un arco d'ellisse dà una `SPLINE`
     approssimata, con la tolleranza del contratto di solid-space; `CHAMFER`
     resta sugli oggetti lineari, come AutoCAD; `JOIN` unisce gli archi della
     stessa ellisse come quelli dello stesso cerchio, e un'unione mista con
     ellissi o spline dà una `SPLINE`.
  2. *`BREAK` e `LENGTHEN`*, assenti finora, entrano come comandi nuovi per
     tutti i tipi: `BREAK` con *First point* e `@`, e sul cerchio e
     sull'ellisse intera toglie il tratto in senso antiorario; `LENGTHEN` con
     *DElta*, *Percent*, *Total* e *DYnamic* su linee, archi, polilinee aperte,
     archi d'ellisse e spline aperte (la spline da provare in AutoCAD LT).
  3. *`SPLINE`*: confermato il perimetro della #888, con le precisazioni della
     [scheda](tappe/0.8.2-curve.md). Fuori le spline 3D (grezze), l'opzione
     *Object* e *Fit*, *Spline* e *Decurve* di `PEDIT` (polilinee pesanti, non
     gestite), il menu dei grip e `BLEND`.
- **2026-11-21 — Esiti dei DXF di prova e della seduta della 0.8.1.** Con i
  DXF di prova e la seduta in AutoCAD della
  [#920](https://github.com/Matleyx78/tecnigrafo/issues/920)
  ([tappe/0.8.1/dxf-di-prova.md](tappe/0.8.1/dxf-di-prova.md)) il responsabile
  chiude le domande aperte della voce «Testo formattato, griglia, snap e
  attributi della 0.8.1»:
  1. *Vicino sul testo*: come AutoCAD, che sul testo multiriga non aggancia
     *Vicino* («Punto non valido»): niente *Vicino* su `MTEXT`; su `TEXT` lo
     stesso, da controllare nella prova a secco.
  2. *Griglia di un disegno nuovo*: i valori della copia di fabbrica di
     `acadiso.dwt` (AutoCAD 2021): griglia accesa, `GRIDUNIT` e `SNAPUNIT` 10,
     snap spento, `SNAPBASE` 0,0, `SNAPANG` 0, **`GRIDDISPLAY` 3** (adattiva e
     oltre i limiti, suddivisione spenta), `GRIDMAJOR` 5, `UCSICON` 3.
  3. *Snap polare*: `SNAPTYPE` non sta nel DXF (è del profilo, come
     `OSMODE`), quindi non c'è niente da conservare nel file; lo snap polare
     resta fuori dalla 0.8.1. Lo stile isometrico (`SNAPSTYL`, `SNAPISOPAIR`,
     gruppi 77 e 78 della `VPORT`) e `SNAPANG` restano conservati.
  4. *`ATTREQ`*: predefinito **1**, come AutoCAD (valore di fabbrica anche in
     LT secondo la guida di Autodesk): `-INSERT` chiede i valori degli
     attributi. Gli script che non li vogliono mettono `ATTREQ` 0 in testa,
     come quelli di AutoCAD; i casi di verifica della 0.8 che inseriscono
     blocchi con attributi si controllano nella prova a secco. Sostituisce il
     «predefinito 0» del punto 7 della voce citata.
  5. *Snap alla griglia con orto e polare*: le prove della seduta non valgono
     (lo snap non arrotondava nemmeno da solo). Regola: il punto del puntatore
     va prima sul nodo della griglia, poi l'orto o il polare lo proiettano; con
     l'orto un nodo resta un nodo. Da confermare con una prova in AutoCAD LT
     prima del pacchetto.
  6. *Alias*: solo quelli dell'AutoCAD inglese, come i nomi dei comandi di
     Tecnigrafo (quelli del [catalogo di parità](parita/comandi.md)).
     L'AutoCAD italiano ha alias propri (per esempio `T` per `TEXT` e `MT` per
     `TEXTEDIT`), che non si usano.
  7. *Centro contro Vicino*: come AutoCAD, che con centro e *Vicino* accesi e
     il puntatore sul bordo di un cerchio mostra *Vicino*. Nella priorità degli
     snap *Vicino* passa prima di centro e inserimento
     ([REGOLE-NUMERICHE.md](REGOLE-NUMERICHE.md), sezione 4); cambia il punto
     6 della voce citata.
- **2026-11-22 — Decisioni D1–D10 del piano della 0.8.1.** Prima
  dell'apertura della [0.8.1](tappe/0.8.1-completamenti.md) (sezione 5,
  «Decisioni del responsabile»), sulle proposte degli ADR 0054–0057, delle
  schede e del verbale di revisione del piano
  ([#924](https://github.com/Matleyx78/tecnigrafo/pull/924)), il responsabile
  decide:
  1. *Impaginazione del testo formattato* (D1, ADR 0054, punto 3): regole
     nostre in unità dell'altezza, con i numeri dell'ADR (interlinea `5/3 · H`,
     numeratore a `4/3 · h`, linea della frazione a `7/6 · h`, decorazioni a
     `−0,2`, `1,2` e `0,5 · h`), valori attesi calcolati con le misure di
     Liberation Sans; da AutoCAD si prende solo la **struttura** (quali pezzi,
     quali formati, che cosa sta sulla stessa riga quando le larghezze non
     cambiano la scelta). Scartate le posizioni di AutoCAD con una tolleranza
     (le larghezze differiscono del 4,1 %) e la scala dei font sull'altezza
     delle maiuscole di Arial, che cambierebbe ogni caso di testo dalla 0.4.
  2. *`TEXTEDIT` dalla riga di comando* (D2, ADR 0054, punto 6): la forma di
     Tecnigrafo come l'ADR la propone, dentro `TEXTEDIT`, per gli script e
     quando la finestra non c'è. Scartato un comando a parte `-TEXTEDIT`, che
     AutoCAD non ha.
  3. *Snap alla griglia con il tracciamento* (D3, ADR 0055, punto 4): prima il
     nodo, poi le guide, come l'orto e il polare; l'incrocio di due guide resta
     il suo punto. Le prove in AutoCAD LT dello snap alla griglia con orto,
     polare e tracciamento non servono più: la regola sta in piedi da sola
     (cambia il punto 5 della voce del 2026-11-21 «Esiti dei DXF di prova e
     della seduta della 0.8.1»).
  4. *`AFLAGS` all'avvio* (D4, ADR 0056, punto 2): 16, come AutoCAD 2021
     (*Lock position* acceso).
  5. *Prolungamento per difetto* (D5, ADR 0057, punto 1): spento, come
     *Vicino* e *Parallelo*, così i casi del tracciamento della 0.8 non
     cambiano; `acadiso.dwt` lo accende (`OSMODE` 4133).
  6. *Pareggi fra le guide* (D6, ADR 0057, punto 4): a pari distanza vince la
     guida, o l'incrocio, che usa l'acquisizione più recente; fra guide della
     stessa acquisizione vince il prolungamento.
  7. *Pareggi di Vicino* (D7, ADR 0057, punto 2): fra due curve l'id più alto,
     come il clic; dentro una polilinea il primo segmento, come la domanda
     `closest`.
  8. *Direzioni di `RECTANG` e `POLYGON`* (D8): con `cardinalSinCos`, così i
     quarti di giro danno vertici esatti, come `ROTATE`.
  9. *Griglia adattiva con `GRIDMAJOR` 1* (D9, ADR 0055, punto 5, dal verbale
     di revisione): la griglia non sparisce, perché con lo snap acceso un
     punto «pilotato» senza griglia visibile confonde; il passo si moltiplica
     per 5, il `GRIDMAJOR` di `acadiso.dwt`, finché le linee non sono più
     rade della soglia, e ingrandendo non si suddivide. Nessuna prova in
     AutoCAD: con un comportamento corretto e motivato, che cosa fa AutoCAD in
     questo caso non conta. Scartata la griglia che non si disegna sotto la
     soglia.
  10. *Retino con un motivo non generabile* (D10, dal verbale di revisione):
      scala e angolo si cambiano trasformando in proporzione le famiglie del
      file (scala nuova / vecchia, rotazione nuova − vecchia, intorno
      all'origine del retino), che dà lo stesso risultato di AutoCAD; scartato
      il rifiuto, che su un DXF vero farebbe sembrare rotta la funzione.

  D3, D6, D7, D8, D9 e D10 sono in [REGOLE-NUMERICHE.md](REGOLE-NUMERICHE.md);
  gli ADR 0054–0057 e le schede della 0.8.1 sono corretti senza le marche.
- **2026-11-22 — Esiti della seconda seduta in AutoCAD della 0.8.1.** Con la
  seduta in AutoCAD 2021 della sezione 5 del piano della
  [0.8.1](tappe/0.8.1-completamenti.md) («Che cosa prepara il responsabile»,
  punto 2), con quattro DXF nuovi in `dxf-test-file` e le cronologie dei
  messaggi ([tappe/0.8.1/dxf-di-prova.md](tappe/0.8.1/dxf-di-prova.md),
  «Seconda seduta in AutoCAD»), il responsabile decide sui punti in cui AutoCAD
  e le schede non dicevano la stessa cosa:
  1. *Distanza scritta lungo il prolungamento di un arco* (ADR 0057, punto 4;
     PT31): come AutoCAD, si misura **lungo l'arco** dall'estremo acquisito
     (10 su raggio 20 dà 0,5 rad), invece della direzione dal punto base al
     puntatore.
  2. *Raggio maggiore sotto il minore nel pannello* (PT22): gli assi si
     **scambiano**, come con i grip (REGOLE-NUMERICHE.md, sezione 2, punto 7).
     AutoCAD 2021 lo rifiuta («Modellazione generale non riuscita.») e lascia
     l'ellisse com'era; Tecnigrafo resta coerente con i grip.
  3. *Area di un arco d'ellisse* (PT22): come AutoCAD, quella del **segmento**
     chiuso dalla corda, `a · b / 2 · (Δt − sin Δt)`, non del settore (12,7295
     per l'arco 45°–135° di un'ellisse 20 × 10).
  4. *Blocco di un inserimento nel pannello* (PT24): **modificabile**, tenendo
     punto, scale, rotazione e gli `ATTRIB` così come sono. Nel palette di
     AutoCAD 2021 il *Nome* è in grigio, con gli attributi e senza: è una
     scelta di Tecnigrafo.
  5. *`RECTANG` con uno smusso o un raccordo che non ci stanno* (PT35): come
     AutoCAD, nessun messaggio e una `LWPOLYLINE` di **8 vertici** con ogni
     angolo ripetuto due volte, senza smusso né raccordo.
  6. *Valori proposti da `RECTANG`* (PT35): come AutoCAD, cimatura e raccordo
     si propongono a vicenda: dopo un *Fillet* `r` la cimatura propone `r` e
     `r`, dopo una cimatura `a`, `b` il *Fillet* propone `a`.
  7. *`GRIDUNIT` negativo* (PT28): rifiutato con `Cannot set GRIDUNIT to that
     value.`, come `SNAPUNIT` con 0. AutoCAD lo accetta senza messaggi, ma un
     passo negativo non ha senso.

  Il resto della seduta conferma le schede o ne corregge la descrizione di
  AutoCAD senza scelte: i vertici di `RECTANG` vanno dal primo angolo lungo la
  x del rettangolo, poi all'angolo opposto, e il verso è antiorario solo con le
  due quote dello stesso segno (non sempre, come diceva la scheda); gli angoli
  dell'ellisse nel palette sono angoli veri; *Vicino* aggancia inserimenti,
  quote e `SOLID`, non `TEXT` né retini; richieste e messaggi di `GRID`,
  `SNAP`, `UCSICON`, `TEXTEDIT`, `-ATTDEF`, `ATTSYNC`, `-HATCHEDIT` e
  `POLYGON` sono quelli della seduta, tradotti. ADR 0054, 0055 e 0057 e le
  schede PT11, PT14, PT18, PT22, PT24, PT26, PT28, PT30, PT31, PT35 e PT36
  sono corretti.
- **2026-11-22 — Revisione delle interfacce PT4 della 0.8.1.** Sul verbale di
  Codex nella [#927](https://github.com/Matleyx78/tecnigrafo/issues/927) (7
  [bloccante], 8 [decisione], 2 [facoltativa], che non si trattano), con lo
  smistamento di Claude, il responsabile decide cinque punti, uno per commento
  nella issue:
  1. *Frazione nell'editor* (punto 2): un'unità sola, come in AutoCAD; il
     cursore la salta, la scelta la prende intera, si cancella intera (PT10).
  2. *Linea della frazione diagonale* (punto 3): da `(x, 0)`, sulla linea di
     base della riga, a `(x + w, 7/3 · h)`, la cima delle maiuscole del
     numeratore, con il punto medio a `7/6 · h` come la linea di `/` (ADR
     0054, punto 3; PT8).
  3. *Valore svuotato nell'editor* (punto 4): un `TEXT` o un `MTEXT` esistente
     svuotato e confermato si cancella, nello stesso passo `Textedit`, come
     AutoCAD (da confermare in LT; se LT dice altro, si segue LT); una quota
     torna alla misura. L'editor consegna il valore con un `TextInput`, anche
     vuoto; Invio resta `ConfirmInput` e tiene il valore (PT11, PT12).
  4. *Altezze assolute sotto una similitudine* (punto 5): il fattore `k`
     moltiplica anche gli argomenti di `\H<n>;`, e solo quelli, come lo stesso
     testo in un blocco scalato (si suppone come AutoCAD, da confermare in LT)
     (ADR 0054, punto 1; PT8).
  5. *Predefinito di `-HATCH`* (punto 6): `-HATCHEDIT` aggiorna `HPNAME` solo
     con un nome che `-HATCH` sa creare; `HPSCALE` e `HPANG` sempre (PT26).

  Il resto delle [decisione] lo decidono regole che ci sono già: codici
  nascosti o letterali come oggi e argomenti fuori dominio senza effetto,
  ingressi fuori dall'uso reale (2026-11-12; punto 1, PT7); righe vuote fuori
  da `~lines` e dal testo delle quote perché i casi di oggi restano verdi
  (punto 2, PT8); fascia di soglia sull'a capo e altezze nominali nelle quote
  (punto 3, PT8); origine cambiata come traslazione delle famiglie, da D10
  (punto 6, PT23); quota non rigenerabile che rifiuta la modifica (ADR 0047,
  punto 4; punto 7, PT23); etichette uguali con la prima che vale (P21 del
  2026-11-14), controlli di `scale-z` e `line-spacing` come nei comandi (ADR
  0036, punto 6) e gruppi non toccati intatti (ADR 0006) (punto 8, PT24). Sono
  buchi non visibili, che sceglie chi implementa, dove va il testo scritto
  accanto a un codice nascosto e la posizione del cursore su un a capo
  automatico (PT10).

  Le [bloccante] si correggono nelle schede: variante e spaziatura nel testo
  formattato e in tutte le visite (PT8, PT9); snap senza le forme del testo e
  con l'inserimento del multiriga (PT8); il formattatore di `report.cpp` (PT8);
  unità del valore e loro posizioni impaginate (PT7, PT8, PT10);
  `Command::textEditing()` nel disegno al posto di `Prompt::mtextEditing` nel
  protocollo, con valore e geometria separati (PT11, PT12); `Editor::replace`
  con gli extras, e salvataggio e riapertura nei test invece delle domande
  dopo `set-property` (PT22–PT26); origine e `$MEASUREMENT` in `withPattern`
  (PT23, PT26). ADR 0054 e schede PT3, PT7–PT12, PT22–PT26 corretti.
- **2026-11-22 — Rilettura della correzione PT4 della 0.8.1.** Dal verbale di
  Codex sulla [#993](https://github.com/Matleyx78/tecnigrafo/pull/993) (due
  [bloccante], due [decisione], una [facoltativa], che non si tratta): il
  responsabile decide che la misura di una quota, nell'editor, si vede come
  nel disegno ma è un'unità sola legata a `<>`, come una frazione e come il
  campo di AutoCAD (ADR 0054, punto 5; PT10). Gli spazi assorbiti da un a capo
  automatico restano unità raggiungibili, per la regola di PT10 che dà a ogni
  unità le sue posizioni. Le [bloccante] corrette: l'editor consegna Invio
  quando il valore non è cambiato, così un `MTEXT` già vuoto non si cancella
  (PT11, PT12); `target` vuoto anche per *Mtext* di una quota in costruzione
  (PT11). Dal secondo giro: la richiesta dell'editor porta anche il testo che
  sostituisce `<>`, già formattato, e solo la prima occorrenza di `<>` è la
  misura, come in `dimensionText` (PT10, PT11); una misura su più righe ha
  sempre e solo le sue due posizioni, e `Home`/`End` sulle righe interne
  portano a quelle, per la decisione appena presa (PT10).
- **2026-11-22 — Revisione delle interfacce PT5 della 0.8.1.** Sul verbale di
  Codex nella [#928](https://github.com/Matleyx78/tecnigrafo/issues/928)
  (tredici [bloccante] e sette [decisione]), il responsabile approva lo
  smistamento di Claude: alcune [decisione] le decide già una regola che c'è,
  e si applicano così. Nella [decisione] 1, fra etichette uguali vale la prima
  (2026-11-14, «Revisione delle interfacce PT4», P21): ogni `ATTDEF` prende il
  primo `ATTRIB` libero, quelli in più spariscono e ogni handle si usa una
  volta sola; l'`ATTRIB` che resta conserva i suoi dati non gestiti (ADR
  0006). Nella [decisione] 2, il diradamento della griglia con maglie diverse
  nei due assi non è un buco visibile e lo sceglie chi realizza. Nella
  [decisione] 3, il `SOLID` si misura dai lati e l'ellisse ha la fascia di
  `nearest()`. Nella [decisione] 4, il prolungamento acquisito è quello
  dell'estremo che vince lo snap *Estremo*, la direzione quella del segmento
  che vince il clic, e una seconda sosta rilascia l'acquisizione. Nella
  [decisione] 6, un disegno nuovo o aperto non ha gruppo precedente. Nella
  [decisione] 7, la nuova origine di un motivo non generabile trasla le
  famiglie con la regola D10, con `k = 1` e `Δ = 0`. Le altre parti le decide
  il responsabile, un commento per scelta nella #928:
  1. *[decisione] 2, `GRIDUNIT` con un solo zero* (PT27, PT28, PT29): lo zero
     vale per il suo asse, che prende il passo dello snap (`0,10` con snap
     10,10 dà 10 e 10), per i comandi, la lettura DXF e il setter. AutoCAD LT
     accetta `0,10` (seduta del responsabile nella #928).
  2. *[decisione] 3, pareggi di Vicino a id uguale* (PT30): vince la prima
     forma nell'ordine di generazione, come il primo segmento di D7.
  3. *[decisione] 5, pareggio rimasto fra due incroci* (PT31): vince quello la
     cui altra guida è più recente; con la stessa coppia di guide, il primo
     lungo il prolungamento dall'estremo acquisito.
  4. *[decisione] 5, distanza scritta oltre il tratto di un prolungamento
     d'arco* (PT31): ripiego senza guida, come distanza diretta verso il
     puntatore, confine compreso nel tratto; senza prova in AutoCAD LT.
  5. *[decisione] 6, selezione Previous* (PT34): una richiesta finita senza oggetti
     non cambia il gruppo precedente, e gli oggetti preselezionati con cui
     parte un comando lo diventano; senza prova in AutoCAD LT.
  6. *[decisione] 7, motivo proposto dopo Properties di `-HATCHEDIT`* (PT26):
     `HPNAME` cambia solo con un motivo che `-HATCH` sa creare.

  Le [bloccante] le corregge la stessa pull request, senza scelte: lo stato
  del disegno passa da `edit::DocumentTables` e segna modificato il solo
  documento (PT27, PT18, PT28, PT32); un DXF senza `*ACTIVE` riceve la voce
  quando lo stato cambia (PT27); l'`ATTDEF` nel disegno si disegna sempre
  (PT27); il secondo 280 nei record nuovi (PT15); i filtri prima della scelta
  col clic, e niente attributi annidati (PT15, PT19); il posto degli `ATTDEF`
  è `order` (PT16); il simbolo di `Nearest` in `render` (PT30, che passa
  `scene_renderer.cpp` a PT29); un punto solo per clic, preview, rapporto e
  guide, e la distanza sulla parallela dal punto base (PT28, PT31, e
  REGOLE-NUMERICHE.md, sezione 4, «Orto e polare», punto 3, precisato); le
  guide effettive alla vista (PT31, PT33); `#` e `*` nel campo dinamico
  (PT34); gli id dei contorni trovati (PT26); ogni record `INSERT` una volta
  nella sincronizzazione (PT16, PT18); *All* dal più recente (PT34). Il punto
  d'inserimento di un `INSERT` resta fra gli snap di punto (0.8, P4). Sono
  corretti gli ADR 0055, 0056 e 0057, REGOLE-NUMERICHE.md (sezione 4) e le
  schede PT15, PT16, PT18, PT19, PT26, PT27, PT28, PT29, PT30, PT31,
  PT32, PT33 e PT34.

  Dalla revisione della correzione (verbale di Codex nella
  [#992](https://github.com/Matleyx78/tecnigrafo/pull/992), cinque
  [bloccante] e cinque [decisione]), tre [decisione] le decide una regola che
  c'è: fra due incroci con le stesse acquisizioni vince quello con la guida
  orizzontale (sezione 4, «Tracciamento degli snap», punti 2 e 3); una
  distanza negativa lungo un prolungamento è fuori dal tratto e prende il
  ripiego, con il suo segno (scelta 4 qui sopra); *Parallelo* su due segmenti
  della stessa polilinea prende il primo, come `closest`. Il responsabile
  decide le altre due, un commento per scelta nella #928:
  7. *Sosta dove vince un altro snap di punto* (PT31): si acquisisce solo lo
     snap che vince, e il prolungamento solo se quello è un *Estremo*.
  8. *Spegnere un solo modo* (PT31): toglie la parte delle acquisizioni che ne
     dipende, e riaccenderlo non la riporta.

  Le cinque [bloccante]: RT27 riallinea il caso della 0.8 sull'`ATTDEF`
  invisibile (PT27); il punto d'inserimento dell'`INSERT` fra gli snap di
  punto scritto anche in REGOLE-NUMERICHE.md e nell'ADR 0057; i tre filtri di
  `-ATTEDIT` sono blocco, etichetta e valore (PT15, PT19); il punto finale si
  verifica su clic e preview (PT28); `findSnapHit` in `core` dà l'identità
  dello snap (PT31, che dipende anche da PT8).

  Dal secondo giro della revisione (#992) nessuna scelta nuova: fra due
  incroci con le stesse acquisizioni e guide diverse si confrontano le guide
  dall'acquisizione più recente, prolungamento, poi orizzontale, poi
  verticale (D6 e punti 2 e 3, sezione 4, «Tracciamento degli snap»); una
  sosta su un estremo non acquisisce anche una direzione di *Parallelo*
  (scelta 7). Corretti: gli estremi del *Prolungamento* in gara per la sosta
  anche con *Estremo* spento (PT31); la transizione dell'ADR 0037, punto 5,
  per il caso riallineato da RT27 (PT27); i rimandi di PT31 a
  REGOLE-NUMERICHE.md e a PT28.
- **2026-11-22 — Prove in AutoCAD della correzione PT4 della 0.8.1.** Il
  responsabile prova in AutoCAD 2021 i due comportamenti che la voce «Revisione
  delle interfacce PT4 della 0.8.1» dava per supposti, e si segue AutoCAD:
  1. *Valore svuotato nell'editor* (cambia il punto 3 della voce citata): un
     `MTEXT` o un `TEXT` svuotato e confermato **torna com'era**, non si
     cancella; una quota svuotata torna alla misura, come già scritto (PT11,
     PT12; ADR 0054, punto 5).
  2. *Altezze assolute sotto una similitudine* (cambia il punto 4): `SCALE`
     per 2 di un `MTEXT` alto 2 con `A{\H3;B}` dà altezza 4 e lo stesso valore
     (`LIST` prima e dopo): il valore non si tocca e B resta alto 3, come nella
     0.8 (PT8; ADR 0054, punto 1). Con l'editor di AutoCAD un'altezza scelta
     per una parte del testo si scrive relativa (`\H1.5x;`), che scala da sola.
  3. *Svuotato con codici nascosti* (dalla rilettura di Codex della
     [#994](https://github.com/Matleyx78/tecnigrafo/pull/994)): svuotato vuol
     dire che non resta niente di visibile, anche se restano codici nascosti
     (`A\A1;B` con le due lettere cancellate lascia `\A1;`). Il `TEXT` o il
     `MTEXT` torna al valore di partenza, codici compresi; una quota torna
     alla misura e i codici rimasti, senza effetto, si perdono (PT10, PT11,
     PT12; ADR 0054, punto 5). Scartato il salvataggio di un `MTEXT` di soli
     codici, invisibile.
- **2026-11-22 — Prefissi `#` e `*` nel campo dinamico (PT34).** Codex, fermo
  su RT34 ([#948](https://github.com/Matleyx78/tecnigrafo/issues/948)),
  segnala che la scheda PT34 chiede uno script di livello 2 che digiti
  `#10,10` e `*10,10` nel campo dinamico, mentre l'[ADR 0042](adr/0042-immissione-dinamica.md),
  punto 4, toglie l'immissione dinamica dagli script (`setScriptMode()` la
  spegne e disabilita `F12`). Il responsabile sceglie di tenere la regola
  dell'ADR, che non cambia: nessuna direttiva accende il campo negli script.
  La digitazione nel campo si prova solo con il test Qt di PT34
  (`LINE`, base `3,4`, `#10,10` o `*10,10` nel campo: segmento fino a
  `(10,10)`; `10,10` nel campo: fino a `(13,14)`), e i casi di RT34 provano i
  prefissi dalla riga di comando (scheda
  [PT34](tappe/0.8.1/PT34-last-previous.md), "Test richiesti"). Scartata
  una direttiva di livello 2 per accendere il campo: avrebbe cambiato un ADR
  accettato a tappa aperta e chiesto uno strumento che su `main` non c'è.
- **2026-11-23 — Domande del testo di `-ATTDEF` (PT14).** Claude, fermo su RT14
  ([#954](https://github.com/Matleyx78/tecnigrafo/issues/954)), segnala che la
  scheda [PT14](tappe/0.8.1/PT14-attdef.md) e l'[ADR 0056](adr/0056-comandi-degli-attributi.md),
  punto 2, chiedono *Justify* e *Style* «come `TEXT`», ma `TEXT` chiede solo
  `Specify start point of text:`. Il responsabile sceglie le scelte A, cioè
  AutoCAD in inglese tradotto dalla cronologia `autocad-attributi.txt`:
  1. prima del punto iniziale la riga
     `Current text style:  "<stile>"  Text height:  <altezza>  Justify:  <giustificazione>`,
     altezza con quattro decimali;
  2. `Specify start point of text or [Justify/Style]:`, con `J` e `S`;
  3. *Justify*: `Enter an option [Left/Center/Right/Align/Middle/Fit/TL/TC/TR/ML/MC/MR/BL/BC/BR]:`,
     tutte e quindici, con le richieste del punto di AutoCAD in inglese
     (*Middle* e `MC`: `Specify middle point of text:`; *Align* e *Fit* con i
     due estremi della linea di base, *Align* senza altezza né rotazione,
     *Fit* senza rotazione);
  4. *Style*: `Enter style name or [?] <stile corrente>:`; lo stile scelto
     diventa quello corrente, e si ripetono la riga del punto 1 con il nome
     nuovo e la richiesta del punto 2; un nome che non esiste dà
     `Cannot find text style "<nome>".` e la domanda si ripete;
  5. Esc a metà comando: nessun `ATTDEF`, nessun passo `Attdef`, `AFLAGS`
     invariato.

  Scartate: nessuna riga dello stile, come `TEXT` di oggi; *Justify* senza
  *Align* e *Fit*, o con le sole nove di `MTEXT`; lo stile valido solo per
  l'`ATTDEF`, come `MTEXT`, o la riga ripetuta con il nome vecchio, come la
  cronologia; `AFLAGS` con i modi già cambiati dopo un Esc. Cambiano la
  scheda PT14 e l'ADR 0056, punto 2; file, dipendenze e onde non cambiano.

  Nella revisione della correzione
  ([#1026](https://github.com/Matleyx78/tecnigrafo/pull/1026), giro 1) Codex
  segnala tre punti che la decisione non diceva; il responsabile sceglie:
  1. Esc a metà comando dopo *Style*: torna lo stile corrente di prima;
  2. ogni nuovo `-ATTDEF` riparte da `Left` nella riga dello stile corrente;
  3. `?` alla domanda di *Style* è un nome che non esiste:
     `Cannot find text style "?".` e la domanda si ripete.

  Scartate: lo stile scelto che resta corrente dopo Esc; la giustificazione
  dell'ultima volta ricordata; l'elenco degli stili per `?`, che nessun
  documento scrive.
- **2026-11-25 — Famiglie del motivo di una definizione `HATCH` (PT23).**
  Claude, fermo su PT23 (#960, commento «Serve una decisione del
  responsabile», punto 4), segnala che la riga `? pattern-lines H` del caso
  `proprieta-proprie/retini-quote` chiede la famiglia di `ANSI31` su un retino
  nato da una definizione `HATCH`, che oggi non riceve famiglie: solo `-HATCH`
  e il lettore DXF riempiono `Hatch::patternLines`. Il responsabile sceglie
  **D1**: una definizione `HATCH` non piena, il cui motivo
  `predefinedPatternLines` genera, riceve le famiglie di
  `predefinedPatternLines(nome, scala, angolo, kMetricMeasurement)`, come
  `-HATCH` in un disegno nuovo; senza XDATA l'origine è `(0,0)`. Scartata
  D2: togliere la riga dal caso e lasciare `pattern-lines` ai soli test di
  unità. Cambia la scheda PT23 (punto 5 e "Test richiesti"); file,
  dipendenze e onde non cambiano.
- **2026-11-25 — Parole chiave non scritte delle domande `Object` (PT19).**
  Claude, fermo su PT19 (#958, commento «Serve una decisione del
  responsabile»), segnala che `Select Attributes:` di `-ATTEDIT` deve
  accettare, senza opzioni scritte nel testo, un clic e `C`/`W` (casi
  `attributi/attedit-sequenze` e `attributi/attedit-filtri` di RT19), e che
  nessun tipo di domanda lo permette: l'ADR 0026, punto 3, e `isValid()` del
  registro vogliono le parole chiave fra parentesi quadre, una domanda `Text`
  non riceve i clic e la selezione del runner conta gli inserimenti e si
  chiude con Invio. Il responsabile sceglie **1**: l'ADR 0026, punto 3,
  ammette per le domande `Object` parole chiave non scritte fra parentesi
  quadre, dichiarate nella `PromptDescription` e accettate da `isValid()`;
  `Select Attributes:` è una domanda `Object` con `Window` (`W`) e
  `Crossing` (`C`). Scartate: un tipo di domanda nuovo del runner, la
  selezione del comando, che cambia il protocollo (ADR 0005 e 0032); le
  opzioni scritte nel testo (`Select Attributes or [Window/Crossing]:`),
  diverse da AutoCAD. Cambiano l'ADR 0026, punto 3, e la scheda PT19, che
  tocca anche `cmd/src/command_registry.cpp`,
  `cmd/include/tg/cmd/command_registry.hpp` e
  `tests/cmd/command_registry_test.cpp`; dipendenze e onde non cambiano.
- **2026-11-25 — Anche i push di Claude dalla shell con `RELAY_PAT`
  (Catena 11).** Corregge la voce del 2026-11-19, «Le proposte di metodo
  della 0.8», e la sua applicazione del 2026-11-21, «Codice e CI della pausa
  dopo la 0.8»: `github_token` dell'azione vale solo per ciò che l'azione
  pubblica da sé, mentre un `git push` dalla shell di Claude usa le
  credenziali che `actions/checkout` lascia in git, cioè quelle del token del
  job. Il 24 e il 25/11 la CI di #1032, #1039, #1041, #1042 e #1043 è
  rimasta in `action_required` per questo, con la catena ferma ogni volta. Il
  responsabile applica subito la proposta «Catena 11» della
  [#991](https://github.com/Matleyx78/tecnigrafo/issues/991), in via
  eccezionale a tappa aperta perché blocca la catena (regola del 2026-11-03):
  in `.github/workflows/claude.yml` anche il checkout riceve `RELAY_PAT`
  ([F13](https://github.com/Matleyx78/tecnigrafo/issues/1047)). Il resto
  delle proposte della 0.8.1, compreso l'aggiornamento automatico con `main`
  della «Catena 6», aspetta la pausa dopo la 0.8.1.
- **2026-11-25 — Domanda per una sola parola di `-ATTDEF` (PT14).** Nella
  revisione (giro 2) della pull request #1045, Claude segnala che la domanda
  dell'etichetta non può essere `PromptKind::Text`: renderebbe lo spazio un
  carattere nella riga di comando, mentre la scheda richiede che valga Invio
  come in AutoCAD. Il responsabile sceglie la soluzione B: `cmd` aggiunge
  `PromptKind::Name`. Il runner toglie gli spazi agli estremi e passa la riga
  come `TextInput`; `CommandRunner::acceptsText()` resta falso e
  `compatible()` accetta il nuovo tipo con `ValueType::Name`. `-ATTDEF` usa
  questo tipo per l'etichetta e un test fissa `acceptsText()` falso su quella
  domanda. Cambiano l'ADR 0014, punto 1, e la scheda PT14, che include
  `command_protocol.hpp`, `command_runner.cpp`, `command_registry.cpp` e i
  loro test; dipendenze e onde non cambiano. Scartata la soluzione A, che
  avrebbe mantenuto `PromptKind::Text` e la differenza da AutoCAD.
- **2026-11-28 — Prova manuale delle 0.8.x al termine delle sottotappe.** Il
  responsabile esegue la prova manuale su Linux e Windows delle sottotappe
  0.8.x **una volta sola, al termine delle 0.8.x**, e non alla chiusura di
  ciascuna: è una deroga al punto 3 di [ROADMAP.md](ROADMAP.md), «Chiudere
  una tappa». Le pull request di chiusura delle 0.8.x lasciano la tabella
  «Prova manuale» delle note di rilascio «in programma», come la 0.8.1
  (#1071), e la chiusura non si ferma per la prova mancante. Il tag di ogni
  sottotappa si crea subito dopo il merge della sua chiusura; gli esiti si
  aggiungono dopo nei documenti su `main`. La issue
  [#1072](https://github.com/Matleyx78/tecnigrafo/issues/1072) resta aperta
  come promemoria e si chiude con la pull request che registra gli esiti.
- **2026-11-28 — Proposte di metodo della 0.8.1.** Nella pausa dopo la 0.8.1
  il responsabile approva tutte le proposte della
  [#991](https://github.com/Matleyx78/tecnigrafo/issues/991) ancora aperte;
  le Catena 1–7 le aveva approvate il 2026-11-22, escludendo notifiche con un
  bot e cruscotto. La Catena 8 è ritirata, la Catena 11 è già applicata
  (2026-11-25). Come il 2026-11-19, per repository una pull request di soli
  documenti e una di codice e CI:
  - **regole, in questa pull request di documenti:**
    - **Catena 1:** il passaggio finale di [agenti/catena.md](agenti/catena.md)
      vale per ogni agente, avviato da un commento o dalla chat; dalla chat
      una sola frase di avvio, in
      [GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md), A2a, «Avvio dalla
      chat», usata da B7 e B8 ([AGENTS.md](../AGENTS.md), "Quando
      fermarsi");
    - **Catena 3:** in B10a le decisioni si scrivono sempre nella issue e i
      passi 3–6 li fa la catena, senza frasi dalla chat; lo smistamento in
      chat resta possibile e finisce con la decisione nella issue;
    - **Catena 5:** correggere «impegno non noto» prima del merge è
      facoltativo (guida, A2); la regola per gli agenti non cambia;
    - **primo passaggio sulle interfacce:** chi scrive le schede passa per
      primo la lista di CONTRATTI.md sul codice chiamato, con una riga per
      scheda nella pull request del piano; la revisione delle interfacce
      dell'altro agente resta
      ([LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md), "Revisione delle
      interfacce"; [agenti/revisione.md](agenti/revisione.md), punto 7 della
      revisione del piano);
    - **Catena 14:** nella prova a secco le «Risposte condivise» si cercano
      anche nei `dati.dxf` scritti a mano
      ([tappe/0000-pacchetto.md](tappe/0000-pacchetto.md));
    - **Catena 15:** per un campo che l'oracolo ezdxf impara solo con il
      pacchetto, la scheda sceglie prima dell'apertura la strada **A** (il
      campo entra prima del RT) o **B** (il caso non si dichiara
      `; oracle: ezdxf` finché il PT non è unito); scartata la strada di
      codice nell'oracolo;
    - **Catena 17:** chi scrive i riferimenti controlla ogni risposta anche
      contro le regole già scritte, con una riga «controllato contro: …» per
      caso nella pull request, che il responsabile usa in B7
      ([agenti/riferimenti.md](agenti/riferimenti.md));
  - **nella pull request di codice e CI**, con i documenti che descrivono
    script e workflow: **Catena 2** (la sentinella fa il passaggio mancante
    quando è certo), **Catena 4** (smistamento delle [decisione] da parte
    dell'altro agente, `scripts/passa.sh … smistamento`), **Catena 6**
    (`/unisci`), **Catena 7** (avvio dei pacchetti liberati da un merge, fino
    a 8 catene), **Catena 9** (`ci-attendi.sh` riconosce una pull request in
    conflitto e l'agente aggiorna con `main`), **Catena 10** (timeout e nuovi
    tentativi sui passi apt, tetto di 90 minuti sui job; anche in
    solid-space, con un lavoro suo), **Catena 12** (`ci-errori.sh` sceglie
    l'esecuzione della CI e annota le righe `INVALID:`), **Catena 13** (un
    file di sorgenti per ogni RT in `tests/verifica/sorgenti/`, raccolti in
    `sorgenti.json` alla chiusura della tappa) e **Catena 16** (l'annotazione
    mostra la riga dell'oracolo che fallisce).
- **2026-11-28 — 0.8.3 e ridistribuzione.** Dopo la 0.8.2 viene la **0.8.3**,
  una versione di completamenti sui blocchi e sui simboli
  ([tappe/0.8.5-blocchi.md](tappe/0.8.5-blocchi.md), rinumerata 0.8.5 il
  2026-11-29, «DWG nelle 0.8.x»):
  - dalla [#919](https://github.com/Matleyx78/tecnigrafo/issues/919): finestre
    di `BLOCK` e `INSERT` con la libreria di simboli da sfogliare, editor dei
    blocchi `BEDIT` e `BCLOSE`, `WBLOCK`, `PURGE` e `RENAME`; fuori `REFEDIT`
    e i blocchi dinamici. Restano da decidere nel piano il perimetro di
    `PURGE` e `RENAME` (solo blocchi o tutti gli oggetti con nome), il
    formato di `WBLOCK`, il legame di `BEDIT` con gli ambienti (ADR 0041) e
    la palette di `INSERT`;
  - Tecnifont ([#1011](https://github.com/Matleyx78/tecnigrafo/issues/1011)),
    deciso il 2026-11-23, con i glifi **disegnati da noi** (scartata
    l'alternativa di Noto Sans Math);
  - la [#762](https://github.com/Matleyx78/tecnigrafo/issues/762) (tipi di
    linea e larghezze continui negli inserimenti stirati) passa dalla 0.8.2
    alla 0.8.3: è un tema di blocchi e usa l'offset dell'ellisse della 0.8.2;
  - i retini con contorni curvi restano nella 0.8.2 e passano alla 0.8.3 solo
    se la valutazione delle richieste in solid-space (B2 della 0.8.2) dice che
    la gemella è troppo grossa; allora anche la 0.8.3 ha una gemella.

  Cambiano [ROADMAP.md](ROADMAP.md), [tappe/0.8.2-curve.md](tappe/0.8.2-curve.md)
  e il [catalogo di parità](parita/comandi.md) (`BEDIT`, `BCLOSE` e `RENAME`
  nuovi, assenti; `WBLOCK` e `PURGE` nella 0.8.3).
- **2026-11-28 — Idee della pausa dopo la 0.8.1.** Chiuse le idee già finite
  in una scheda: [#654](https://github.com/Matleyx78/tecnigrafo/issues/654)
  (icona del programma) e [#62](https://github.com/Matleyx78/tecnigrafo/issues/62)
  (segnalazione di errori e crash, prima parte fatta nella 0.8), tutte e due
  nella scheda della [0.9](tappe/0.9-stampa-e-distribuzione.md);
  [#538](https://github.com/Matleyx78/tecnigrafo/issues/538) (Electrical),
  allargata dalla [#868](https://github.com/Matleyx78/tecnigrafo/issues/868).
  Chiuso anche il bug [#913](https://github.com/Matleyx78/tecnigrafo/issues/913),
  risolto dalla 0.8.1. Restano aperte, per il dopo-1.0, la
  [#634](https://github.com/Matleyx78/tecnigrafo/issues/634) e la #868.
- **2026-11-28 — Codice e CI della pausa dopo la 0.8.1.** Applicata la parte
  di codice e CI delle «Proposte di metodo della 0.8.1» (stessa data):
  - **Catena 9:** `scripts/ci-attendi.sh` esce con **7** quando una pull
    request non ha CI perché è in conflitto con `main`; l'agente aggiorna il
    ramo con `main` invece di fermarsi ([AGENTS.md](../AGENTS.md), «Quando
    fermarsi»; [agenti/comandi.md](agenti/comandi.md));
  - **Catena 10:** in `ci.yml`, `sonar.yml` e `solid-space-main.yml` ogni
    passo apt ha `timeout-minutes: 10` e tre nuovi tentativi con un timeout di
    rete; ogni job di `ci.yml` ha un tetto di **90** minuti, tranne il job
    con clang-tidy e l'analisi Sonar, che hanno **180** minuti perché i loro
    tempi normali arrivano a oltre due ore (127 minuti misurati). In
    solid-space lo stesso cambio va fatto in una chat di quel repository;
  - **Catena 12 e 16:** `scripts/ci-errori.sh` legge l'esecuzione della CI di
    un commit, più gli altri workflow rossi; `scripts/ci-annota.sh` annota i
    casi `INVALID:` sulla riga che il messaggio indica e, nel passo *Oracolo
    ezdxf*, ogni domanda che fallisce con `expected:` ed `ezdxf:`;
  - **Catena 2:** la sentinella, prima di mettere `ferma` su una pull
    request, fa lei il passaggio quando è uno solo e certo (revisione 1 per un
    pacchetto o una correzione delle schede, `pronta` per i riferimenti), con
    `RELAY_PAT` ([agenti/catena.md](agenti/catena.md), «Sentinella»; ADR 0053,
    riga Corretto:);
  - **Catena 4:** `scripts/passa.sh <agente> <numero> smistamento` e la
    sezione «Smistamento» di catena.md, come in solid-space: il revisore con
    una [decisione] passa all'esecutore, che corregge lui le [bloccante] che
    una regola decide; l'esecutore fermo su un buco passa al revisore, che lo
    fa ripartire;
  - **Catena 7:** *Dopo il merge* avvia anche le issue liberate dal merge,
    fino a 8 catene aperte (`scripts/liberati.py`);
  - **Catena 6:** il comando di merge del responsabile è l'**etichetta
    `AAA-UNISCI`**, non un commento `/unisci` come nella proposta: il
    responsabile la preferisce, e un'etichetta non si scrive per sbaglio in
    un testo (`.github/workflows/unisci.yml`, con `pull_request_target`, che
    esegue sempre i file di `main`; `scripts/unisci.py`; guida, A3). Il
    workflow la toglie alla fine, unita o no la pull request. Gli agenti, che
    usano lo stesso account, non mettono né tolgono mai quell'etichetta
    ([AGENTS.md](../AGENTS.md), «Regole che non si possono violare»);
  - **Catena 13:** un file di sorgenti per ogni blocco di riferimenti in
    `tests/verifica/sorgenti/`, letti da CMake, dall'oracolo e dalla CI con
    nomi unici fra tutti i file; alla chiusura una pull request di soli
    riferimenti li raccoglie in `sorgenti.json` con `scripts/sorgenti.py
    raccogli` ([agenti/chiusura.md](agenti/chiusura.md)).

  Con questa pull request le proposte della
  [#991](https://github.com/Matleyx78/tecnigrafo/issues/991) sono tutte
  applicate.
- **2026-11-29 — `AAA-UNISCI`: quali controlli contano.** Prima prova
  dell'etichetta, sulla [#1076](https://github.com/Matleyx78/tecnigrafo/pull/1076):
  il workflow si era rifiutato da solo, perché fra i controlli della pull
  request c'era il suo stesso job, ancora in corso. Con la #1076
  `scripts/unisci.py` e la sentinella guardano solo **l'ultima esecuzione di
  ogni controllo** (un doppione annullato, come quello di *Submodule pointer*
  sulla #1074, non conta) e **ignorano il job *unisci***. Le pull request che
  cambiano `scripts/unisci.py` o `unisci.yml` si uniscono a mano: il workflow
  usa sempre i file di `main`, quindi una correzione vale solo dopo il suo
  merge.
- **2026-11-28 — File di prova preparati da Claude con AutoCAD 2021.** Da
  qui in avanti i DXF di prova li prepara Claude, con lo stesso procedimento
  usato finora dal responsabile ma automatizzato: le ricette `.scr` girano in
  AutoCAD 2021 completo (`accoreconsole`), sul PC del responsabile, con
  l'utente Windows `tecnigrafo` (così nei file non resta il nome di nessuno) e
  il modello `acadiso-Tecnigrafo.dwt`; uno script ripulisce i file e prepara
  `.dxf`, `.scr` e cronologia `.txt` da pubblicare in
  `Matleyx78/dxf-test-file`, con gli hash per la guida della tappa. Dal
  2026-11-29 lo fa Claude Code su quel PC, che prepara ramo e pull request in
  dxf-test-file; il merge lo fa il responsabile. Le regole:
  - i file di prova li fa sempre Claude, qualunque agente faccia poi il
    lavoro; sono file di AutoCAD, quindi restano la verità anche senza
    pubblicare la ricetta, e gli script stanno solo su quel PC, mai nei
    repository;
  - dalla 0.8.2 console, cronologia e commenti delle ricette sono **in
    inglese**; i file già pubblicati non si rifanno, e quelli nuovi possono
    differire un poco: conta che siano veri file di AutoCAD adatti ai casi;
  - **valori unici e riconoscibili** per ogni oggetto (lunghezze, angoli,
    colori, nomi diversi; mai tutti zero o i valori predefiniti), così gli
    stessi file servono anche al confronto dei bit fra DWG e DXF (2026-11-29,
    [#1075](https://github.com/Matleyx78/tecnigrafo/issues/1075));
  - restano al responsabile solo i passi a mano (finestre, mouse) e le opzioni
    che da script non ci sono, come *Method*, *Knots* e *Degree* della `SPLINE`
    nuova; chi prepara una tappa ne tiene conto nel piano.

  I primi sono i nove DXF della 0.8.2
  ([#921](https://github.com/Matleyx78/tecnigrafo/issues/921), dxf-test-file
  a `8541b02`).
- **2026-11-29 — DWG nelle 0.8.x.** L'assenza del DWG è una lacuna importante
  rispetto ad AutoCAD, da colmare prima degli installatori: il DWG esce dal
  dopo-1.0 ([#634](https://github.com/Matleyx78/tecnigrafo/issues/634), che
  resta valida per formati, versioni 2010, 2013 e 2018, codec dal port di
  ACadSharp e LibreDWG come oracolo) e diventa un completamento delle 0.8.x.
  Proposta e decisioni nella
  [#1075](https://github.com/Matleyx78/tecnigrafo/issues/1075):
  - **D1, posizione:** DWG di prova e analisi di ACadSharp e LibreDWG durante
    la [0.8.2](tappe/0.8.2-curve.md), a lato e fuori dai pacchetti;
    [0.8.3](tappe/0.8.3-dwg-lettura.md) DWG in lettura;
    [0.8.4](tappe/0.8.4-dwg-scrittura.md) DWG in scrittura;
    [0.8.5](tappe/0.8.5-blocchi.md) blocchi e simboli, cioè la 0.8.3 del
    2026-11-28 («0.8.3 e ridistribuzione») senza cambi di contenuto, con la
    scheda rinumerata;
  - **D2, grezzi da DWG a DWG nella stessa versione:** gli oggetti e le sezioni
    non decodificati si conservano come bit e si riscrivono così come sono; gli
    handle restano stabili (`EntityId` = handle), quindi i bit non si
    correggono, e un riferimento a un oggetto cancellato resta, come per il DXF
    (ADR 0018, punto 4); classi solo in coda. Cattura nella 0.8.3, emissione
    nella 0.8.4;
  - **D3, grezzi di un DWG salvato in DXF o `.cadx`:** prima di salvare
    l'avviso dell'ADR 0006, punto 2, con l'elenco per tipo; se l'utente accetta
    quegli oggetti si omettono, altrimenti il salvataggio si annulla; niente
    oggetti proxy;
  - **D7, controllo con AutoCAD e sigillo:** i DWG scritti da Tecnigrafo si
    controllano con AutoCAD 2021 sul PC del responsabile (`accoreconsole`,
    `AUDIT` senza correggere, salvataggio in DXF 2018, con uno script preparato
    da Claude), alla fine di ogni onda della 0.8.4 e prima della chiusura; chi
    passa entra nel sigillo degli hash controllato dalla CI, e un caso con
    hash cambiato va in `tests/verifica/in-attesa/` fino alla seduta
    successiva;
  - **D9, salvataggio predefinito:** `SAVEAS` propone DWG 2018, come AutoCAD
    2021, con 2013 e 2010 a scelta; `SAVE` e `QSAVE` di un DWG restano nella
    versione letta; il formato dei disegni nuovi è un'impostazione, con valore
    iniziale `.cadx` (`.cadx`, DWG 2018, 2013, 2010, DXF 2018), nella 0.8.4;
  - **buchi delle due librerie:** ciò che né ACadSharp né LibreDWG
    decodificano o scrivono bene si colma con un metodo nostro, con coppie
    DWG/DXF prodotte dalle ricette su AutoCAD 2021, un parametro alla volta, e
    il confronto dei bit; ogni buco colmato è un pacchetto con la ricetta come
    riferimento. I primi: `CELLSTYLEMAP`, `ACDBDETAILVIEWSTYLE` e
    `ACDBSECTIONVIEWSTYLE`, presenti in ogni disegno fatto dal modello. Gli
    oggetti delle applicazioni verticali e i dati ACIS restano grezzi. I DWG
    scritti da Tecnigrafo dicono di essere scritti da Tecnigrafo e non imitano
    mai la firma o l'avviso «TrustedDWG» di Autodesk.

  Restano da decidere nella #1075, **dopo l'analisi**: D4 (tipi decodificati
  nella 0.8.3), D5 (LibreDWG anche come fonte), D6 (rappresentazione
  intermedia e formato neutro) e D8 (ODA File Converter in CI). L'ADR «DWG:
  lettura e scrittura», uno solo per le due tappe, si scrive all'apertura della
  0.8.3. Cambiano [ROADMAP.md](ROADMAP.md), la scheda della 0.8.2, le schede
  nuove della 0.8.3 e della 0.8.4, la scheda dei blocchi che diventa 0.8.5, la
  [0.9](tappe/0.9-stampa-e-distribuzione.md) (avvisi di terzi) e il
  [catalogo di parità](parita/comandi.md).
- **2026-11-30 — Icone nel secondo stile.** Confrontate le icone di oggi con
  le schermate di AutoCAD LT raccolte il 2026-11-21, prese come riferimento di
  qualità e non di forme, il responsabile approva lo stile delle prove di
  Claude del 29 e 30 novembre e decide, nella pausa prima della 0.8.2:
  - **Regole nuove:** quelle dell'[ADR 0058](adr/0058-icone-in-due-famiglie.md),
    che sostituisce l'ADR 0040 e il tratto della voce del 2026-11-10: due
    famiglie (comandi a filo, oggetti a superfici piene in due toni), tredici
    ruoli con un colore di tratto e uno di riempimento, segni dell'azione
    nell'angolo, margine di 1 px anche sulla griglia da 32 (sulle schermate
    le icone grandi arrivano al bordo), punti di raggio 2 sulla 32.
  - **Tutte le icone insieme:** le 113 icone si ridisegnano in un pacchetto
    solo, quello di grafica a lato della 0.8.2, che porta anche gettoni del
    tema, `themedIcon`, controllo, test e [ICONE.md](ICONE.md) (ADR 0058,
    punto 7).
  - **Ritocchi nei fuori tappa grafici:** le icone, anche approvate, si
    possono ritoccare o ridisegnare in un fuori tappa di grafica quando il
    responsabile nelle prove grafiche non le ritiene adeguate, senza voci
    nuove qui né fermate, purché restino dentro le regole dell'ADR 0058 e
    passino il controllo; cambiare una regola resta un cambio dell'ADR
    (ADR 0058, punto 8). Non vale più «le icone approvate non cambiano più».
- **2026-11-30 — Decisioni D1–D10 e regole N1–N3 del piano della 0.8.2.**
  Nella chat del piano ([#1079](https://github.com/Matleyx78/tecnigrafo/pull/1079)),
  sulle proposte della sezione 5 della
  [scheda della 0.8.2](tappe/0.8.2-curve.md). Il responsabile approva:
  - **D1, disegno della spline:** la spezzata dello schermo la calcola
    Tecnigrafo (de Boor, tolleranza in pixel), come per l'ellisse; i tipi di
    linea corrono lungo la spezzata; nessuna selezione, snap o comando la usa
    ([ADR 0059](adr/0059-spline.md), punto 2);
  - **D2, prima del contratto:** l'ingombro della spline è quello dei punti di
    controllo; si sceglie solo con la finestra che li contiene tutti, senza
    clic, attraversamento né snap fino a PT13 (ADR 0059, punto 3);
  - **D3, tolleranza di passaggio diversa da 0:** la spline di Tecnigrafo passa
    entro la tolleranza dai punti, con punti di controllo che possono essere
    diversi da quelli di AutoCAD; i riferimenti controllano la distanza dai
    punti di passaggio; le spline lette dai file tengono i loro (ADR 0059,
    punto 5);
  - **D4, trasformazioni:** nodi e pesi non cambiano; le similitudini
    conservano i punti di passaggio, le affinità non uniformi li tolgono, come
    AutoCAD; `EXPLODE` di un inserimento a scala 1 si conferma con
    `autocad-break-lengthen`, e se AutoCAD fa diverso si corregge la scheda di
    PT6 (ADR 0059, punto 4);
  - **D5, testi di `SPLINEDIT`:** quelli della versione da riga di comando di
    AutoCAD 2021 (*Refine*, *Move vertex* nel primo menu), già in inglese
    nella cronologia di `autocad-splinedit`; non la versione con l'interfaccia
    (*Edit vertex*). Cambia il punto 1 della scheda (ADR 0059, punto 6);
  - **D6, `BREAK` e `LENGTHEN` sulle entità della 0.7:** proiezione di
    Tecnigrafo, come il clic di `TRIM` (ADR 0035, punto 5), senza richieste a
    solid-space; ellissi e spline negli stessi comandi dopo il contratto
    ([ADR 0060](adr/0060-curve-nei-comandi-di-modifica.md), punti 5 e 6);
  - **D7, nodi *Square root* e *Uniform*:** Tecnigrafo scrive la spline con i
    punti di passaggio che ha (ADR 0006); si rivede solo se
    `autocad-spline-sqrt` mostra che AutoCAD non li rilegge;
  - **D8, testi della `SPLINE` nuova:** tradotti dalla cronologia in italiano
    di `autocad-spline-a-mano` con i nomi inglesi delle opzioni, come per
    `-ATTDEF` (2026-11-23, scelte A);
  - **D9, retini con lati curvi:** già deciso il 2026-11-28: restano nella
    0.8.2 se la valutazione delle richieste lo regge, altrimenti passano alla
    0.8.5 ([ADR 0061](adr/0061-retini-con-contorni-curvi.md));
  - **D10, aspetto grafico:** durante la 0.8.2 nessun pacchetto fuori tappa
    per l'aspetto oltre al rifacimento delle icone deciso lo stesso giorno
    («Icone nel secondo stile»; ADR 0058, punto 7);
  - **N1–N3:** le regole dei due punti di `BREAK`, dell'estremo di `LENGTHEN`
    e di *DYnamic*, in [REGOLE-NUMERICHE.md](REGOLE-NUMERICHE.md), sezione 3,
    punti 8–10; la regola delle distanze al quadrato (punto 1) si estende a
    `LENGTHEN`.

  Cambiano la scheda della 0.8.2, gli ADR 0059 e 0060 e REGOLE-NUMERICHE.md.
- **2026-12-01 — D4 e D7 della 0.8.2 corrette con i file di prova.** Nella
  chat del piano ([#1079](https://github.com/Matleyx78/tecnigrafo/pull/1079)),
  dopo i file `autocad-break-lengthen` e `autocad-spline-sqrt` di dxf-test-file.
  Rileggendo un DXF, AutoCAD rifà con *Chord* ogni spline che ha i punti di
  passaggio. Il responsabile approva:
  - **D4:** una similitudine di scala `s` moltiplica per `s` i nodi di una
    spline per passaggi con nodi *Chord*, come il file di AutoCAD dopo `SCALE`;
    gli altri nodi non cambiano; `EXPLODE` di un inserimento a scala 1 conserva
    i punti di passaggio, come previsto;
  - **D7:** una spline per passaggi con nodi *Square root* o *Uniform* si scrive
    **senza** punti di passaggio (con i bit del gruppo 70 com'erano), come
    AutoCAD; scritta con i punti, AutoCAD la rifarebbe con *Chord*.

  Cambiano l'[ADR 0059](adr/0059-spline.md), punti 4 e 5, le schede PT6 e PT8 e
  la tabella delle decisioni della [0.8.2](tappe/0.8.2-curve.md). La regola N1
  su `BREAK` con `@` resta da confermare con la prova in AutoCAD LT con
  l'interfaccia (nella console `@` cancella un pezzo invece di spezzare).
- **2026-12-01 — Richieste vere della `SPLINE`, grado corrente e N1.** Nella
  chat del piano ([#1079](https://github.com/Matleyx78/tecnigrafo/pull/1079)),
  dopo `autocad-spline-cv-a-mano` (fatto a mano in AutoCAD LT 2026 con
  l'interfaccia in inglese) e la prova a mano di `BREAK` con `@`:
  - **D8 superata:** le richieste in inglese della `SPLINE` nuova sono quelle
    della cronologia di LT 2026, non una traduzione dall'italiano; 0 e 11 come
    grado ripetono la domanda senza messaggio, come LT;
  - **grado corrente:** LT rifiuta un grado uguale a quello corrente e ripete
    la domanda; Tecnigrafo **non** lo copia e lo accetta (approvato dal
    responsabile: «Ok, non copiamolo»);
  - **N1 confermata:** con l'interfaccia di LT 2026 `BREAK`, oggetto, `@`
    divide l'oggetto in due nel punto scelto; nella console (2021 e LT 2026)
    `@` cancella un pezzo, e B3–B6 di `autocad-break-lengthen` non sono
    riferimenti. Per `@` valgono BK1–BK4 e BP1–BP4 di
    `autocad-spline-cv-a-mano`.

  Cambiano gli ADR [0059](adr/0059-spline.md) (punto 5) e
  [0060](adr/0060-curve-nei-comandi-di-modifica.md), le schede PT3, PT4 e
  PT10, la guida [dxf-di-prova.md](tappe/0.8.2/dxf-di-prova.md) e la tabella
  delle decisioni della [0.8.2](tappe/0.8.2-curve.md).
- **2026-12-01 — Retini con lati curvi alla 0.8.5.** Dopo le valutazioni
  della gemella della 0.8.2 in solid-space
  ([solid-space#330](https://github.com/Matleyx78/solid-space/pull/330)), con
  le decisioni del responsabile scritte nella
  [solid-space#324](https://github.com/Matleyx78/solid-space/issues/324):
  la decisione **D9** del piano della [0.8.2](tappe/0.8.2-curve.md) è presa.
  I retini con lati d'ellisse e di spline passano alla
  [0.8.5](tappe/0.8.5-blocchi.md), che ha per loro una sua gemella in
  solid-space: la richiesta R6
  ([solid-space#329](https://github.com/Matleyx78/solid-space/issues/329))
  si valuta per quella gemella, con ADR e contratto scritti allora, e
  RT25–RT27 e PT25–PT27 escono dal piano della 0.8.2 (confini, criteri,
  richieste, pacchetti, onde, file comuni, prova manuale) ed entrano nella
  scheda della 0.8.5 come pacchetti indicativi. La parte dell'oracolo ezdxf
  della PT2 della 0.8.2 resta, spenta, e la accende il pacchetto dei lati
  curvi nel DXF della 0.8.5. Nella stessa sede il responsabile ha deciso la
  fascia per la spline (eccezione all'ADR 0013 di solid-space; linee, archi,
  cerchi ed ellissi restano esatti), che vale nel contratto di solid-space.

  Cambiano la scheda della 0.8.2 (con le «Note per le schede dopo il
  contratto», dalla valutazione di R1 e R4), le schede PT2 e PT29, la scheda
  della 0.8.5, l'[ADR 0061](adr/0061-retini-con-contorni-curvi.md) (riga
  **Corretto:**), [ROADMAP.md](ROADMAP.md) e
  [verifica/rapporto.md](verifica/rapporto.md).
- **2026-12-02 — Decisioni D12–D15 della 0.8.2.** Nella chat delle schede
  dopo il contratto della 0.8.2 (B4), dopo la chiusura della revisione del
  contratto della gemella
  ([`[0.4-CS]` #333](https://github.com/Matleyx78/solid-space/issues/333)), il
  responsabile approva le proposte:
  - **D12, spline che `geom2d` rifiuta:** una spline che `supported()` accetta
    e solid-space rifiuta (un nodo interno ripetuto così che la curva si
    spezza, coordinate o nodi oltre 2^50, pesi con un rapporto oltre 2^20, una
    curva ridotta a un punto) si legge, si disegna, si riscrive, si trasforma
    e si sceglie con la finestra (l'inviluppo dei punti di controllo); niente
    clic, attraversamento, snap, grip, proprietà modificabili né comandi di
    modifica, che la rifiutano con il messaggio dell'operazione non riuscita
    (ADR 0035, punto 23). AutoCAD non le crea;
  - **D13, il lato di `OFFSET` per ellissi e spline:** lo legge Tecnigrafo,
    come il clic di `TRIM` (ADR 0035, punto 5), dal punto più vicino di
    solid-space e dalla tangente in quel parametro calcolata da Tecnigrafo,
    con il segno del prodotto vettoriale confrontato esattamente con 0; il
    contratto (`free_offset.hpp`, ADR 0022 di solid-space) lascia il segno al
    chiamante e non dà la tangente;
  - **D14, spline per passaggi chiuse:** come AutoCAD, una spline chiusa e
    periodica della `SPLINE` nuova o di *Close* di `SPLINEDIT` (`70` 3115) si
    scrive senza punti di passaggio, come D7; la chiusa con tangente della
    `SPLINE` vecchia (`70` 1067) li tiene;
  - **D15, i pezzi di `BREAK` su una spline per passaggi:** li perdono tutti e
    due (`70` 1288); AutoCAD lascia al primo pezzo una parte dei punti di
    passaggio con nodi che non corrispondono più alla curva (B5 di
    `autocad-curve-modifica`), e Tecnigrafo non lo copia.

  Cambiano gli
  ADR [0059](adr/0059-spline.md) e [0060](adr/0060-curve-nei-comandi-di-modifica.md)
  (righe **Corretto:**), la scheda PT8 (D14) e il piano della
  [0.8.2](tappe/0.8.2-curve.md), con le schede PT11–PT24.
- **2026-12-02 — D11 della 0.8.2.** Nella stessa chat, dopo
  `autocad-spline-tolleranza` (dxf-test-file#31, AutoCAD LT 2026): S5 di
  `autocad-spline-passaggi` scritta con i punti di controllo interni spostati,
  anche con la curva dentro la tolleranza, torna da AutoCAD con i suoi punti
  di controllo, cifra per cifra. Il responsabile approva la proposta (b) della
  [#1081](https://github.com/Matleyx78/tecnigrafo/pull/1081): una spline con
  tolleranza diversa da 0 interpolata da Tecnigrafo si scrive **senza** punti
  di passaggio, come D7, così in AutoCAD resta la nostra curva; un campo di
  `core::Spline` che non va nel file (`fitByTecnigrafo`, PT5) lo ricorda, lo
  mettono `SPLINE`, `SPLINEDIT` e i grip, lo legge il codec DXF. Le spline
  lette da un file si riscrivono con i loro punti. Cambiano
  l'[ADR 0059](adr/0059-spline.md), punto 5, e le schede PT5, PT6, PT8, PT12,
  PT14, PT15 e PT17.
- **2026-12-02 — Decisioni D16 e D17 della revisione del piano della 0.8.2.**
  Dal verbale di Codex sulla pull request delle schede della 0.8.2 (B4a), il
  responsabile approva le proposte:
  - **D16:** in *Refine* *Delete* di `SPLINEDIT`, con il clic alla stessa
    distanza da due vertici si toglie il primo nell'ordine dei vertici, come
    gli altri pareggi dentro un'entità (REGOLE-NUMERICHE.md, sezioni 3 e 4);
    lo stesso per il punto di passaggio di *Kink*;
  - **D17:** il lato di `OFFSET` quando il punto più vicino è uno spigolo di
    una spline e le due tangenti danno lati opposti è il lato esterno della
    svolta, come per lo spigolo di una polilinea; con una svolta nulla, nessun
    lato.

  Cambiano le schede PT16 e PT19 e l'[ADR 0060](adr/0060-curve-nei-comandi-di-modifica.md),
  punto 2.
- **2026-12-02 — D18 della 0.8.2, *Fit data* di `SPLINEDIT`.** Dopo
  `autocad-splinedit-3` (dxf-test-file#33): AutoCAD, dopo *Kink*, tiene i
  punti di passaggio nella sessione; su una spline `70` 1288 letta da un file
  li ricostruisce dalla curva; *Add* mette il nodo nuovo a metà fra i vicini;
  due *Kink* di fila fanno due spigoli. Il contratto di solid-space non lo
  regge (`kinkSpline` uno spigolo, `fitSpline` solo nodi *Chord*, *Square
  root*, *Uniform*). Il responsabile sceglie di semplificare, senza richieste
  nuove: *Fit data* solo per una spline con i punti di passaggio; dopo *Kink*
  il sottomenu si chiude (uno spigolo per volta); una `70` 1288 letta da un
  file non ha *Fit data*; *Add* rifà la spline con il metodo dei nodi della
  spline, e i casi controllano la curva sui punti, non i nodi. Le differenze
  vanno nell'[ADR 0059](adr/0059-spline.md), punto 6, e nel manuale (PT29).


- **2026-12-03 — Decisioni della revisione PT11 della 0.8.2.** Dopo il verbale
  delle interfacce e lo smistamento della issue #1098, il responsabile decide:
  - **A:** nello stesso `SPLINEDIT`, *Open* immediatamente dopo *Close*
    ripristina la spline precedente cifra per cifra; ogni altro *Open* applica
    `openedSpline`, e una chiusa senza il punto di controllo finale doppione
    rifiuta l'operazione;
  - **B:** ogni modifica di PT15, comando, pannello o grip che produce una
    spline non accettata da `acceptedBySolidSpace` è rifiutata senza cambiare
    l'entità (`std::nullopt`, `Cannot edit this spline.`,
    `kInvalidPropertyValue` o `GripOutcome::Invalid` secondo l'interfaccia);
  - **C:** allo spigolo di `OFFSET`, se un solo prodotto è zero, vale il segno
    del prodotto non nullo, cioè il lato esterno della svolta;
  - **F:** *DYnamic* di `LENGTHEN` su un arco d'ellisse con il punto nel centro
    è rifiutato con `Cannot LENGTHEN this object by dynamic point.`;
  - **G:** per una spline rifiutata, la proprietà `closed` in sola lettura è il
    segnale `kSplineClosed`, senza interrogare solid-space.

  Lo stesso smistamento applica le regole già esistenti: nei grip vale l'ADR
  0034, punto 5; in un `JOIN` multiplo la sorgente è il primo oggetto scelto e
  `consumed` conserva gli indici dell'ingresso; `joinToSpline` conserva il
  vertice del pezzo precedente entro epsilon(M), senza riferimenti dipendenti
  dal lato della fascia. Cambiano le schede PT12–PT23.
- **2026-12-02 — Decisioni della revisione delle interfacce 0.8.2-PT1.** Il
  responsabile approva lo smistamento della revisione #1084:
  - i gruppi 41 validi si usano e si conservano anche senza il bit razionale
    4; con grado 2, nodi `0,0,0,1,1,1`, controlli
    `(1,0),(1,1),(0,1)`, pesi `1,√2/2,1` e `70=8`, `pointAt(0.5)` vale
    `(√2/2,√2/2)` e il giro DXF lascia `70=8`;
  - `BREAK` con un solo punto, anche `@`, su una polilinea chiusa dà
    `Cannot break a closed, periodic curve at only one point.` e non cambia
    l'entità;
  - il verso di una polilinea chiusa, anche autointersecante, è il segno
    dell'area orientata, con lacci e segmenti circolari dei bulge: positiva
    antioraria, negativa oraria, zero nel verso di memorizzazione;
  - `LENGTHEN` che con *DElta*, *Percent* o *Total* di lunghezza porta un arco
    o un segmento curvo a `2π` o oltre dà `Invalid angle.` ai due estremi.

  Le altre correzioni del verbale rendono canoniche le posizioni sui vertici
  prima di `partOf`, propagano `NotRepresentable`, mantengono separati i rami
  di una spline discontinua, associano i gruppi XYZ prima della separazione,
  distinguono la normale DXF assente, circoscrivono la conservazione dei
  segnali alle similitudini, consegnano gli angoli non ridotti, misurano tutta
  la polilinea per *Percent* e *Total*, fanno dipendere l'anteprima di PT10 da
  PT9 e consegnano al comando anche il testo non numerico della domanda del
  grado. Cambiano gli ADR [0059](adr/0059-spline.md) e
  [0060](adr/0060-curve-nei-comandi-di-modifica.md) e le schede PT3, PT4, PT6,
  PT8, PT9 e PT10.
- **2026-12-03 — Limite di tempo di `app_widgets` con i sanitizer.** La CI di
  `main` è rossa (#1139) perché nel job Linux (ASan, UBSan) `app_widgets`, che
  esegue tutta la suite `tg_app_tests` come una voce sola, supera il limite di
  120 s calcolato sulla CI di Windows: durava già 101,25 s nell'ultima
  esecuzione verde (run 47079810088) ed è stata fermata a 120 s mentre andava
  ancora avanti (run 47104890871). Il responsabile decide, in chat, di
  applicare alle build con i sanitizer la regola già scritta nel commento
  (tre volte la durata misurata, arrotondata ai 30 s): **360 s** solo quando
  `TG_SANITIZE OR TG_FUZZ`, 120 s nelle altre build. `app_gallery` resta a
  120 s, perché sotto ASan dura meno della metà del limite (al più 8,43 s).
  Scartate la disattivazione e la divisione del test. Pacchetto fuori tappa
  [F13](tappe/fuori-tappa/F13-tempo-app-widgets-sanitizer.md) (#1141).
- **2026-12-04 — Centro del cerchio in *LENGTHEN* *DYnamic*.** Per un arco o
  un segmento con bulge di una polilinea aperta, se il punto indicato è
  esattamente il centro del cerchio di supporto calcolato da Tecnigrafo, la
  direzione radiale non esiste: ai due estremi l'operazione dà `Refused` con
  `Cannot LENGTHEN this object by dynamic point.`, non cambia l'entità e il
  comando prosegue come dopo il rifiuto di una stazione non positiva di N3.
  Il confronto è esatto, senza la tolleranza del documento; per un segmento
  con bulge vale il centro costruito da `arcFromBulge`. Con il puntatore nel
  centro l'anteprima non mostra modifiche. La decisione corregge N3 in
  [REGOLE-NUMERICHE.md](REGOLE-NUMERICHE.md), sezione 3, punto 10, e la scheda
  [PT4](tappe/0.8.2/PT4-lengthen.md) (#1089).
- **2026-12-05 — Claude lavora solo con Opus.** Eccezione a tappa aperta,
  dichiarata dal responsabile dopo l'arresto di RS16b di solid-space
  ([solid-space#407](https://github.com/Matleyx78/solid-space/issues/407)):
  avviato due volte con Haiku, perché la fascia leggera del piano lo indicava,
  si è fermato senza scrivere i riferimenti. In Tecnigrafo e in solid-space
  Claude lavora solo con Opus 5.5, in ogni fascia; la fascia e il piano
  scelgono solo l'impegno. Nella tabella di
  [LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md), «Modello e impegno»,
  leggero diventa Opus 5.5 basso per Claude, e `.github/workflows/claude.yml`
  usa sempre Opus, qualunque modello citi il commento (`scripts/avvia.sh`
  scriveva già `[modello: opus]`). Codex non cambia. Nel piano della
  [tappa 0.8.2](tappe/0.8.2-curve.md) cambia «Fasce e modelli». L'ADR 0053
  dice ancora che il commento sceglie il modello: vale questa decisione. La
  stessa decisione è nel `DECISIONI.md` di solid-space.
- **2026-12-05 — `AAA-UNISCI`: coda, «main rosso» e attesa di tutti i
  controlli.** Correzione decisa come **eccezione a tappa aperta**
  ([#1159](https://github.com/Matleyx78/tecnigrafo/issues/1159)), dopo tre
  difetti visti nelle esecuzioni:
  - **coda:** GitHub tiene una sola esecuzione in attesa per gruppo di
    concorrenza e annulla la precedente, e il workflow partiva per ogni
    etichetta: un `AAA-UNISCI` in attesa veniva annullato senza esito, anche
    da `pronta` o `AA-Presa in carico` messe da un agente (il 5 dicembre 7
    volte su 13; seconda proposta della
    [#1143](https://github.com/Matleyx78/tecnigrafo/issues/1143)). Ora filtro
    e concorrenza stanno sul job, `scripts/unisci.py` alla fine di ogni
    esecuzione tratta, nell'ordine in cui sono state messe, le pull request
    che hanno ancora l'etichetta, e un'esecuzione ogni ora (`--coda`)
    riprende quelle rimaste;
  - **«main rosso»:** la pull request che corregge `main` veniva rifiutata
    perché la issue era aperta (#1157 con la #1155). Ora passa se cita la
    issue nella descrizione; il workflow la aggiorna sempre con `main` e la
    unisce solo con tutti i controlli verdi;
  - **attesa:** dopo l'aggiornamento con `main` aspettava solo `ci.yml` e poi
    si rifiutava per un altro workflow ancora in corso (#1138); ora aspetta
    tutti i controlli del commit nuovo;
  - **pacchetto riconosciuto dalla issue:** il verbale dell'altro agente si
    chiedeva solo se il titolo della pull request portava `[X.Y-PTN]`, e non
    sempre lo porta (#1153, «… (0.8.2-PT10)»). Ora vale anche il titolo della
    issue collegata o la sua etichetta `pacchetto`.

  Il responsabile ha chiesto lo stesso comando, già corretto, in solid-space
  (solid-space#443, Catena 6) e ha permesso, per questo, di scrivere in
  quel repository dalla stessa chat. Il punto 4 della prima proposta della
  #1143 (niente merge se la issue di `Closes` porta `decisione`) resta per la
  pausa. Come per la #1076, questa pull request si unisce a mano.
- **2026-12-06 — PT13 senza i tratti comuni fra due spline.** Nella
  revisione di PT13 ([#1169](https://github.com/Matleyx78/tecnigrafo/pull/1169),
  giro 1) è emerso che `intersect()` di `any_curve.hpp` di solid-space, al
  commit `cf82567`, non termina quando due spline hanno un tratto in comune
  (due spline identiche, una copia con i punti di controllo in ordine inverso,
  due spline dritte con un tratto comune parziale); la correzione è chiesta a
  solid-space in
  [solid-space#466](https://github.com/Matleyx78/solid-space/issues/466). Il
  responsabile sceglie di unire PT13 senza quel caso
  ([#1101](https://github.com/Matleyx78/tecnigrafo/issues/1101)): dalla scheda
  di PT13 escono, nel punto 3 e in «Test richiesti», `intersect` fra due
  spline sovrapposte e lo snap *Intersezione* vicino a due spline sovrapposte,
  e quei test passano alla scheda di PT18, che dipende anche da
  solid-space#466 perché i tagli usano le stesse intersezioni. Fino a PT18 lo
  snap *Intersezione* vicino a due spline sovrapposte resta un blocco noto
  ([tappe/0.8.2](tappe/0.8.2-curve.md), «Modifiche al piano»).
- **2026-12-08 — RT19: osservare i pezzi di `OFFSET` senza fissare la spline.**
  Dopo lo «Smistamento di Claude» nella
  [#1109](https://github.com/Matleyx78/tecnigrafo/issues/1109), il responsabile
  sceglie A: PT19 realizza in `script/src/curve_questions.cpp` due domande,
  annunciate prima di RT19 nel catalogo e in `script/src/question_table.cpp`
  con risposta `error: question not implemented yet`:
  - `offset-pieces <E> <d> x,y [units=<n>]`: per ogni pezzo spline, nell'ordine
    di `OffsetResult` (`entity`, poi `more`),
    `SPLINE degree=3 closed=yes|no start=x,y end=x,y`, separati da `; `;
    `none` per linee, archi, cerchi e polilinee con `Done`; altrimenti
    `vanished`, `failed` o `no-side`, come `offset`;
  - `offset-distance <E> <d> x,y x1,y1 [units=<n>]`: la distanza di `x1,y1`
    dal pezzo più vicino, o gli stessi esiti di `offset`.

  RT19 prende estremi e `closed` dal corpus di solid-space: O1 dà un pezzo
  chiuso, con `start=end=68.7,200`. Per `offset-distance` i campioni della
  parallela esatta hanno distanza attesa 0 con la tolleranza propria di ogni
  caso, `T = 2^-16 * S`, come `kRelativeOffsetSplineTolerance` di
  `free_offset.hpp`: `S` è il maggiore fra `|d|` e il lato più lungo del
  riquadro esatto della curva data. Il valore di `T` si scrive con
  `!tolerance absolute`; `0.000762939453125` resta solo nell'esempio O1
  (`S = 50`). Gli estremi conservano le tolleranze del corpus. È la
  precisazione del responsabile per la
  [#1178](https://github.com/Matleyx78/tecnigrafo/pull/1178), sullo stesso ramo.
  Il comando si verifica con `OFFSET`, `ERASE` a finestra sui soli pezzi (`2 found` per
  O5), Invio, `U`, `U`, senza rapporti con i pezzi nel disegno. La scelta
  corregge il punto 4, i file, i test e la prova a secco della
  [scheda PT19](tappe/0.8.2/PT19-offset.md) e aggiunge le due righe in
  [domande.md](verifica/domande.md). I nodi e i punti di controllo delle
  spline approssimate restano liberi entro il contratto di solid-space;
  `offset` continua a serializzare le entità complete. Dopo il merge della
  correzione riparte RT19 (#1109), prima del lavoro PT19 (#1110).
- **2026-12-02 — DWG: codec ibrido e decisioni dell'analisi.** Registrata il
  2026-12-12, nella pausa dopo la 0.8.2: le decisioni stavano solo nei
  commenti della [#1075](https://github.com/Matleyx78/tecnigrafo/issues/1075).
  Dopo l'analisi di ACadSharp e LibreDWG
  ([#1082](https://github.com/Matleyx78/tecnigrafo/issues/1082), in
  `Matleyx78/dwg-analisi`) il responsabile decide:
  - **codec ibrido:** da ACadSharp (MIT) si portano flusso di bit, contenitore
    R2004, classi, mappa degli handle e cornice degli oggetti; i tipi e le
    variabili d'intestazione si scrivono da noi, con una descrizione unica per
    tipo che serve a leggere e a scrivere, e i codificatori passano dalla 0.8.4
    alla 0.8.3; lo scrittore di ACadSharp non si porta. Un oggetto non
    modificato si riscrive con i suoi bit originali. Cambia la
    [#634](https://github.com/Matleyx78/tecnigrafo/issues/634), che prevedeva
    il port intero;
  - **D4, B rivista:** i tipi decodificati nella 0.8.3 (gestiti e struttura,
    oggetti di ogni disegno fatto dal modello, tipi comuni) e i grezzi, con
    l'elenco nella [scheda della 0.8.3](tappe/0.8.3-dwg-lettura.md); i file di
    prova di `POLYLINE` e `VERTEX` vanno in `dxf-test-file/dwg/`
    (`dwg-polilinee`);
  - **D5, A:** LibreDWG (GPL-3.0-or-later) è una fonte dei campi, con riga di
    provenienza e avviso di copyright, non di codice da tradurre; le sue
    letture sbagliate non si copiano;
  - **D6, A con i bit originali:** un DWG letto diventa la sequenza di gruppi
    del suo DXF, nell'ordine di AutoCAD, e i confronti si fanno in DXF per
    handle (non in JSON, come diceva la #634); accanto ai gruppi restano i bit
    originali di ogni oggetto;
  - **D8, no:** ODA File Converter fuori dalla CI; il giudice della scrittura
    è AutoCAD (D7);
  - **correzioni:** negli oggetti decodificati un riferimento a un oggetto
    cancellato o omesso si toglie, salvo i reattori (eccezione all'ADR 0018,
    punto 4, per il DWG); i bit grezzi restano come sono. Gli oggetti persi a
    ogni salvataggio sono due e non tre, e il primo buco da colmare è
    `TABLESTYLE`. Dai criteri della 0.8.3 e della 0.8.4 esce l'uguaglianza con
    LibreDWG: resta «LibreDWG legge senza errori».

  Nessuna dipendenza del programma: il codice portato è nostro, LibreDWG gira
  solo nella CI come controllo. Le release nuove delle fonti si guardano a ogni
  pausa fra tappe, come dirà l'ADR «DWG: lettura e scrittura». Cambiano le
  schede [0.8.3](tappe/0.8.3-dwg-lettura.md) e
  [0.8.4](tappe/0.8.4-dwg-scrittura.md) e la [ROADMAP](ROADMAP.md); la #1075
  e la #1082 si chiudono.
- **2026-12-12 — Proposte di metodo della 0.8.2 e della 0.4, e perdite di
  tempo.** Voce comune ai due repository. Nella pausa dopo la 0.8.2 di
  Tecnigrafo e la 0.4 di solid-space il responsabile decide, una per una, le
  proposte di [Tecnigrafo#1143](https://github.com/Matleyx78/tecnigrafo/issues/1143)
  e di [solid-space#443](https://github.com/Matleyx78/solid-space/issues/443) e
  le piste dell'analisi delle perdite di tempo
  ([Tecnigrafo#1197](https://github.com/Matleyx78/tecnigrafo/issues/1197):
  148 ore ferme nella 0.8.2, quasi sempre in attesa del responsabile). Come il
  2026-11-28, per repository una pull request di soli documenti e una di
  codice e CI:
  - **regole, nella pull request di documenti**
    ([agenti/catena.md](agenti/catena.md)):
    - **CI non finita** (#1143, punti 2 e 4): prima di `pronta` il revisore
      guarda una volta la CI dell'ultimo commit e la issue di `Closes #N`.
      CI non finita o rossa: [bloccante] «CI non finita» e correzioni; se è
      l'unica, l'esecutore aspetta la CI e mette lui `pronta`. Issue con
      `decisione`: niente `pronta`. Scartato il punto 3 (la sentinella che
      toglie `pronta`);
    - **Lavoro non completato** (#1143, Codex con il modello di serie): chi
      non corregge tutte le [bloccante] non passa alla revisione, commenta
      «Lavoro non completato» e termina senza `decisione`; non consuma un
      giro;
    - **macchina non assegnata** (#1143, macOS, punto 3): un job annullato
      con «not acquired» è la terza fermata senza `decisione`;
    - **una riga da copiare per scelta** in ogni [decisione], così si
      risponde anche dal telefono. Scartate le decisioni a orari fissi
      (#1197, pista 6): sulle decisioni vere non avrebbero anticipato nessuna
      risposta;
    - **Effetto pratico** (Tecnigrafo#1174, R9 e D12): una [decisione] su un
      numero o una geometria dice che cosa cambia in un disegno vero; sotto
      la tolleranza, nella fascia o fuori dall'uso reale non è una decisione,
      e lo smistamento la rimanda come applicazione della regola. La fascia
      non si allarga finché casi veri non lo chiedono;
    - **percorso critico** (#1197, pista 3): nel piano della gemella i PS che
      sbloccano il percorso critico di Tecnigrafo vanno in testa, con la
      fascia forte, e le issue che li aspettano dicono quando
      ([LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md));
    - **riferimenti** (#1143, 9 dicembre): chi scrive i riferimenti rilegge
      i valori attesi contro le regole scritte e lo dichiara (in Tecnigrafo
      c'era già, con `docs/verifica/domande.md` aggiunto alla lista);
  - **nella pull request di codice e CI**, con i documenti che descrivono
    script e workflow:
    - `scripts/passa.sh` rifiuta il passaggio in revisione se la CI
      dell'ultimo commit non è finita e verde (#1143, punto 1);
      `scripts/unisci.py` non unisce se la issue di `Closes` porta
      `decisione` (punto 4);
    - **Codex** (#1143, strada B): si prova sempre con la menzione; dopo un
      «Lavoro non completato» la catena mette `avvia-da-chat` con il
      messaggio pronto e il responsabile lo avvia dalla chat, con modello e
      impegno scelti. Scartati il dot, Codex in GitHub Actions con il piano
      Pro e lo scambio dei ruoli con Claude; la soluzione vera è la macchina
      locale;
    - **macOS** (#1143, punti 1 e 2): rilancio automatico, al massimo due
      volte per commit, dei job annullati con «not acquired»; `unisci.py`
      aspetta invece di rifiutare e, se la pull request è indietro rispetto a
      `main`, la aggiorna subito; la sentinella non mette `ferma` durante un
      rilancio. Scartato macOS fuori dalle pull request (punto 4);
    - **merge automatico** (#1197, pista 1b): ogni ora `unisci.py` unisce,
      senza etichetta, le pull request `pronta` con tutti i controlli verdi,
      con i controlli di oggi (revisione, `decisione` anche sulla issue,
      «main rosso», aggiornamento con `main`). Il responsabile legge dopo il
      merge; `AAA-UNISCI` resta per unire subito;
    - **pacchetti liberati** (solid-space#443, Catena 7; #1197, piste 4 e
      10): `scripts/liberati.py` anche in solid-space; nei due repository
      gira anche ogni ora e all'apertura della tappa, e non avvia una issue
      che aspetta un PS finché non ha la sua riga «Sottomodulo di
      solid-space», che il pacchetto usa per spostare il sottomodulo e che il
      workflow orario scrive prima di avviare;
    - **riferimenti** (#1143, 9 dicembre, solo Tecnigrafo): lettura a secco
      dei casi in attesa e controllo di forma del rapporto atteso in CI. In
      solid-space `valida_corpus.py` controlla già la forma dei casi in
      attesa;
    - **misura** (#1197): lo script della issue entra in
      `scripts/misura_pacchetti.py` di Tecnigrafo, senza doppi conteggi fra
      issue e pull request né `decisione` rimaste su issue chiuse, con la
      categoria «attesa della gemella» e tre misure distinte (ore con un
      pacchetto avviabile non partito, ore tolte al percorso critico,
      interventi del responsabile evitati). Il responsabile legge la quota
      settimanale ogni mercoledì mattina e la scrive nella issue «Uso
      settimanale degli abbonamenti»
      ([Tecnigrafo#1204](https://github.com/Matleyx78/tecnigrafo/issues/1204)),
      che la misura raccoglie a ogni chiusura;
  - **rimandato:** il lavoro di riserva avviato da solo (#1197, pista 2), fino
    alla macchina locale;
  - **macchina locale** ([Tecnigrafo#1174](https://github.com/Matleyx78/tecnigrafo/issues/1174),
    [solid-space#476](https://github.com/Matleyx78/solid-space/issues/476)):
    confermate D3–D8; D2 segue il merge automatico; D11 senza scambio dei
    ruoli (un tentativo con impegno più alto, poi arresto con il quesito), e
    quindi D13 cade; D12 come sopra. D10: prove F0–F3 subito in
    `prova-orchestratore` e, passata la F3, pilota su una catena dei
    repository veri anche a tappa aperta, come eccezione, con ADR e regole
    scritti prima. La macchina è la priorità. Nella
    [Tecnigrafo#1165](https://github.com/Matleyx78/tecnigrafo/issues/1165)
    le prove T3, T5, T6 e T8 non si fanno; resta la T10.
- **2026-12-12 — Gemella della 0.8.5 anticipata.** Voce comune ai due
  repository. La 0.8.3 e la 0.8.4 di Tecnigrafo (DWG) non chiedono niente a
  solid-space, e nella 0.8.2 l'attesa della gemella è stata la perdita più
  grossa sulla durata (circa 98 ore,
  [Tecnigrafo#1197](https://github.com/Matleyx78/tecnigrafo/issues/1197)).
  La gemella della 0.8.5 (richiesta
  [solid-space#329](https://github.com/Matleyx78/solid-space/issues/329),
  retini con lati di ellissi e spline) si apre durante la 0.8.3, avanza
  durante le due tappe del DWG con valutazione, ADR, contratto e pacchetti, e
  si chiude insieme alla 0.8.5. È una deroga ad «avanzano insieme» (ADR 0030
  di Tecnigrafo) e cambia la decisione del
  2026-12-01 nella [solid-space#324](https://github.com/Matleyx78/solid-space/issues/324),
  che rimandava ADR e contratto alla gemella. Il suo piano scrive fra i
  rischi le prestazioni indicative di PS17 della 0.4 e fissa gli obiettivi di
  tempo dei retini con lati curvi.
- **2026-12-12 — Prestazioni e prove della 0.4 al termine delle 0.8.x.** Voce
  comune ai due repository. Il banco delle prestazioni di PS17 il
  responsabile lo esegue in Release al termine di tutte le 0.8.x, insieme
  alle prove manuali di Tecnigrafo; lo stesso per le prove manuali su Linux e
  Windows della 0.4 di solid-space e per le sue parti dal lato di Tecnigrafo
  (promemoria [Tecnigrafo#1072](https://github.com/Matleyx78/tecnigrafo/issues/1072)).
  Se le prove mostrano un problema di prestazioni, si corregge con un lavoro
  fuori tappa, in solid-space, in Tecnigrafo o in tutti e due. La correzione
  di [solid-space#498](https://github.com/Matleyx78/solid-space/issues/498)
  (falso `-Wnull-dereference` con GCC 14 in Release), entrata dopo il tag
  `v0.4.0`, non porta una `v0.4.1`: Tecnigrafo compila solid-space senza gli
  avvisi come errori, e il sottomodulo si sposta con la gemella successiva.
- **2026-12-12 — ADR 0031, idee e documenti della pausa dopo la 0.8.2.**
  - **ADR 0031, punto 5:** il tipo di un'entità cambia conservandola solo
    quando lo fa AutoCAD, con un caso preso da AutoCAD come prova; oggi da
    `CIRCLE` ad `ARC` e da `SPLINE` a `LWPOLYLINE` (*Convert to Polyline* di
    `SPLINEDIT`, decisione del 2026-12-11 sulla PR #1195), con il limite noto
    dei gruppi della spline non gestiti
    ([#1143](https://github.com/Matleyx78/tecnigrafo/issues/1143));
  - **idee:** chiuse la #1075 e la #1082, finite nelle schede della 0.8.3 e
    della 0.8.4. Restano aperte la
    [#634](https://github.com/Matleyx78/tecnigrafo/issues/634) e la
    [#868](https://github.com/Matleyx78/tecnigrafo/issues/868) per il
    dopo-1.0, la [#1174](https://github.com/Matleyx78/tecnigrafo/issues/1174)
    (macchina locale) e la
    [#1165](https://github.com/Matleyx78/tecnigrafo/issues/1165), registro
    della T10;
  - **documenti:** le note di rilascio della [0.8.1](rilasci/0.8.1.md) e della
    [0.8.2](rilasci/0.8.2.md) e le loro schede passano a «rilasciata» e
    «chiusa»; la [scheda della 0.8.5](tappe/0.8.5-blocchi.md) e la
    [ROADMAP](ROADMAP.md) dicono della gemella anticipata. Con la #1143 si
    chiude la milestone `v0.8.2`; con la #1197 la raccolta dei dati delle
    perdite di tempo, che continua con la misura di ogni chiusura.
- **2026-12-14 — DWG: `SPLINE` gestita, punti di passaggio e `TABLESTYLE`.**
  Dopo il secondo lotto dei DWG di prova, letto nel § 9 dell'analisi
  ([#1082](https://github.com/Matleyx78/tecnigrafo/issues/1082), PR
  Matleyx78/dwg-analisi#17), il responsabile decide nella
  [#1075](https://github.com/Matleyx78/tecnigrafo/issues/1075):
  - **D4, aggiunta A** (2026-12-13): la `SPLINE`, gestita da Tecnigrafo dalla
    0.8.2, entra fra i tipi gestiti decodificati nella 0.8.3, con i gruppi che
    AutoCAD calcola per il DXF. I punti di controllo si ricavano dai dati di
    adattamento con `spline_fit` di solid-space (ADR 0023 di solid-space, già
    nel sottomodulo), e le spline chiuse per vertici si scrivono nella forma
    del DXF, con il codice 70 e la normale delle spline piane. Scartate B
    (`SPLINE` grezza fino a un completamento) e C (solo le spline per vertici
    di controllo). I 22 tipi gestiti della D4 erano quelli di prima della
    0.8.2;
  - **punti di passaggio:** una spline per punti di passaggio letta da un DWG
    porta nel documento anche i suoi punti di passaggio, oltre ai punti di
    controllo, come il modello della 0.8.2. Nel DXF valgono D7 e D14 della
    0.8.2: senza punti di passaggio per i nodi *Square root* e *Uniform* e per
    le chiuse della `SPLINE` nuova, quindi il DWG → DXF resta uguale al
    gemello. Nella 0.8.4 i punti di passaggio servono a riscrivere la spline
    nella forma del DWG 2013 e 2018;
  - **`TABLESTYLE`, nessun'altra variante:** bastano la base, le 10 varianti e
    `CELLA-PROVA`. La traduzione verso il DXF di un colore vero o con nome,
    mai esercitata, è un limite noto del pacchetto: non fa rifiutare il file.

  Cambiano le schede [0.8.3](tappe/0.8.3-dwg-lettura.md) e
  [0.8.4](tappe/0.8.4-dwg-scrittura.md).
- **2026-12-14 — Piano della 0.8.3: D1–D3, N1 e N2.** Preparando il piano
  della [0.8.3](tappe/0.8.3-dwg-lettura.md) (B1), il responsabile decide le
  scelte che il piano gli porta, una alla volta:
  - **D1, B:** nella 0.8.3 un disegno letto da un DWG non si salva: `QSAVE`,
    `SAVE` e `SAVEAS` lo rifiutano con `Cannot save <nome>: saving a drawing
    read from a DWG file is not available yet.`, e il disegno resta aperto;
    lo stesso alla domanda «Save changes?». La regola cade con la 0.8.4, che
    porta l'avviso della D3 ([ADR 0062](adr/0062-dwg-lettura-e-scrittura.md),
    punto 10). Scartate A (l'avviso della D3 anticipato qui) e C (omettere i
    grezzi senza dirlo, contro l'ADR 0006);
  - **D2, C:** `-INSERT` di un DWG con entità grezze nello spazio modello, che
    non si possono portare nel disegno, fa come l'avviso della D3: le elenca
    per tipo e chiede `Insert the block without them? [Yes/No] <No>:`; con
    *Yes* il blocco si fa senza di loro, con *No*, Invio o Esc l'inserimento
    si annulla senza cambiare il disegno. Scartate A (rifiuto) e B (inserire
    senza chiedere);
  - **D3, A:** una spline per punti di passaggio con tolleranza letta da un
    DWG 2013 o 2018, i cui punti di controllo li calcola Tecnigrafo, ha
    `fitByTecnigrafo` spento, come quelle lette da un DXF: il DXF la scrive con
    i punti di passaggio e la tolleranza, come il gemello, e AutoCAD
    rileggendola rifà la sua curva. Scartata B (acceso, come le spline
    disegnate in Tecnigrafo);
  - **N1, A:** nel confronto con il gemello i punti di controllo e i nodi di
    una `SPLINE` si confrontano entro la fascia di `spline_fit` di solid-space
    (2^-44 per la grandezza dei dati), non entro 1e-9;
  - **N2, A:** le date dell'intestazione si confrontano entro 1e-8 giorni.

  N1 e N2 sono in [REGOLE-NUMERICHE.md](REGOLE-NUMERICHE.md), sezione 5. Non
  servono richieste a solid-space e non manca nessun file di prova.
- **2026-12-14 — Revisione del piano della 0.8.3: D2b.** Nel verbale della
  revisione del piano (pull request #1210, giro 1) Codex porta un punto
  [decisione]: un'entità del DWG riconoscibile come entità, ma di cui né i dati
  comuni né le liste dei blocchi dicono a quale spazio o blocco appartiene,
  resta solo nei bit, e `-INSERT` non saprebbe se è parte del blocco. Il
  responsabile sceglie **B**: l'avviso della D2 la elenca a parte, prima di
  cambiare il disegno, e dice che può far parte del contenuto e che il blocco
  può risultare incompleto; la domanda c'è anche quando sono le sole entità
  che si rischia di perdere. Con *Yes* l'importazione va avanti senza di loro;
  con *No* (predefinita), Invio o Esc l'inserimento si annulla senza cambiare
  il disegno. Scartata A (rifiutare l'importazione con una diagnosi). Nella
  scheda [PT28](tappe/0.8.3/PT28-insert-dwg.md), con la lettura di
  [PT10](tappe/0.8.3/PT10-read-dwg.md) (punto 1.5) e l'[ADR
  0062](adr/0062-dwg-lettura-e-scrittura.md), punto 10.
- **2026-12-16 — DWG, il nome di un record grezzo (#1211, PT1).**
  Dopo il [verbale di Codex](https://github.com/Matleyx78/tecnigrafo/issues/1211#issuecomment-7742409214)
  e lo [smistamento di Claude](https://github.com/Matleyx78/tecnigrafo/issues/1211#issuecomment-7742429263),
  il responsabile sceglie **A** al punto 1. Se per produrre i gruppi DXF
  serve il nome di un record di tabella rimasto grezzo, anche l'oggetto
  che lo nomina resta grezzo. Per la linea dell'esempio si legge
  `object 20 (LINE) kept as DWG data: LAYER 12 cannot be read`.
  Nessun gruppo e nessun layer o tipo di linea sostitutivo (scartata B).
  Valgono il posto e i conteggi delle altre grezze, anche per `OPEN` e
  per la domanda D2 di `-INSERT` ([PT9](tappe/0.8.3/PT9-descrizione-unica.md),
  [PT10](tappe/0.8.3/PT10-read-dwg.md)).

  I punti 2 e 3 applicano regole già decise. `EXPLODE` rifiuta il blocco
  con entità solo nei bit al livello da esplodere e la quota con quella
  grafica (0.8, PT29). L'inserimento con un attributo solo nei bit resta
  grezzo intero (ADR 0044, punto 4). La D2 conta `INSERT 1` e con *Yes*
  omette l'intera sequenza. Le correzioni sono nel
  [piano della 0.8.3](tappe/0.8.3-dwg-lettura.md), sezione 8.
- **2026-12-25 — Macchina della catena: regole e pilota nella 0.8.3.** Chiuse
  le prove in `prova-orchestratore`
  ([#1165](https://github.com/Matleyx78/tecnigrafo/issues/1165)), il
  responsabile prepara il pilota deciso il 2026-12-12 (D10 della
  [#1174](https://github.com/Matleyx78/tecnigrafo/issues/1174)), con ADR e
  regole scritti prima:
  - **ambito:** alcune catene della 0.8.3, a tappa aperta e solo in Tecnigrafo.
    La coppia di tappe con solid-space viene dopo; supera la scelta del
    2026-12-21, che partiva dalla coppia;
  - **interruttore:** la variabile `MOTORE_CATENA` vale per tutto il
    repository. Per il pilota le catene aperte insieme sono al più 3, con la
    variabile `LIMITE_CATENE`; senza la variabile restano 8. Scartata la scelta
    del motore per singola issue;
  - **`pronta`:** con la macchina la mette solo lei sulle pull request, dopo i
    suoi controlli, perché il merge automatico unisce ciò che è `pronta`.
    Sulla issue di una revisione delle interfacce la mette l'esecutore;
  - **lavoro incompleto:** un altro tentativo con impegno più alto, poi
    `ferma`; non va in revisione nemmeno se una parte è pubblicata. Il
    supervisore si corregge prima del pilota;
  - **smistamento e caso diretto:** per catena al più uno smistamento per una
    fermata dell'esecutore e uno in revisione, nessuno al giro 3; dopo
    un'analisi con «Caso diretto:» un solo altro tentativo;
  - **chat:** resta possibile e consegna il lavoro alla macchina. Con la
    macchina accesa Codex sul web è staccato, quindi dalla chat lavora solo
    Claude.

  Fino al giorno del pilota `MOTORE_CATENA` resta `github` e non cambia niente.
  Workflow e script arrivano con una pull request successiva.
  [ADR 0063](adr/0063-macchina-della-catena.md); [AGENTS.md](../AGENTS.md),
  «Avviato dalla macchina»; [agenti/catena.md](agenti/catena.md), «Con la
  macchina della catena»; [GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md), A2b.
- **2026-12-25 — Macchina della catena: workflow e script.** Il codice delle
  regole dell'[ADR 0063](adr/0063-macchina-della-catena.md), con quattro scelte
  del responsabile:
  - **script propri:** Tecnigrafo ha i suoi (`scripts/macchina.py`,
    `ci_finita.py`, `riavvia.py`). Scartato scaricarli dal `main` di
    `prova-orchestratore`, come fa `solid-space-prova`: una modifica fatta là
    cambierebbe subito la catena di qui;
  - **traccia dell'avvio:** quando un lavoro va alla macchina resta il commento
    «Mandato alla macchina». Finché il lavoro aspetta un posto o la quota la
    macchina può non scrivere niente, e *Liberati* lo rimanderebbe ogni ora
    senza contarlo nel limite;
  - **`MOTORE_CATENA` non leggibile:** `avvia.sh` e `passa.sh` scrivono la
    menzione, con un avviso. Fermarsi con un errore bloccherebbe con `github`
    un agente il cui token non può leggere le variabili; con la macchina accesa
    il passaggio perso lo segnala la sentinella;
  - **tempi della sentinella:** quelli di
    [agenti/catena.md](agenti/catena.md), «Dopo il merge e sentinella»; con la
    macchina guarda le catene ferme fino a 48 ore, non 24.

  Senza `MOTORE_CATENA` = `locale` la catena resta quella di prima.
- **2026-12-26 — Errori noti di LibreDWG.** Il passo «LibreDWG reads the DWG
  sources» ammette gli errori di LibreDWG su un file sano, se dichiarati uno per
  uno con la riga esatta
  ([README](../tests/verifica/libredwg/README.md#errori-noti-di-libredwg)). Il
  primo e unico è `dwg-blocchi-2018` (#1220): LibreDWG 0.15 dà un errore, l'`AUDIT`
  di AutoCAD nessuno. Il DWG resta fra le fonti, perché il riferimento è il
  gemello di AutoCAD e LibreDWG controlla solo la leggibilità. Scartati: togliere
  o rifare il file, che nasconderebbe il caso, e aspettare una release di
  LibreDWG che lo legga. Un altro file con un errore ferma ancora la CI.
  Cambiano le schede [PT2](tappe/0.8.3/PT2-libredwg-ci.md) e
  [PT10](tappe/0.8.3/PT10-read-dwg.md).
- **2026-12-26 — Comandi mancanti nella 0.8.5.** Nel
  [catalogo di parità](parita/comandi.md) 18 comandi erano *assenti* e senza
  tappa: `STRETCH`, `ARRAY`, `MATCHPROP`, `ALIGN`, `DIST`, `AREA`, `ID`,
  `LIST`, `ZOOM`, `PAN`, `REGEN`, `POINT`, `XLINE`, `RAY`, `DIVIDE`,
  `MEASURE`, `DONUT` e `REVCLOUD`. La 1.0 non ammette funzioni nuove, quindi
  si colmano prima. Il responsabile decide:
  - entrano nella [0.8.5](tappe/0.8.5-blocchi.md) come **secondo filone**,
    separato da blocchi, Tecnifont e retini. Scartata per ora una 0.8.6
    apposta: la 0.8 ha retto 81 issue e la 0.8.5 allargata è stimata in 55–65;
    i comandi sono quasi tutti indipendenti dal primo filone, quindi danno
    lavoro alle catene quando quello aspetta;
  - in B1, dopo la 0.8.4, si guarda com'è andata la macchina della catena: se
    il piano supera circa 65 issue o la macchina non regge, il secondo filone
    diventa la **0.8.6**;
  - `ARRAY` non è associativo;
  - restano fuori le opzioni che mancano ai comandi già *presenti*.
- **2026-12-27 — I posti liberi si riempiono a ogni merge.** *Liberati* ha un
  avvio ogni ora, ma GitHub lo fa partire molto meno: fra il 13 e il 27
  dicembre ogni 6,2 ore di mediana, fino a 20,5. Nel pilota sono rimasti posti
  vuoti con dieci issue di riferimenti libere, perché *Dopo il merge* avvia solo
  quelle che il merge libera. Con la macchina della catena *Dopo il merge* avvia
  ora anche *Liberati*, dopo i suoi avvii e con lo stesso limite. Con
  `MOTORE_CATENA` = `github` resta com'era: un avvio con la menzione conta fra
  le catene aperte solo quando l'agente prende in carico, e il limite si
  supererebbe. Resta da decidere un avvio puntuale da fuori, per i posti che si
  liberano senza un merge e per la sentinella.
  [agenti/catena.md](agenti/catena.md), «Dopo il merge e sentinella».
- **2026-12-27 — `ELLIPSE` con normale −Z: centro e asse sono globali (#1239,
  RT15).** Claude si ferma su RT15 della 0.8.3 con tre punti
  ([arresto e smistamento](https://github.com/Matleyx78/tecnigrafo/issues/1239)).
  Il responsabile decide il terzo, **A**: di una `ELLIPSE` con estrusione
  `(0,0,-1)` il modello conserva centro e asse maggiore nei valori globali dei
  gruppi 10/20 e 11/21, e inverte i parametri dell'arco: inizio = −fine e
  fine = −inizio, riportati nel giro del modello. La regola di PT48 della 0.8,
  punto 7, li specchiava in X: un'ellisse specchiata con `MIRROR` di AutoCAD si
  vedeva dall'altra parte dell'asse Y (`9E` di `dwg-ellissi`: centro
  (−180.4, 58.3) invece di (180.4, 58.3)). Il file riscritto non cambia, perché
  lettura e scrittura restano inverse. Scartata B (tenerle grezze: non si
  vedrebbero più). È una correzione a parte, prima di RT27:
  [PT34](tappe/0.8.3/PT34-ellisse-normale-negativa.md) con RT34, che corregge
  anche i riferimenti di `ellipse/modello-dxf`. Cambiano l'[ADR
  0052](adr/0052-ellisse.md), punto 1, e
  [PT48](tappe/0.8/PT48-ellisse.md), punto 7.

  Gli altri due punti applicano regole già scritte, come dice lo smistamento di
  Codex. Il DXF scritto da un DWG ha i gruppi comuni nell'ordine del gemello
  (ADR 0062, punti 3 e 4), quindi [PT15](tappe/0.8.3/PT15-entita-semplici.md)
  rimette ogni proprietà al posto letto, per ogni DXF; il 62 che accompagna un
  RGB cambiato prende l'indice più vicino (ADR 0024, punti 2 e 4). Scartati un nuovo
  `kCommonOrder` fisso, che cambierebbe l'ordine dei file di altri programmi, e
  un `twin` che non guarda l'ordine. L'ellisse intera che non parte da 0 si
  riscrive con 41 = 0 e 42 = 2π (decisione del 2026-11-15, #679): `twin`
  dichiara `different AA ELLIPSE 41` in `dwg-ellissi`, nelle tre versioni
  ([PT15](tappe/0.8.3/PT15-entita-semplici.md),
  [PT30](tappe/0.8.3/PT30-tempo-e-grezzi.md)).
- **2026-12-27 — DWG, il 70 della tabella `VIEW` (#1226, PT13).** Claude si
  ferma su PT13 della 0.8.3 con tre punti
  ([arresto e smistamento](https://github.com/Matleyx78/tecnigrafo/issues/1226)).
  Il responsabile decide il secondo: quando il numero di `VIEW` nel DWG è
  positivo e la lista è tutta nulla, il gruppo 70 del DXF è quel numero meno
  uno (6, 4 e 2 di `dwg-entita-base` danno 5, 3 e 1); negli altri casi è il
  numero letto. Numero, lista e bit originali restano, quindi `recode` non
  cambia. La regola è verificata senza Tecnigrafo, con LibreDWG 0.15 e i
  gemelli, su tutte le 76 coppie della tappa. Nessuna ha una vista vera: per
  quel caso non c'è una prova. Scartato scrivere il numero dei bit e dichiarare
  la differenza nei riferimenti.

  Gli altri due punti applicano regole già scritte, come dice lo smistamento di
  Codex. Il 62 di un `LAYER` con colore vero e senza indice nei bit è il più
  vicino (ADR 0024, punti 2 e 4), e i casi dichiarano la differenza dal
  gemello; il 63 di un `VPORT` con 421 = 3355443 è 250, come dice la scheda. Il
  70 di `DIMSTYLE` è giusto nei gruppi letti e sbagliato nel DXF scritto fino a
  PT14: RT13 dichiara lo scarto e un secondo giro di RT14 lo toglie. Perché
  torni giusto, e non nasca uno stile `Standard` in più, serve anche
  `$DIMSTYLE`: lo legge PT11, dove stanno i suoi bit, e PT14 dipende anche da
  PT11 (revisione della #1302). Schede
  [PT11](tappe/0.8.3/PT11-intestazione-1.md),
  [PT12](tappe/0.8.3/PT12-intestazione-2.md),
  [PT13](tappe/0.8.3/PT13-tabelle.md), [PT14](tappe/0.8.3/PT14-blocchi.md),
  [PT26](tappe/0.8.3/PT26-finestre-campi.md) e
  [PT30](tappe/0.8.3/PT30-tempo-e-grezzi.md).
- **2026-12-27 — macOS non è più una piattaforma garantita.** Né nella CI né
  altrove: i runner macOS di GitHub rallentano e fermano le catene, e il
  responsabile non ha un Mac. Il job è tolto con la
  [#1323](https://github.com/Matleyx78/tecnigrafo/pull/1323), e il suo controllo
  dal ruleset. Prende il posto della voce del 2026-10-16, «Prova manuale su macOS
  non obbligatoria», che lo teneva fra i sistemi supportati. Scartato macOS solo
  su `main`.

  Il 2026-12-30 il responsabile precisa:

  1. **README:** il programma è per Windows e Linux; su macOS resta una nota
     breve, con i comandi per provarci e senza garanzie.
  2. **Installatori:** quello per macOS (DMG e icona `.icns`) esce dalla
     [0.9](tappe/0.9-stampa-e-distribuzione.md).
  3. **Codice:** quello che c'è resta, e gli agenti non ne scrivono di nuovo. Un
     difetto che si vede solo su macOS non blocca tappe né versioni; le piccole
     correzioni di altri si accettano.
  4. **ADR:** la regola è nell'[ADR 0065](adr/0065-piattaforme-garantite.md), che
     sostituisce in parte gli ADR 0002, 0011, 0028, 0038 e 0043.

  Cambiano anche [ROADMAP.md](ROADMAP.md) ("Chiudere una tappa"),
  [CONTRIBUTING.md](../CONTRIBUTING.md),
  [verifica/sistemi.md](verifica/sistemi.md) e
  [agenti/comandi.md](agenti/comandi.md).
- **2026-12-29 — Merge alla `pronta`, conflitti all'esecutore, revisione senza
  aspettare la CI.** Nel pilota della macchina della catena
  ([ADR 0063](adr/0063-macchina-della-catena.md), #1174) sulla 0.8.3, dal 26
  al 29 dicembre, gli agenti hanno lavorato 45 ore su 199 disponibili: le 41
  pull request arrivate a `pronta` hanno aspettato il merge 155 ore in tutto,
  contro 76 fra l'apertura e `pronta`. Le cause misurate: l'esecuzione «ogni
  ora» del merge automatico è partita sei volte in 34 ore; ogni merge mette in
  conflitto le pull request che aggiungono righe agli stessi elenchi
  (`dwg_types.cpp`, i `CMakeLists.txt`), e nel merge automatico il conflitto
  non lo diceva nessuno (la #1329 è rimasta `pronta` e ferma 21 ore); la
  revisione aspettava ogni volta la CI, 42 minuti di mediana. Il responsabile
  rinuncia a unire lui e legge le pull request dopo il merge, come già
  permette la decisione del 2026-12-12, e decide tre cose.

  1. **Merge alla `pronta`.** L'etichetta `pronta` avvia subito il merge
     automatico di quella pull request, con gli stessi controlli; l'esecuzione
     oraria resta come rete
     ([GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md), A3).
  2. **Conflitti all'esecutore.** Con la macchina accesa, una pull request in
     conflitto con `main` torna da sola al suo esecutore, che unisce `main` nel
     ramo; `pronta` si toglie e torna dopo la CI e un giro di revisione. Al più
     tre volte per pull request, poi `decisione`
     ([catena.md](agenti/catena.md), "Conflitto con `main`").
  3. **Revisione senza aspettare la CI.** La macchina manda in revisione il
     commit appena pubblicato; `pronta` resta legata alla CI verde, e una CI
     rossa si corregge e si rivede nel giro dopo (la chiave `revisione_subito`
     della macchina, in prova-orchestratore).

  Scartati: una coda di merge di GitHub, che un repository personale non ha;
  unire senza aggiornare il ramo con `main`, che sposta su `main` gli errori
  che oggi ferma la CI della pull request. Resta da fare all'apertura delle
  prossime tappe: preparare nella pull request di apertura le righe degli
  elenchi comuni, così i pacchetti non si pestano.
- **2026-12-29 — *Open* di una spline chiusa per punti di passaggio (#1248,
  PT24).** I DXF di AutoCAD ripetono alla fine il primo punto di passaggio di
  una spline chiusa; i DWG letti e le spline disegnate in Tecnigrafo no. PT24
  della 0.8.3 dà la giunzione una volta sola, perché abbia un solo grip, e con
  questo *Open* di `SPLINEDIT` su S6 di `autocad-spline-passaggi` tiene
  quattro punti invece di cinque. La scheda
  [PT15](tappe/0.8.2/PT15-splinedit-core.md) della 0.8.2 chiedeva invece gli
  stessi punti, e la revisione si è fermata al giro 3
  ([verbale](https://github.com/Matleyx78/tecnigrafo/pull/1336#issuecomment-8177505056)).
  Il responsabile
  [decide](https://github.com/Matleyx78/tecnigrafo/issues/1248#issuecomment-8179641230):
  *Open* scarta l'ultimo punto di passaggio **solo se coincide con il primo** e
  conserva gli altri nel loro ordine. Su S6 restano quattro punti e la curva
  finisce in (151.8, 49.7). Vale anche per la proprietà *Closed*. Scartato
  tenere i cinque punti: la curva aperta finirebbe di nuovo in (103.7, 55.4),
  sul primo punto. A spline chiusa la giunzione ha un solo grip, e il DXF di
  `A8` tiene i gruppi 74 e 11 del gemello. Cambia la scheda PT15, nella stessa
  pull request di PT24 (#1336) invece che in una di correzione a parte.
- **2026-12-29 — Il conflitto con `main` non aspetta `pronta`.** Lo stesso
  giorno, con le tre misure del merge alla `pronta` accese: la #1336 è entrata
  in conflitto al merge della #1329 mentre aspettava la sua CI, ed è tornata
  all'esecutore 71 minuti dopo, perché la ripresa partiva solo alla `pronta` e
  il suo merge era in fila dietro quello della #1341, fermo ad aspettare una
  CI. Il responsabile decide due cose.

  1. **Subito.** A ogni esecuzione del comando del merge, all'inizio e dopo
     ogni pull request trattata, una pull request di una catena in conflitto
     con `main` torna al suo esecutore anche senza `pronta`, se aspetta solo la
     sua CI o il merge. Restano dove sono quelle con `decisione`, `ferma` o
     `avvia-da-chat`, le bozze, e quelle su cui la macchina sta lavorando o sta
     per farlo ([catena.md](agenti/catena.md), "Conflitto con `main`").
  2. **`pronta` vale se è l'ultima parola della macchina.** La CI del commit
     in conflitto può finire verde dopo che la ripresa è partita, e portare una
     `pronta` che non copre la soluzione del conflitto. Il merge automatico
     prende una pull request su cui la macchina ha lavorato solo quando
     l'ultimo commento della macchina chiude un lavoro e dà `pronta`;
     altrimenti la lascia, in silenzio. `AAA-UNISCI` del responsabile non
     cambia.

  Scartato: far cercare i conflitti alla macchina, che avrebbe due posti per la
  stessa regola (il conteggio delle tre riprese sta nel comando del merge).
- **2026-12-29 — CI più corta: sanitizer in due job, riferimenti senza i job
  del programma.** Una CI di pull request dura 54 minuti di mediana, e li
  decide un job solo: `Linux (ASan, UBSan)`, 45 minuti di mediana e 70 al
  massimo, con compilazione (7,5), test (16) e verifica (17) uno dopo l'altro.
  Il job che viene dopo, Windows, ne dura 24. La CI limita anche i merge,
  perché ogni pull request si aggiorna con `main` e la riaspetta. Il
  responsabile decide due cose, a tappa aperta.

  1. **Sanitizer in due job.** `Linux (ASan, UBSan)` tiene i test, e
     `Linux (ASan, UBSan, Verifica)` esegue i casi di verifica. Insieme
     eseguono gli stessi test di prima
     ([ADR 0016](adr/0016-sanitizer-in-ci.md), punto 2). Il job nuovo va
     aggiunto ai controlli obbligatori di `main`
     ([MANUTENZIONE.md](MANUTENZIONE.md), 1.2).
  2. **Pull request di soli riferimenti.** Se tocca solo i casi, i manifest
     delle fonti e le liste in attesa, esegue `Verifica`, il formato e gli
     script, e salta gli altri job che compilano: il codice è quello di `main`,
     già provato. Erano 28 delle 75 pull request unite dal 16 dicembre. Su
     `main` dopo il merge e di notte gira tutto, quindi una differenza fra
     Linux e Windows, o un errore di memoria che solo un caso nuovo fa vedere,
     si scopre lì, con la issue «main rosso». Una pull request che cambia solo
     `tests/verifica/in-attesa/` non è di riferimenti ed esegue tutto.

  `Verifica` compila ora anche i test di equivalenza degli strumenti MCP
  ([ADR 0027](adr/0027-server-mcp-di-sviluppo.md), punto 6): `ctest` li
  saltava senza dirlo, e una pull request di soli riferimenti non li avrebbe
  eseguiti in nessun job.
- **2026-12-29 — Linee di lavoro da L1 a L6.** Nelle prime 75 ore della 0.8.3
  con la macchina, i tre posti erano tutti occupati per 3,4 ore e tutti vuoti
  per 36,2: una tappa sola non ha abbastanza issue libere nello stesso momento.
  `LIMITE_CATENE` resta 3, quindi serve più lavoro indipendente. Il
  responsabile decide:

  1. **Sei linee in tutto**, da `L1` a `L6`, per i due repository insieme.
     Possono stare anche tutte in uno solo. Si comincia con tre accese.
  2. **Al più una tappa aperta per linea**, al posto di una tappa alla volta.
     Due linee sono aperte insieme solo se i piani non toccano gli stessi file.
  3. **Una sola issue «Linee»**, in Tecnigrafo: la casella accende o spegne la
     linea, l'ordine delle righe è la precedenza. Una linea spenta non avvia
     niente di nuovo, e le catene già avviate finiscono.
  4. **Etichette `L1`–`L6`** sulle issue, dalla riga «Linea» del piano. Una
     issue senza linea parte dopo tutte le altre.
  5. **Numeri delle tappe.** 0.x e 1.x restano al CAD 2D e agli ambienti, 2.x è
     di tecnimech (il 3D), 3.x di tecnischema; solid-space tiene i suoi, in
     ordine di nascita. Le tappe 2.x e 3.x non pubblicano una versione finché
     il loro modulo non entra nel programma.

  Precisa il punto 6 dell'[ADR 0053](adr/0053-catena-degli-agenti.md) (quali
  issue libere partono, e in che ordine) e le regole delle tappe della
  [ROADMAP](ROADMAP.md). Come funziona:
  [LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md), "Le linee". Le linee di
  solid-space valgono per gli avvii quando la macchina servirà anche quel
  repository.

  Scartati: un file per linea nella macchina, che i workflow di GitHub non
  leggono e che dal telefono non si cambia; una issue per repository, che
  dividerebbe la precedenza in due; un prefisso `[LX]` nel titolo, che gli
  script dei titoli non riconoscono e che andrebbe riscritto a ogni cambio di
  linea.
- **2026-12-29 — Colonne MTEXT collegate dai dati estesi ACAD (RT27,
  #1256).** Nei DXF e nei DWG che AutoCAD 2010 e 2013 scrive, ogni colonna
  salvata come entità `MTEXT` autonoma e collegata alle altre solo dai dati
  estesi `ACAD` è gestita come singola entità. Ogni colonna si vede e si può
  modificare con il proprio testo, punto d'inserimento e larghezza. I dati
  estesi che le collegano si conservano. La regola sulle colonne
  dell'[ADR 0046](adr/0046-stili-di-testo-e-testo-multiriga.md), punto 2,
  vale per i dati di colonna nell'entità: l'`MTEXT` con il gruppo 101 del
  2018 resta non gestito. Nel rapporto di `OPEN` di `dwg-testi-2013`, le
  tre colonne fanno parte delle sei entità `MTEXT` gestite.
  [Decisione del responsabile](https://github.com/Matleyx78/tecnigrafo/issues/1256#issuecomment-8199513219).
- **2026-12-29 — Tracce delle linee: 0.8.6, 2.0 e 3.0.** Con le linee serve
  lavoro pronto su ognuna: oggi solo la L1 ha issue. Il responsabile decide:

  1. **I 18 comandi mancanti diventano la 0.8.6**, sulla linea L3, senza
     aspettare la 0.8.4 e la 0.8.5. Cambia la decisione del 2026-12-26, che la
     lasciava come riserva: quei comandi non dipendono dai blocchi e non toccano
     il DWG. Nella [0.8.5](tappe/0.8.5-blocchi.md) restano blocchi, Tecnifont e
     retini con lati curvi.
  2. **Il 3D e gli schemi possono partire prima della 1.0**, con le schede
     [2.0](tappe/2.0-parte-e-vista-3d.md) e
     [3.0](tappe/3.0-modello-degli-schemi.md). Cambia il principio della traccia
     2.x («nessun lavoro della fase 2 prima della 1.0»). Le condizioni: il CAD 2D
     si compila e si prova senza il modulo nuovo, che resta spento nel programma
     rilasciato.
  3. **La pausa ferma solo la linea che chiude**, non le altre.

  Ne segue una regola, che il responsabile accetta con questa pull request: **le
  versioni si pubblicano in ordine di numero.** La 0.8.6 può finire prima della
  0.8.4 e della 0.8.5: la sua chiusura aspetta, mentre la linea apre la tappa
  dopo. Scartate: pubblicare la 0.8.4 dopo la 0.8.6, perché chi scarica
  prenderebbe per più nuova la versione con meno cose; rinumerare le tappe a ogni
  sorpasso, perché le issue portano il numero nel titolo.
- **2026-12-30 — Decisioni D1–D9 e regola N1 del piano della 0.8.6.** Il
  responsabile accetta le proposte del piano
  ([0.8.6](tappe/0.8.6-comandi-mancanti.md), sezione 5), D1–D8 il 29 dicembre e il
  resto il 30, e l'[ADR 0064](adr/0064-punti-e-rette-illimitate.md):

  1. **D1:** `XLINE` e `RAY` entrano in questa tappa anche nei comandi di modifica,
     come AutoCAD: una retta tagliata diventa `RAY` o `LINE`.
  2. **D2:** `ARRAY` rettangolare e polare con le domande di `-ARRAY`; niente
     *Path* e niente finestra.
  3. **D3:** `REVCLOUD` rettangolare, poligonale e da oggetto; niente mano libera,
     *Calligraphy* e *Modify*.
  4. **D4:** `MATCHPROP` copia le proprietà generali e, fra oggetti dello stesso
     tipo, quelle di testi, quote, retini e polilinee; niente finestra *Settings*.
  5. **D5:** `PAN` chiede due punti; con il mouse resta il tasto centrale.
  6. **D6:** niente comandi trasparenti: durante un comando c'è già la rotella.
  7. **D7:** `LIST` scrive gli stessi dati di AutoCAD.
  8. **D8:** `STRETCH` solo con la finestra a intersezione.
  9. **D9:** le larghezze delle polilinee si disegnano in questa tappa, per tutte le
     polilinee: senza, una ciambella sembrerebbe un cerchio. *Width* di `PLINE`
     resta dopo la 1.0 (2026-10-28).
  10. **N1:** la retta portante, in
      [REGOLE-NUMERICHE.md](REGOLE-NUMERICHE.md), sezione 1, punto 9.

  Il resto dei comportamenti si registra in AutoCAD prima dell'apertura
  ([dxf-di-prova.md](tappe/0.8.6/dxf-di-prova.md)).
- **2026-12-30 — Decisioni D10–D12 del piano della 0.8.6.** Prese in chat dopo gli
  otto disegni di AutoCAD, dove copiarlo non bastava o non si poteva
  ([dxf-di-prova.md](tappe/0.8.6/dxf-di-prova.md)):

  1. **D10:** `STRETCH` stira il contorno di tutti i retini scelti con la finestra.
     In AutoCAD un retino non associativo resta fermo; i nostri nascono tutti non
     associativi e resterebbero sempre indietro. Scartata: seguire l'associatività
     scritta nel file.
  2. **D11:** con dentro la finestra il solo testo di una quota, `STRETCH` sposta
     solo il testo, come il suo grip. In AutoCAD la linea di quota lo segue.
     Scartata: farlo anche noi, perché è geometria nuova, la posizione del testo fra
     le linee d'estensione non è registrata, e il grip farebbe altro.
  3. **D12:** `REVCLOUD` *Rectangular* e *Polygonal* si dividono con la regola
     registrata per *Object*. Scartate: corde uguali per lato, con gli spigoli
     conservati (la scheda di prima); aspettare la prova a mano, perché la console
     di AutoCAD non ha le due opzioni. Lo stesso giorno la prova a mano la conferma
     per AutoCAD con `REVCLOUDARCVARIANCE` a 0; di fabbrica vale 1 e gli archi sono
     irregolari: noi li facciamo sempre regolari, differenza dichiarata.
- **2026-12-30 — I posti della macchina in comune con solid-space.** La
  macchina è una sola, e i posti (`LIMITE_CATENE`) valgono per i due repository
  insieme. Li assegna **un solo *Liberati*, quello di Tecnigrafo**: conta le
  catene aperte di tutti e due e dà i posti alle issue libere di tutti e due
  nell'ordine delle linee; a parità, prima Tecnigrafo. In solid-space nessuna
  issue parte da sola per la prima volta: un merge di là fa partire *Liberati*
  di qui. Se solid-space non si legge, non parte niente.

  Lo accende la variabile `LIBERATI_ANCHE`, dopo `MOTORE_CATENA` di
  solid-space; finché manca non cambia nulla. Completa la voce del 2026-12-29,
  «Linee di lavoro da L1 a L6». Come funziona:
  [agenti/catena.md](agenti/catena.md), "I posti in comune".

  Scartati: un *Liberati* per repository che conta anche le catene dell'altro,
  perché due giri insieme prenderebbero lo stesso posto e la precedenza fra le
  linee andrebbe calcolata due volte; allargare `RELAY_PAT` a solid-space al
  posto di un token suo, perché lo usano anche gli agenti, che lì non scrivono.
- **2026-12-31 — `POINT`, `XLINE` e `RAY` con normale −Z: come la `LINE` (#1353).** La
  revisione del piano della 0.8.6 trova l'ADR 0064 e la scheda PT13 in contrasto: il
  primo lasciava non gestita ogni normale diversa da `(0,0,1)`, la seconda accettava
  anche `(0,0,−1)`. Il responsabile decide (D13 del piano): un `POINT` con la normale
  `(0,0,−1)` si gestisce come fa già la `LINE`, con le sue coordinate globali e
  l'estrusione conservata, e lo stesso vale per le altre entità planari della tappa. Il
  gruppo 50 del punto si verifica su un DXF di AutoCAD, perché quelli pubblicati non hanno
  un `POINT` con quella normale. Scartata: tenerlo non gestito, perché resterebbe
  invisibile e non si potrebbe scegliere.

  Il responsabile autorizza la correzione dell'[ADR
  0064](adr/0064-punti-e-rette-illimitate.md), punto 1, accettato ma non ancora attuato
  da nessun codice (GOVERNANCE.md). Cambia anche
  [PT13](tappe/0.8.6/PT13-lettura-scrittura.md) con le sue prove. Le altre
  due decisioni della revisione, `REVCLOUD` su un contorno che si incrocia e la rotazione
  del blocco allineato su un vertice, sono nella voce dopo.
- **2026-12-31 — Decisioni dopo le prove in AutoCAD della 0.8.6 (#1353).** Le prove sono
  il disegno `autocad-086-integrazioni` (dxf-test-file, PR 50) e due prove a mano con
  l'interfaccia ([dxf-di-prova.md](tappe/0.8.6/dxf-di-prova.md)). Il responsabile decide:

  1. **D14, `REVCLOUD` su un contorno che si incrocia:** si converte come AutoCAD, con un
     segno solo del bulge per tutto il giro. È quello dell'area del contorno; se è zero,
     quello dell'area dei vertici della nuvola; se è zero anche quella, positivo, come
     differenza dichiarata. Scartata: la seconda area da sola, perché con due archi è
     sempre zero. La regola dà il bulge del DXF in X1–X4 e in C1–C6.
  2. **D15, blocco allineato su un vertice** con `DIVIDE` e `MEASURE`: la direzione del
     tratto che comincia lì, nel verso della polilinea, anche misurando dalla fine;
     sull'ultimo vertice di una curva aperta, quella dell'ultimo tratto.
  3. **`ARRAY` oltre il limite:** il messaggio di AutoCAD con l'interfaccia (`Request
     rejected.` e il numero degli oggetti), dopo il numero delle colonne e prima delle
     distanze. Il numero conta le copie senza l'originale. Sostituisce il messaggio
     scritto da noi.
  4. **Polilinee larghe:** i bordi si prolungano se `1 / sin(angolo / 2) ≤ 4`, da circa
     28,955° in su; sotto, e con larghezze diverse nel vertice, taglio dritto. Con un tipo
     di linea tratteggiato gli angoli non si prolungano e il motivo ricomincia a ogni
     segmento. PT21 non aspetta più la schermata.
  5. **`MATCHPROP` e i layer bloccati:** l'eccezione si scrive anche nell'[ADR
     0032](adr/0032-richieste-di-oggetti-e-sequenze-degli-script.md), con una riga
     **Precisazione:**, come nell'ADR 0031. Per gli altri comandi l'ADR non cambia.
  6. **Due prove arrivano dopo** e non bloccano l'apertura: il `POINT` con normale −Z è
     una condizione di RT13, la schermata di `PDMODE` 4 di PT22.

  Le regole numeriche sono in [REGOLE-NUMERICHE.md](REGOLE-NUMERICHE.md): sezione 1,
  punto 10; sezione 2, punto 10; sezione 3, punto 12.
- **2026-12-31 — L'angolo di un `POINT` è la rotazione della figura nel disegno (#1353).**
  Le ultime due prove della 0.8.6 sono il disegno `autocad-punto-normale` (dxf-test-file, PR
  51) e la schermata di `autocad-punti` con `PDMODE` 4. Il gruppo 50 è l'opposto dell'angolo
  dell'asse X dell'UCS, misurato nel sistema dell'oggetto: la figura è quindi girata di
  `−g50` con la normale +Z e di `+g50` con la normale −Z.

  Il responsabile decide: `Point::angle` contiene **la rotazione della figura nel disegno**,
  non il valore del file. La conversione la fa solo `io`, in lettura e in scrittura, e il
  gruppo 50 riscritto è uguale a quello letto. Così le modifiche e il disegno non devono
  conoscere la normale. Lo specchio segue il trattino che si vede: `2φ + 180° − r`, come un
  `INSERT`; specchiare l'asse X darebbe il trattino opposto.

  Cambiano l'[ADR 0064](adr/0064-punti-e-rette-illimitate.md), punti 1 e 2, e le schede
  [PT3](tappe/0.8.6/PT3-tipi-core.md), [PT13](tappe/0.8.6/PT13-lettura-scrittura.md), PT14 e
  [PT22](tappe/0.8.6/PT22-disegno-punti-rette.md). Con queste prove RT13 e PT22 non hanno
  più condizioni: chiude il punto 6 della voce qui sopra.
- **2026-12-31 — Piano della 0.8.4, DWG in scrittura (#1075).** Le decisioni D1–D9 della
  #1075 restano. Prima del piano ci sono stati due giri di sonde in AutoCAD 2021
  (dwg-analisi, pull request 18 e 19; dxf-test-file, 54 e 55). Il responsabile decide:

  1. **I DXF che AutoCAD scarta si correggono fuori tappa, subito**
     ([F14](https://github.com/Matleyx78/tecnigrafo/issues/1401)), in **ogni** DXF e
     `.cadx` che si salva e non solo nei disegni nuovi: basta riaprire e risalvare un
     disegno vecchio. L'ADR 0018, punto 6, ammette quei soli gruppi. Scartato: correggere
     solo ciò che si crea da ora, perché i `.cadx` già fatti resterebbero illeggibili per
     AutoCAD.
  2. **L'[ADR 0062](adr/0062-dwg-lettura-e-scrittura.md) è accettato**, corretto con il
     codice della 0.8.3 e le sonde. La correzione che pesa: per scrivere un oggetto
     modificato, nuovo o venuto da un DXF serve un quarto adattatore, dai gruppi DXF ai
     campi del DWG. È il grosso della tappa, e si prova in CI senza AutoCAD.
  3. **`POINT`, `XLINE` e `RAY` li scrive la 0.8.4**, con le entità semplici e senza
     aspettare la 0.8.6: la scrittura parte dai gruppi DXF, che sono gli stessi prima e
     dopo che i tre tipi diventano entità. Il controllo con i comandi nuovi lo aggiunge la
     tappa che si chiude per seconda.
  4. **Un vincolo di AutoCAD che punta a una linea cancellata resta com'è** (D2): il file
     si apre, e `AUDIT` trova un errore che ripara. Azzerare il riferimento non cambia
     niente (sonda). Il criterio di chiusura ammette quell'errore, dichiarato nel sigillo.
     Decodificare i vincoli è nella lista dei completamenti.
  5. **Un DWG nato da zero ha tutto ciò che AutoCAD mette in ogni disegno**, con i valori
     di `dwg-vuoto`; si aggiunge solo quello che manca. Scartato il minimo trovato a
     tentativi: più sedute, e un'altra versione di AutoCAD potrebbe volere altro. Il DXF
     dei disegni nuovi resta piccolo: lì al resto pensa AutoCAD.
  6. **Lo scrittore del contenitore viene da ACadSharp v3.8.67**, che lo ha corretto; il
     resto resta a v3.8.59.
  7. **Metodo, solo per questa tappa:** due pacchetti di riferimenti per le nove famiglie
     di tipi, al posto di nove (eccezione all'[ADR
     0011](adr/0011-modalita-di-controllo.md), punto 7), perché la risposta giusta è sempre
     `same`; e nessun pacchetto di revisione delle interfacce, che si controllano nella
     revisione del piano.
  8. **Uno stile di tabella con i dati rovinati non ferma il salvataggio in DWG** (dalla
     revisione del piano, #1402). Se il `CELLSTYLEMAP` di una `TABLESTYLE` c'è ma non si
     legge per intero, lo stile si scrive dai codici vecchi, che ne sono la forma ridotta,
     e la domanda delle perdite lo dice prima, con il nome. Scartato: fermare il
     salvataggio, perché l'utente non può riparare un dato che non vede.

  Sono scelte del piano, senza una decisione a parte: la domanda sulla perdita ha
  `[Save/Cancel]` e non `[Yes/No]`, così il canale MCP e la finestra, che riconoscono la
  sostituzione di un file da *Yes*, non la accettano da soli; la firma nei DWG non ha il
  numero di versione del programma, che cambierebbe il sigillo a ogni rilascio. Il piano è
  in [0.8.4](tappe/0.8.4-dwg-scrittura.md).
- **2026-12-31 — Il modello degli schemi (tappa 3.0, ADR 0066).** Le decisioni del
  2026-11-17 su tecnischema stavano solo nella
  [#868](https://github.com/Matleyx78/tecnigrafo/issues/868) e nella
  [#634](https://github.com/Matleyx78/tecnigrafo/issues/634): un ambiente solo per schemi
  elettrici, pneumatici e idraulici, con i domini come dati; la sigla IEC 81346 come
  chiave comune; le norme e i progetti finiti come riferimento; impegno solo sulla
  semantica, con simulazione e diagnosi come porte aperte; i documenti di lavoro veri
  restano privati. Preparando l'[ADR 0066](adr/0066-modello-degli-schemi.md) il
  responsabile decide:

  1. **D1, elettrovalvola:** il componente è la valvola (`1V1`), e le bobine (`-Y1`) sono
     sue parti con sigla propria.
  2. **D2, sigle:** si leggono tre forme, IEC 81346, ISO 1219-2:1995 e ISO 1219-2:2012;
     l'impianto vale come `=`, e il fluido si prende dal simbolo. Ciò che manca lo dà il
     foglio. Corregge una prima scelta, dopo due ricerche sulle norme.
  3. **D3, dominio di una porta:** lo dichiara il simbolo, con `TG_DOMAIN`.
  4. **D4, filo:** lo dice il layer.
  5. **D5, collegamenti:** la T collega sempre, l'incrocio solo con il punto. Per la stessa
     sigla su più simboli contano i morsetti, con un elenco di tipi ripetibili.
  6. **D6, foglio:** un cartiglio intelligente nello spazio modello. Le cornici di
     posizione sono polilinee chiuse con un'etichetta.
  7. **D7, potenziali e numeri di filo:** etichette con un pin appoggiate sul filo.
  8. **D8, modulo:** `schematic`, che dipende solo da `core`, con l'opzione
     `TG_BUILD_SCHEMATIC` spenta per difetto. Le domande al modello si agganciano a
     `script` da fuori.
  9. **D9, quasi collegati:** l'avviso vale anche per una T che non arriva, o che passa di
     poco, sul corpo di un altro filo.
  10. **D10, terre:** i simboli di terra non hanno un potenziale proprio; dove serve si
      mette l'etichetta `PE`. Lo `0V` collegato a terra non è un errore.

  Dalla revisione del piano (#1400), lo stesso giorno:

  11. **D11, contatto con due bobine uguali:** non si lega a nessuna, con un avviso solo
      che le nomina tutte. Il modello non sceglie al posto di chi disegna.
  12. **D12, numero di colonne non valido:** 10 colonne e un avviso; il foglio resta.
      Scartarlo cambierebbe le sigle di tutti i suoi simboli.
  13. **D13, etichetta su un incrocio senza punto:** non vale per nessuno dei due fili,
      con un avviso.

  Le alternative scartate sono nell'ADR.
- **2026-12-31 — tecnimech: percorso, decisioni e prove.** In una chat di idee il
  responsabile decide come si arriva al 3D. Le schede
  [2.0](tappe/2.0-parte-e-vista-3d.md) e [2.x](tappe/2.x-modellatore-3d.md) si
  riscrivono.

  1. **Primo traguardo:** una fetta sottile ma completa (profilo, estrusione, vista,
     scelta di una faccia, salva e riapri), con il risolutore dei vincoli in parallelo.
     Scartate: prima file e vista, perché non si creerebbe niente e il formato andrebbe
     rifatto; prima vincoli e poi solidi, perché i problemi di OCCT e dei nomi si
     scoprirebbero tardi.
  2. **Ordine:** 2.0 fetta sottile, 2.1 schizzi vincolati, 2.2 lavorare il pezzo, 2.3
     finiture, 2.4 tavole della parte in parallelo alla 2.5 assiemi, 2.6 tavole
     d'assieme e prova finale.
  3. **Nomi stabili:** il nome di una faccia dice la lavorazione, l'entità dello schizzo
     e il ruolo. **Fatta una lavorazione, il kernel sa quale porzione di una faccia divisa
     è quella scelta:** la riconosce dalle pareti che tocca solo lei, cioè dalle linee
     dello schizzo, e se la parete è la stessa dal lato. Gli spigoli si riconoscono dalle
     due facce, da quelle ai loro estremi e, se non basta, dal lato. Il lato si legge nel
     sistema di riferimento dello schizzo, non nelle coordinate della parte. I nomi sono di
     solid-space: dove OCCT non li dà, li ricava lui. Una faccia persa si segnala. L'utente
     sceglie solo se la porzione scelta si è a sua volta divisa. Scartati: numero
     d'ordine, codice opaco, sola somiglianza geometrica; numero e posizione delle
     porzioni come prova, perché due porzioni uguali possono scambiarsi di posto.
     Per estrudere, le polilinee di uno schizzo diventano linee e archi, perché ogni lato
     abbia il suo handle: solo dopo una conferma, con l'avviso se si perdono larghezze, e
     in un passo che si annulla.
  4. **Albero delle lavorazioni:** in solid-space, come lista ordinata di soli dati. Lo
     schizzo e i suoi vincoli restano in Tecnigrafo: l'albero dà il piano e chiede le
     curve. Nella 2.0 si fissa solo questo giro; origine, orientamento e bordi di una
     faccia si decidono con la 2.2. Scartati: l'interfaccia completa da subito, perché
     deciderebbe cose mai provate, e il solo piano fisso, perché il giro andrebbe
     rovesciato dopo, nei due repository. Un errore segna la lavorazione e non ferma
     quelle che non ne dipendono. Misure con nome da subito, formule dopo la 2.2; un
     solido per parte, per ora: un contorno esterno con eventuali fori, e ciò che darebbe
     più solidi si rifiuta. Una parte in errore si salva e si riapre; l'ultima forma
     riuscita resta in vista, grigia e segnata come non aggiornata, e non si salva.
  5. **File `.t3dpt`:** la verità è la ricetta; la forma è una copia facoltativa. Ogni
     schizzo è un DXF completo. Il file porta volume, area, baricentro e ingombro del
     risultato, e nome, area e baricentro di ogni faccia; all'apertura il programma avvisa
     se non tornano. Nessuna promessa di compatibilità fino alla 2.3. Estensioni `.t3dpt`,
     `.t3das` e `.t3ddw`: una ricerca sul web del 2026-12-31 non ha trovato programmi che
     le usano; `.t3d` è di Unreal Engine.
  6. **Backend grafico:** QRhi di Qt per il 3D e per la 1.0, se nella prova gira sui PC
     Windows e Debian del responsabile, compila senza avvisi e tiene 30 fotogrammi al
     secondo con un milione di segmenti, anche durante zoom e spostamento; altrimenti
     OpenGL. Camera, scena e scelta stanno in codice senza Qt.
  7. **Unità e tolleranze:** kernel sempre in millimetri; l'unità si sceglie alla
     creazione della parte. Misure garantite da 0,01 mm a 10 m. Gli estremi che per il 2D
     coincidono diventano un punto solo; un risultato con tolleranza oltre 0,001 mm si
     segnala; mai misure dalla mesh. In 3D i risultati sono equivalenti fra i sistemi,
     non uguali bit per bit.
  8. **La 2.2 ha una porta:** prima uno schizzo su una faccia e un taglio, che dopo una
     modifica si ricostruisce o dice che cosa ha perso; solo dopo il resto. STEP in uscita
     e sezione della vista non aspettano la porta. Tolta una lavorazione a metà albero, chi
     usava le sue facce perde il riferimento, e le altre possono non riuscire più per la
     loro geometria: sono due errori diversi, e il programma li distingue. Uno schizzo serve più lavorazioni come
     in Inventor: con la stessa misura è una lavorazione sola su più contorni; con misure o
     lavorazioni diverse si usa «Condividi schizzo».
  9. **Punto d'arrivo:** parti lavorate e tornite, assiemi di decine di pezzi, tavole,
     STEP. Fuori lamiera, superfici libere, simulazione e assiemi da migliaia di pezzi.

  Prove preliminari dello stesso giorno, con OCCT 8.0.2 solo su Linux: 33 minuti di
  compilazione con 2 core e 121 MB di librerie; nomi stabili con riferimenti tenuti in
  memoria; il controllo di validità di OCCT accetta solidi sbagliati, quindi ogni caso
  confronta anche conteggi, volume con il segno, area e punti. Restano da provare, in
  quest'ordine, OCCT su Windows, un riferimento scritto da un'esecuzione e letto da
  un'altra, QRhi, il confronto con AutoCAD e libslvs.
- **2026-12-31 — File in comune fra due linee.** Cambia il punto 2 di «Linee di lavoro da
  L1 a L6» (2026-12-29), che ammetteva due linee aperte insieme solo se i piani non
  toccavano gli stessi file. Ora possono toccarli, purché il piano della tappa che si
  apre per seconda li elenchi e leghi i pacchetti con «Dipende da»: due pacchetti non
  modificano mai lo stesso file nello stesso momento. Nei documenti dove si aggiungono
  solo righe basta aggiornare il ramo. È la regola che vale già dentro una tappa, e ciò
  che fa il piano della [0.8.4](tappe/0.8.4-dwg-scrittura.md), sezione 6, con la 0.8.6 e
  la 3.0. Fa eccezione oggi `script/tool/main.cpp`, che i due piani lasciavano senza
  dipendenza: la regola si applica all'apertura della
  [3.0](tappe/3.0-modello-degli-schemi.md), e fra 3.0-PT4 e 0.8.4-PT18 (#1429) passa
  prima chi è già in lavoro. Scartata: la regola com'era, perché presa alla lettera
  fermerebbe linee già aperte.
- **2026-12-31 — Quando si libera la linea di una tappa gemella.** La regola resta
  quella della [ROADMAP](ROADMAP.md): una linea apre la tappa dopo quando la precedente è
  chiusa, e può farlo prima se la chiusura aspetta solo il suo turno nell'ordine dei
  numeri (2026-12-29). A questa eccezione se ne aggiunge una, per una tappa di
  solid-space aperta in anticipo, che ha finito il suo lavoro e aspetta solo la tappa di
  Tecnigrafo: la sua linea può aprire la tappa dopo se i suoi pacchetti sono tutti uniti
  con la CI verde, se mancano solo le verifiche in Tecnigrafo, le prove manuali e il
  rilascio, e se il responsabile lo scrive nella issue «Linee». Gli errori della tappa in
  attesa passano davanti al lavoro nuovo, che resta dietro un'opzione spenta in Tecnigrafo.
  Serve alla L2: la 0.5 di solid-space si chiude con la 0.8.5, e il risolutore dei vincoli
  aspetterebbe due tappe di Tecnigrafo. **Prima serve un ADR di solid-space:** oggi il suo
  ADR 0007, punto 12, ammette una sola tappa aperta per progetto. Senza, non partono né i
  vincoli sulla L2 né la 0.6 sulla L4 con la 0.5 ancora aperta.
  Scartata: la sola chiusura effettiva, perché farebbe slittare la 2.1 senza un motivo
  tecnico.
- **2026-12-31 — I DXF che AutoCAD apre e i retini che si riaprono (#1401).** Le sonde
  della 0.8.4 in AutoCAD 2021 (dwg-analisi, `risultati/autocad-sonde-0.8.4-2/esiti.md`,
  parti A e C) mostrano due difetti delle tappe chiuse: AutoCAD scarta ogni DXF nato in
  Tecnigrafo (`ErrorStatus=53`), e i retini creati in Tecnigrafo, salvati e riaperti,
  tornano non gestiti. Il responsabile decide di correggerli subito, fuori tappa
  ([F14](tappe/fuori-tappa/F14-dxf-che-autocad-apre.md)):

  1. **In scrittura**, in tutte le versioni e nei `.cadx`, si aggiungono i gruppi che
     mancano: `390 0` in ogni `LAYER`, la classe `AcDbDimStyleTable` nell'intestazione
     della tabella `DIMSTYLE`, la normale, il 71 e i 97 negli `HATCH` gestiti. Quello che
     c'è resta com'è. Il 390 è sempre `0`: l'handle di un oggetto che il disegno non ha dà
     errori di `AUDIT`.
  2. **In lettura** un `HATCH` senza il 71 o senza un 97 si legge come se fossero `0`: i
     file già fatti mostrano di nuovo i loro retini.
  3. **`roundtrip`** non conta come differenza quei gruppi, con quei valori e in quelle
     posizioni: l'[ADR 0018](adr/0018-conservazione-dati-non-gestiti.md), punto 6, ha una
     riga **Precisazione:**.
  4. `$LWDEFAULT` resta: AutoCAD la ignora con un avviso e a Tecnigrafo serve.

  Dalla prima prova in AutoCAD 2021 (commit `a143ca3`, non superata), lo stesso giorno:

  5. **Il 47 dei retini.** Un `HATCH` gestito con almeno un contorno nato da un punto
     interno (bit 4 del 92) riceve `47` = `1.0` subito prima del 98, se manca: senza,
     AutoCAD scarta il disegno. Con soli contorni da oggetti non si aggiunge. Un 47 letto
     resta com'è; due, o uno fuori posto, lasciano l'entità non gestita.
  6. **Il 280 delle quote.** Il gruppo 280 della sottoclasse `AcDbDimension` di una
     `DIMENSION` gestita si scrive solo dalla versione 2010 in su: nei DXF 2000, 2004 e
     2007 AutoCAD scarta il disegno. Vale anche per il 280 letto.
  7. **`roundtrip`** accetta anche queste due differenze, solo con quel valore e in quella
     posizione.

  Prima del merge il responsabile ripete la prova in AutoCAD sui DXF scritti dal ramo.
- **2027-01-01 — Una pull request fuori catena non occupa un posto (#1444).** *Liberati*
  contava come catena aperta ogni pull request senza `pronta`. Nella notte fra il 31/12 e
  l'1/1 la #1438, di soli documenti e senza issue, ha tenuto un posto su tre fino al
  mattino. Il responsabile decide: una pull request aperta senza `pronta` occupa un posto
  **solo se nomina almeno una issue aperta dello stesso repository con un'etichetta degli
  agenti della catena** (`agente:claude`, `agente:codex`), con `Closes #N` o con la riga
  `Avvia dopo il merge: #N`. La regola è la stessa per Tecnigrafo e per i repository di
  `LIBERATI_ANCHE`.

  Non cambiano il limite, la precedenza fra le linee e il merge automatico. Occupano un
  posto come prima le issue con `AA-Presa in carico` senza pull request, i lavori già
  mandati alla macchina e le pull request di catena con `ferma`, `decisione` o
  `avvia-da-chat`. Precisa la voce del 2026-11-28, «Catena 7», e quella del 2026-12-30, «I
  posti della macchina in comune con solid-space». Come funziona:
  [agenti/catena.md](agenti/catena.md), "Dopo il merge".

  Nella stessa pull request, fuori dal tema delle catene: l'[ADR 0028 di
  solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/adr/0028-linee.md),
  «Una tappa aperta per linea», è accettato, e si aggiornano i documenti che lo davano per
  mancante o non lo citavano: [LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md),
  [ROADMAP.md](ROADMAP.md) e le schede [2.0](tappe/2.0-parte-e-vista-3d.md) e
  [2.x](tappe/2.x-modellatore-3d.md).
- **2027-01-01 — Il bordo interno degli archi con larghezza si ferma al centro
  (#1364).** Il responsabile prova in AutoCAD un semicerchio da `(2,0)` a `(-2,0)`
  per `(0,2)` di larghezza 6. Si riempie il mezzo disco superiore di raggio 5 e
  sotto il centro il disegno resta vuoto. Sceglie quindi il raggio interno
  `max(0, r − w/2)` in ogni punto, anche quando `w` varia lungo l'arco. Con
  `w/2 = r` il bordo interno è già il centro. [Decisione e prova del responsabile](https://github.com/Matleyx78/tecnigrafo/issues/1364#issuecomment-8280250600) ·
  [PT21](tappe/0.8.6/PT21-larghezze.md).

  Lo [smistamento di PT1](https://github.com/Matleyx78/tecnigrafo/issues/1364#issuecomment-8279751603)
  applica le regole e le prove già registrate. In [PT3](tappe/0.8.6/PT3-tipi-core.md)
  la precisione degli incontri vale sulla portante N1. In [PT5](tappe/0.8.6/PT5-misure.md)
  `AREA` somma i lobi anche per le spline con la corda, conservando identità e
  ordine dei tagli. In [PT7](tappe/0.8.6/PT7-zoom-pan-regen.md) l'ingombro di
  area zero si inquadra, mentre una finestra di area zero lascia la vista com'è.
  In [PT8](tappe/0.8.6/PT8-stretch.md) l'affinità porta la normale alla vecchia
  corda sulla normale alla nuova. In [PT17](tappe/0.8.6/PT17-divide-measure.md)
  `MEASURE` ordina le progressive percorse e la tangente sul vertice salta i
  segmenti puntiformi.
- **2027-01-01 — Ogni salvataggio resta nella versione letta (#1443).** Un DXF di
  AutoCAD dalla 2000 alla 2013 salvato con `SAVEAS`, o messo in un `.cadx`, diventava
  2018, ma nel file restavano dati della versione vecchia (`$ACADMAINTVER` con il 70
  invece del 90, `$XCLIPFRAME`, le classi, i `VISUALSTYLE`) e AutoCAD 2021 lo scartava.
  Il responsabile decide, fuori tappa
  ([F15](tappe/fuori-tappa/F15-salvare-nella-versione-letta.md)):

  1. `SAVE`, `QSAVE` e `SAVEAS` in DXF scrivono nella versione letta, anche con un altro
     nome. Cambia la scelta del 2026-10-22, «Piano della tappa 0.5».
  2. Il `drawing.dxf` di un `.cadx` resta nella versione letta, dalla 2000 alla 2018, con
     la sua codifica; le altre versioni si rifiutano come prima.
  3. Un disegno nuovo resta 2018.
  4. Vale anche per un disegno letto da un DWG: un DWG 2010 dà un DXF o un `.cadx` 2010.
  5. `format` nel manifest resta 1: Tecnigrafo 0.8.3 rifiuta un `.cadx` che non è 2018, ed
     è accettato.
  6. I `.cadx` già convertiti male non si riparano: si riparte dal DXF originale.
  7. Le code page non gestite restano fuori (decisione dopo il giro 3 della revisione). Un
     disegno 2000 o 2004 con una code page diversa da `ANSI_1250`, `ANSI_1251` e
     `ANSI_1252` si salva solo con `QSAVE` sul suo file: `SAVEAS`, `SAVE` in un altro file e
     il `.cadx` danno `cannot safely convert code page …` e non scrivono niente. Scartato:
     tenere i byte del file accanto al testo, perché tocca il modello e non basta per un
     testo cambiato.

  Rimandati: il supporto delle altre code page, e la lunghezza dei gruppi 3 e 1 di un
  `MTEXT` quando i caratteri diventano `\U+XXXX`, che poteva già superare il limite.
  Nel D9 della 0.8.4 «DXF 2018» diventa «DXF»: versione letta, 2018 per un disegno nuovo.
  Gli ADR [0006](adr/0006-modello-dati-dwg-e-formato-cadx.md) e
  [0017](adr/0017-modulo-io-e-dxf.md) hanno una riga **Precisazione:**. Scartata la
  conversione completa a 2018: ha molti punti da sistemare per ogni versione di partenza.
  Prima del merge il responsabile prova in AutoCAD i file scritti dal ramo.
- **2027-01-01 — Il colore corrente RGB si salva come indice nei DXF
  (#1482).** AutoCAD 2021 scrive solo il gruppo 62 in `$CECOLOR` e scarta con
  «Error 372 in drawing header» i disegni di Tecnigrafo che vi aggiungevano il
  gruppo 420. Il responsabile decide di scrivere solo il 62 in ogni versione
  DXF e nel `drawing.dxf` dei `.cadx`, con l'indice ACI più vicino per un
  RGB. Si continua a leggere il 420 dei file precedenti. Il colore corrente
  resta RGB nella sessione, le entità RGB conservano il loro 420 e la
  scrittura DWG segue le sue regole. [Scheda F17](tappe/fuori-tappa/F17-colore-corrente-rgb.md) ·
  [ADR 0023, punto 3](adr/0023-layer-e-proprieta.md#3-valori-correnti) ·
  [Manuale di COLOR](manuale/comandi.md#colore-color).
- **2027-01-01 — Forma semplice con avviso per i testi in DWG 2010 e 2013
  (#1411).** Il responsabile sceglie la forma A per il salvataggio da DXF,
  `.cadx` o DWG 2018. Ogni `MTEXT` a colonne si salva come un solo testo
  senza colonne, con il valore intero, lo stesso punto, la stessa altezza
  e la larghezza totale. Ogni `ATTRIB` o `ATTDEF` su più righe si salva su
  una riga, con lo stesso nome, posizione, altezza e allineamento, usando
  il testo semplice e unendo i paragrafi con uno spazio.

  `saveLosses` li conta per tipo in `basicTexts`. L'avviso li elenca dopo
  gli stili di tabella e li sottopone alla scelta `[Save/Cancel]`.
  `losses` li elenca come `basic <TIPO> <n>` dopo le voci `basic TABLESTYLE`.
  `roundtrip` riporta le stesse perdite ed esclude dal confronto i testi
  ridotti e gli `INSERT` che possiedono un `ATTRIB` ridotto, con tutti i loro
  `ATTRIB`, compresi quelli su una riga. RT24 riparte al merge della
  correzione e prova anche la riapertura di un file salvato con `SAVEAS` per
  controllare i testi di `B7` ed `E1`.
  [Decisione del responsabile](https://github.com/Matleyx78/tecnigrafo/issues/1411#issuecomment-8285060040) ·
  [PT24](tappe/0.8.4/PT24-da-dxf-a-dwg.md) ·
  [ADR 0062, punto 10](adr/0062-dwg-lettura-e-scrittura.md#10-riferimenti-e-grezzi).
- **2027-01-01 — Limite di tempo di `app_widgets` senza sanitizer (#1488).** Sulla
  VM della catena, con tre lavori insieme, `app_widgets` supera i 120 s: nella #1412
  è scaduto 21 volte su 21, nel caso migliore dopo 349 test su 398, e il pacchetto
  non ha potuto aprire la pull request. Nella CI dura 27 s su Linux e 53 s su
  Windows. Il responsabile decide, in chat, di applicare la regola già scritta nel
  commento (tre volte la durata, arrotondata ai 30 s) alla durata stimata sulla VM,
  circa 137 s: **420 s** nelle build senza sanitizer. Restano 360 s con i sanitizer
  e 120 s per `app_gallery`. Cambia il valore della voce del 2026-12-03, «Limite di
  tempo di `app_widgets` con i sanitizer».
- **2027-01-02 — Avviso per la soppressione di righe negli stili di tabella
  salvati in DWG (#1411).** Il responsabile sceglie di riusare l'avviso
  sugli stili in forma ridotta. Da DXF o `.cadx` a DWG 2010, 2013 o 2018,
  i gruppi 280 e 281 di `AcDbTableStyle` si perdono. Se almeno uno vale
  1, `saveLosses` registra una sola volta il nome dello stile in
  `basicTableStyles`, anche con `CELLSTYLEMAP` leggibile o assente.
  La mappa leggibile fornisce ancora gli stili di cella. Con mappa
  assente o illeggibile si usano i vecchi codici come in PT16.

  Per i due DXF senza titolo e senza intestazione, l'avviso è
  `1 table style will be saved in its basic form: PROVA.` prima di
  `[Save/Cancel]`. `losses` risponde `basic TABLESTYLE "PROVA"` e
  `roundtrip` risponde `identical; lost basic TABLESTYLE "PROVA"`.
  Per il DXF base, `losses` risponde `none`. RT24 riparte al merge della
  correzione.
  [Decisione del responsabile](https://github.com/Matleyx78/tecnigrafo/issues/1411#issuecomment-8296979251) ·
  [PT24](tappe/0.8.4/PT24-da-dxf-a-dwg.md).
- **2027-01-02 — Mai sbagliare in silenzio, e domandare il meno possibile: nomi e riferimenti
  del 3D.** Il responsabile prova in Inventor 2021 che cosa succede a un raccordo e a un
  ispessimento quando cambia la cava che taglia in due lo spigolo o la faccia scelti. Se il
  pezzo scelto sparisce, Inventor passa all'altro; se la cava esce dal pezzo, si allarga a
  tutto lo spigolo. In nessuno dei due casi lo dice, e il pezzo è sbagliato. Dà errore solo
  se manca una delle facce. Il responsabile decide che Tecnigrafo non lo segue:

  1. **Il riferimento dice se si è scelto l'intero o un pezzo.** Chi ha scelto uno spigolo
     intero che poi viene tagliato ha scelto tutti i suoi pezzi. Chi ha scelto un pezzo ha
     scelto quello, con ciò che lo distingueva dai vicini. Vale ciò che si vedeva, da un estremo
     all'altro: se si sposta un blocco e spunta un tratto che prima era coperto, quel tratto non
     prende il raccordo. Scartato: prendere anche il tratto nuovo, perché nessuno lo ha scelto.
     Se invece il blocco si cancella, l'estremo non c'è più: il raccordo si allunga fino alla fine
     dello spigolo, **con un avviso** nell'albero. Scartato: un errore, perché l'utente aveva preso
     tutto lo spigolo che c'era e non aveva escluso niente.
  2. **Ciò che distingue il pezzo si controlla sempre**, anche se resta un solo candidato, e
     si confronta con ciò che distingueva i vicini. Se non torna niente, il riferimento è perso.
  3. **Se il pezzo si riunisce al vicino**, per esempio perché la cava si cancella, è un errore e
     si domanda: il pezzo scelto non esiste più da solo. Scartato: allargarsi a tutto lo
     spigolo con un avviso.
  4. **Una causa, un solo errore.** Se una lavorazione più su è in errore, chi ne dipende
     aspetta, non domanda niente e conserva il riferimento: corretta la causa, torna da solo.
  5. **Se un raccordo ha più spigoli e uno sparisce** perché si cancella la lavorazione che lo
     creava, resta sugli altri con **un solo avviso** che dice che cosa manca e perché. Se lo
     spigolo sparisce perché cambia una misura, resta un errore. Scartato: un errore anche nel
     primo caso, perché chi ha cancellato la lavorazione lo sa, e gli altri spigoli sono certi.
  6. **Il messaggio dice che cosa manca**, e il pezzo si vede senza quella lavorazione e si può
     salvare. Il candidato rimasto si può evidenziare, ma si usa solo dopo una conferma.

  Precisa il punto 3 di «tecnimech: percorso, decisioni e prove» (2026-12-31). Gli estremi di
  uno spigolo si guardano sempre, non solo quando le due facce non bastano. L'utente non
  sceglie più ogni volta che il pezzo scelto si divide, ma solo se chi lo usa ne vuole uno
  solo. Le prove confermano il resto: i nomi reggono quando cambiano le misure, e una linea
  ridisegnata dà una faccia con un nome nuovo. Scartato: accettare il candidato rimasto per
  arrivare in fondo alla ricostruzione, perché un errore si vede subito e un raccordo sul lato
  sbagliato si scopre in officina. Una prima versione della regola accettava un candidato con
  almeno uno dei due estremi: un prototipo ha mostrato che si allargava in silenzio quando la
  cava si cancellava. Le regole di ricerca, le misure e i ventitré casi sono nella traccia
  [2.x](tappe/2.x-modellatore-3d.md), «Persa o ambigua».
