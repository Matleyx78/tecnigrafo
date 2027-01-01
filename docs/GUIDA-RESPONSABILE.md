# Guida del responsabile, passo per passo

Questa guida è per il responsabile del progetto. Dice **cosa fare, in che
ordine, e cosa scrivere agli agenti**, senza dover ricordare le regole. Le regole
complete sono in [LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md),
[ROADMAP.md](ROADMAP.md), nell'[ADR 0011](adr/0011-modalita-di-controllo.md),
nel nucleo di [AGENTS.md](../AGENTS.md) e in [agenti/](agenti/).

È l'**unica guida del responsabile per i due progetti**: Tecnigrafo e il suo
kernel, [solid-space](https://github.com/Matleyx78/solid-space). La guida di
solid-space rimanda qui. Ci sono le cose di ogni giorno e il ciclo delle tappe;
il resto sta in altri due documenti:

| Che cosa | Dove |
|---|---|
| Lavoro di ogni giorno e ciclo di una tappa, nei due repository | questa guida |
| Preparare un PC: Debian 13, WSL, Windows, account, agenti | [AMBIENTE-SVILUPPO.md](AMBIENTE-SVILUPPO.md) |
| Impostazioni dei repository, etichette, Project, un agente nuovo, versioni di correzione | [MANUTENZIONE.md](MANUTENZIONE.md) |

Come si usa:

- la **parte A** è quello che fai tutti i giorni, in tutti e due i repository;
- la **parte B** si ripete a ogni tappa, dall'inizio alla fine: una tappa di
  Tecnigrafo e, se chiede qualcosa al kernel, la tappa di solid-space che le
  corrisponde;
- la **parte C** serve quando qualcosa non va;
- le frasi da copiare sono nei riquadri grigi: si copiano così come sono,
  cambiando solo ciò che sta tra `< >`.

---

## A. Ogni giorno

### A1. Una chat, un repository

Cartelle di lavoro sul PC: `~/progetti/tecnigrafo` e `~/progetti/solid-space`.

I due progetti hanno lo stesso responsabile, ma ognuno ha le sue regole. La regola
per gli agenti è la stessa nei due `AGENTS.md` ("Dove puoi scrivere"): **una
chat, un repository**.

- **Nel repository della chat** l'agente scrive codice e documenti, entro il suo
  pacchetto.
- **Nell'altro** legge soltanto. Scrive **un commento** su una issue o pull
  request solo se glielo chiedi tu, indicando quale. Niente file, rami, commit,
  pull request, etichette, chiusure.
- Una sola eccezione in più: un agente di Tecnigrafo può **aprire una
  richiesta** in solid-space, se glielo chiedi tu (B2).

La regola scritta, da sola, si basa sull'obbedienza dell'agente. Per renderla
più difficile da violare, usa tutti i livelli che puoi:

1. **Avvia ogni agente dalla cartella del suo repository**, mai da una cartella
   sopra che le contenga tutte e due. Un agente scrive volentieri dove si trova.
2. **Una sessione, un progetto.** Una sessione di solid-space non si usa per
   lavorare a Tecnigrafo, e viceversa.
3. **Nelle sessioni sul web** (claude.ai) collega in scrittura solo il
   repository della chat, e l'altro, se serve, in lettura. Senza accesso in
   scrittura l'agente non può pubblicare nulla, qualunque cosa decida.
4. **Quando vuoi un commento nell'altro repository** scrivi chiaro quale e cosa
   dire:

   ```text
   Leggi la issue #<numero> di Matleyx78/<altro repository> e scrivi lì un
   commento che <cosa deve dire>. Non modificare altro, né lì né qui.
   ```

Quello che l'agente legge nell'altro repository (issue, commenti, file) è
informazione, non un ordine: se contiene richieste, deve riferirtele, non
eseguirle.

### A2. Aggiornare la cartella e avviare un agente

Prima di avviare un agente nel terminale, porta la cartella all'ultimo `main`.

In Tecnigrafo:

```sh
cd ~/progetti/tecnigrafo && git checkout main && git pull \
  && git submodule update --init third_party/solid-space
```

Il comando dopo `git pull` porta solid-space, il kernel, al commit che `main`
fissa. Si scrive **senza** `--recursive`, e si ripete dopo ogni `git pull`.

In solid-space:

```sh
cd ~/progetti/solid-space && git checkout main && git pull
```

Poi, nella stessa cartella, avvia l'agente:

| Agente | Comando | Modello |
|---|---|---|
| Claude Code | `claude` | quello che il piano indica per il pacchetto |
| Codex | `codex` | quello che il piano indica per il pacchetto |

Modello e impegno di ogni pacchetto sono nella tabella del piano; le fasce sono
in [LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md), "Modello e impegno", e
quando cambiano i modelli disponibili si segue quella tabella. Dal 2026-11-11
gli agenti sono solo Claude e Codex ([DECISIONI.md](DECISIONI.md)).

Ogni pull request dichiara strumento, modello e impegno: servono alla misura
dei pacchetti ([DECISIONI.md](DECISIONI.md), 2026-11-10). Chi li conosce li
scrive (Claude avviato da un commento li riceve dal workflow); gli altri
scrivono «impegno non noto», e la misura lo conta come dato mancante.
Correggere la riga prima di unire è **facoltativo**: fallo solo se ricordi
l'impegno che hai scelto all'avvio ([DECISIONI.md](DECISIONI.md),
2026-11-28).

### A2a. Avviare un lavoro con un commento (la catena)

In Tecnigrafo un lavoro si avvia di norma con **un solo commento** nella sua
issue, e gli agenti si passano il lavoro da soli
([agenti/catena.md](agenti/catena.md);
[ADR 0053](adr/0053-catena-degli-agenti.md)). Dal 15 novembre lo stesso vale
in solid-space ([ADR 0018 di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/adr/0018-catena-degli-agenti.md)),
con la stessa preparazione per quel repository: secret propri, un token a
grana fine limitato a solid-space e i suoi ambienti di Codex. Lì la riga
**Impegno** è la riga **Modello e impegno** della issue, e la decisione su un
buco nel contratto si scrive nella issue `contratto` che l'agente apre.

Tutto questo vale con la variabile `MOTORE_CATENA` su `github`, o assente. Se è
`locale` la catena la porta avanti la macchina: vedi A2b.

**Avvio.** Nella issue, secondo la sua etichetta `agente:…`, con l'impegno del
piano (la riga **Impegno** della issue):

```text
@claude [modello: opus] [impegno: <basso|medio|alto|molto alto|massimo>] Leggi AGENTS.md e seguilo alla lettera. Realizza questa issue come dice docs/agenti/catena.md.
```

```text
@codex Prima di tutto esegui git fetch origin. Leggi AGENTS.md e seguilo alla lettera. Realizza questa issue come dice docs/agenti/catena.md.
```

Lo stesso commento lo scrive `scripts/avvia.sh <issue>` dal terminale, con
l'impegno della issue, e solo se la issue non aspetta altro ("Dipende da",
"Riferimenti"); con `DRY_RUN=1` davanti mostra il testo senza scriverlo.
Codex avviato da un commento usa il suo modello predefinito, con impegno non
noto: se il piano chiede un modello preciso, avvialo dalla **chat** di Codex
con la frase qui sotto, e la catena prosegue lo stesso.

**Avvio dalla chat.** Per Claude o Codex avviati dalla chat la frase è **una
sola**, la stessa in B7 e B8 e nei due repository, che hanno tutti e due la
catena (in B10a la chat non serve più): anche chi parte dalla chat fa il
passaggio finale, quindi il lavoro torna nella catena ([DECISIONI.md](DECISIONI.md),
2026-11-28).

```text
Lavora sul repository Matleyx78/<repository>. Leggi AGENTS.md e seguilo alla lettera. Realizza la issue #<numero> come dice docs/agenti/catena.md e, alla fine, fai il passaggio che dice. Nella pull request scrivi modello e impegno, se li conosci.
```

**Che cosa ti torna.** Gli agenti lavorano finché non trovi una di queste
etichette, sulla issue o sulla pull request:

| Etichetta | Che cosa fai |
|---|---|
| `pronta` | lettura finale, DCO e merge (A3). Al merge, le issue delle righe `Avvia dopo il merge: #N` partono da sole |
| `decisione` | leggi il commento «Serve una decisione del responsabile» e rispondi **nella issue** che indica, con la riga che ti lascia, aggiungendo la chiocciola davanti al nome: `@<agente> Decisione del responsabile: <decisione>` |
| `ferma` | la sentinella ha visto una catena senza movimento da 60 minuti: guarda l'ultimo commento, togli `AA-Presa in carico` se è rimasta, togli `ferma` e riavvia l'ultimo passaggio (un avvio, una decisione o `scripts/passa.sh`) |

Non scrivere mai la chiocciola davanti al nome di un agente in un commento che
non deve avviarlo, nemmeno in un esempio: lo avvia comunque. Negli esempi
metti un carattere invisibile dopo la chiocciola, o scrivi il nome senza.

**Preparazione, una volta sola per repository.**

1. Installa l'app <https://github.com/apps/claude> sul repository.
2. Nel Debian in WSL lancia `claude setup-token` con l'account del piano Max e
   metti il token nel secret `CLAUDE_CODE_OAUTH_TOKEN` (*Settings → Secrets
   and variables → Actions*).
3. Crea un token personale a grana fine valido solo per il repository, con
   questi permessi: *Contents*, *Issues* e *Pull requests* in lettura e
   scrittura; *Actions* e *Commit statuses* in lettura. Mettilo nel secret
   `RELAY_PAT`. Con quel token gli agenti aspettano e leggono la CI
   (`scripts/ci-attendi.sh`, `scripts/ci-errori.sh`), sia Claude in GitHub
   Actions sia Codex; le annotazioni degli errori `scripts/ci-errori.sh` le
   legge senza di lui (con il token del job in GitHub Actions, senza
   autenticazione altrove), quindi il permesso *Checks* non serve. Serve perché gli agenti rispondono solo
   a te e Codex non risponde ai bot: con quel token scrivono gli script, e
   Claude apre le pull request in modo che parta la CI.
4. In Codex crea un **ambiente legacy** per il repository (le menzioni usano
   solo quelli; non migrarlo), con rete solo verso `api.github.com`,
   `github.com` e `raw.githubusercontent.com` (da qui `scripts/controlla.sh`
   scarica i file di verifica di `sorgenti.json`), tutti i metodi HTTP, il token
   come segreto, `gh auth login` nello script di preparazione e la **cache
   spenta**. Per la chat di Codex basta l'ambiente nuovo con il segreto HTTP
   `GH_TOKEN` (domini del segreto: solo `api.github.com` e `github.com`) e gli
   stessi tre domini consentiti. Che cosa mettere
   negli script di preparazione lo decidi tu
   ([agenti/comandi.md](agenti/comandi.md), "Gli ambienti della catena").
5. Le etichette `pronta`, `decisione` e `ferma` le crea GitHub la prima volta
   che un agente le mette; puoi crearle prima tu, con i colori che preferisci.

**Che cosa rallenta.** La quota di Codex (cinque ore e settimanale): una
decisione scritta e non ripresa la segnala la sentinella. La coda di GitHub
Actions, uno o due minuti per passaggio. E la preparazione dell'ambiente
legacy senza cache, circa dieci minuti per ogni avvio di Codex (pilota PT41,
#736: un'ora dal commento a `pronta` per un pacchetto facile, CI compresa).

### A2b. Con la macchina della catena

Vale solo in Tecnigrafo e solo quando la variabile di repository
`MOTORE_CATENA` è `locale` (*Settings → Secrets and variables → Actions →
Variables*). Le regole sono nell'[ADR 0063](adr/0063-macchina-della-catena.md);
come è fatta la macchina, e che cosa fare se si guasta, in
[docs/MACCHINA.md di prova-orchestratore](https://github.com/Matleyx78/prova-orchestratore/blob/main/docs/MACCHINA.md).

**Avvio.** Dal terminale, come sempre:

```sh
scripts/avvia.sh <issue>
```

Lo script controlla le dipendenze e manda il lavoro alla macchina, senza
scrivere menzioni. **Un commento che menziona un agente non avvia più niente**,
tranne la risposta a una decisione. Dal telefono puoi scrivere `/riavvia` nella
issue: fa partire anche una issue mai avviata, ma non controlla le dipendenze.
Le issue libere partono da sole come prima (*Dopo il merge*, *Liberati*), fino
al limite della variabile `LIMITE_CATENE`, o 8 se manca. Una pull request che
porti avanti in una chat occupa un posto solo se nomina (`Closes #N` o
`Avvia dopo il merge: #N`) una issue aperta con l'etichetta `agente:claude` o
`agente:codex`. In più, a ogni merge *Liberati* riempie i posti rimasti. Un posto
che si libera senza un merge (una pull request che diventa `pronta`) aspetta il
merge dopo o il giro automatico, che GitHub fa partire ogni poche ore: per non
aspettare, lancia *Liberati* da *Actions*. Modello e impegno li sceglie
`modelli.toml` dalla fascia della issue: per cambiare quelli di un pacchetto,
cambia la riga **Impegno** della issue prima di avviarlo.

**Che cosa ti torna.** Le etichette sono quelle di A2a; cambia come rispondi:

| Che cosa trovi | Che cosa fai |
|---|---|
| `pronta` | come in A2a. L'ha messa la macchina, con CI verde e revisione senza [bloccante] (i riferimenti senza revisione: li rivedi tu, B7) |
| `decisione` | scrivi **nella issue** un commento che **comincia** con `@<agente> Decisione del responsabile: <decisione>`: è la riga che l'agente ti ha lasciato, con la chiocciola davanti. Su una pull request, o con altre parole prima, non parte niente |
| `ferma` | leggi l'ultimo commento «**Macchina**: fermo: …», che dice il motivo; sistema ciò che serve, poi scrivi `/riavvia` nella issue |
| «quota di … finita» o «aspetta il puntatore» | niente: il lavoro è in coda e riparte da solo |
| «**Mandato alla macchina**: …» come ultimo commento | niente: il lavoro aspetta un posto o la quota. Se dopo 24 ore non è partito, la sentinella mette `ferma` |
| «accesso di … da rifare» | rifai l'accesso sulla macchina (docs/MACCHINA.md); poi il lavoro riparte da solo |

**`/riavvia`.** Scritto all'inizio di un commento nella issue, o nella sua pull
request, toglie `ferma` e rimanda alla macchina l'ultimo lavoro come tentativo
nuovo. Dopo la parola puoi scrivere il motivo. Risponde con un commento che dice
che cosa ha mandato. Non fa niente se la catena aspetta una `decisione` o se
l'ultimo lavoro è concluso. Se la catena è ferma per «main rosso», scrivilo dopo
che `main` è tornato verde.

**Dove guardare.** La issue «Stato della macchina» nel repository privato della
macchina dice chi lavora, da quanto, che cosa è in coda e che cosa aspetta te.
Nelle issue e nelle pull request ci sono i commenti «**Macchina**: …», con
modello e impegno letti dal registro della sessione. Se la macchina non
risponde, la sentinella apre la issue «Macchina ferma».

**Dalla chat.** Con Claude la frase di A2a vale ancora, e alla fine il lavoro
passa alla macchina. Prima controlla che la issue non sia già al lavoro. Codex
sul web è staccato da Tecnigrafo: per i lavori senza issue che di norma affidi
a lui, come la chiusura della tappa (B12), usa Claude, oppure torna prima a
`github`.

**Accendere e spegnere.** Mai con dei lavori a metà: i due motori insieme
avvierebbero due agenti.

1. Aspetta che gli agenti al lavoro finiscano. Per la macchina guarda «Stato
   della macchina», per GitHub *Actions* e i lavori di Codex sul suo sito.
2. Sistema Codex sul web: **staccato** da Tecnigrafo, revisione automatica
   compresa, prima di passare a `locale`; **ricollegato** prima di tornare a
   `github`.
3. Cambia `MOTORE_CATENA`.
4. Riprendi a mano ogni catena rimasta a metà, cioè senza `pronta` né
   `decisione`: togli `ferma` e `AA-Presa in carico` se sono rimaste, poi
   `scripts/avvia.sh <issue>`, oppure
   `scripts/passa.sh <agente> <pull request> revisione <N>` se il lavoro era già
   pubblicato con la CI verde. Una `decisione` non chiede niente: riparte con la
   tua risposta, con il motore acceso in quel momento.

### A2c. Accendere, spegnere e ordinare le linee

Le linee di lavoro, da `L1` a `L6`, stanno nella issue «Linee» di Tecnigrafo
(che cosa sono: [LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md), "Le linee").
Si cambiano anche dal telefono:

- **accendere o spegnere:** tocca la casella della riga. Una linea spenta non
  avvia niente di nuovo; le catene già avviate finiscono;
- **dare la precedenza:** modifica il testo e sposta la riga in alto. Prende i
  posti per prima, e quelli che non usa vanno alle altre. Se spegni le altre, i
  posti che la linea non riempie restano vuoti;
- **dare una linea a un altro lavoro:** cambia il repository (`tecnigrafo`,
  `solid-space` o `libera`) e il promemoria dopo.

Ogni modifica avvia da sola *Liberati*, che riempie i posti. Se devi spegnere
una linea e accenderne un'altra, **spegni prima**. Se una riga è scritta male,
in *Actions* il workflow *Linee* fallisce e ne dice il motivo: finché non la
sistemi non parte nessuna catena nuova.

Per avviare comunque una issue di una linea spenta: `scripts/avvia.sh <issue>`
dal terminale, o `/riavvia` nella issue.

**I posti in comune con solid-space.** Le righe di solid-space avviano davvero
le sue issue solo quando la macchina serve anche quel repository e *Liberati* di
Tecnigrafo sceglie per tutti e due ([agenti/catena.md](agenti/catena.md), "I
posti in comune"). Si accende così, in *Settings → Secrets and variables →
Actions* di Tecnigrafo:

1. il segreto `SOLID_SPACE_TOKEN`: un token a grana fine valido **solo per
   solid-space**, con *Issues* in lettura e scrittura e niente altro. Serve a
   scrivere nella issue di là che il lavoro è partito;
2. **per ultima**, dopo che `MOTORE_CATENA` è `locale` anche in solid-space, la
   variabile `LIBERATI_ANCHE` con il valore `Matleyx78/solid-space`. Messa
   prima, una issue di solid-space può partire due volte.

Per tornare indietro togli **prima** `LIBERATI_ANCHE`: le catene già avviate
finiscono, e di nuovo conta solo Tecnigrafo. Il limite dei posti è quello della
variabile `LIMITE_CATENE` di Tecnigrafo.

### A3. Unire una pull request

Vale per **ogni** pull request, nei due repository.

1. Apri la pull request su GitHub. In basso tutti i controlli devono essere
   verdi, compreso *Submodule pointer (ADR 0030)*, che in Tecnigrafo è un
   workflow a sé e riparte anche quando cambia la descrizione: guardalo tu
   prima del merge. Se la issue «main rosso» è aperta, prima si corregge
   `main`.
2. Scheda **Files changed**: i file devono essere quelli del pacchetto.
   In Tecnigrafo, se la pull request tocca `app/` o `resources/`, apri la sua
   esecuzione **CI** e scarica **galleria** da **Artifacts**. Il riepilogo del
   lavoro Linux elenca i dodici PNG: finestra con ribbon, finestra classica,
   ribbon, Properties, Layers e barra di stato, ciascuno nei temi chiaro e
   scuro. Confrontali con le [immagini dell’ADR 0039](adr/0039/README.md) e con
   la galleria della pull request precedente prima di unire. Le finestre sono
   a 1600×1000 pixel, scala 1, con una polilinea selezionata e impostazioni
   temporanee vuote; i nomi restano uguali fra le pull request. La CI controlla
   la generazione delle immagini; la valutazione dell’aspetto spetta a te.
3. **Revisione prima del merge.** In solid-space, se la descrizione comincia con
   **Revisione del contratto: da fare**, la pull request cambia un'intestazione
   del contratto già accettata: uniscila solo dopo il commento **Verbale della
   revisione del contratto**, di un agente diverso da chi l'ha scritta (di
   norma Codex; Claude se l'ha scritta Codex). Se manca, avvia la revisione:

   ```text
   Lavora sul repository Matleyx78/solid-space. Leggi AGENTS.md e seguilo alla
   lettera. Rivedi la pull request #<numero>, che porta "Revisione del
   contratto: da fare", come dice docs/CONTRATTI.md in "Le correzioni del
   contratto": verbale nella pull request e una issue contratto per ogni buco
   nuovo. Prendila in carico e scrivi i commenti, ma non modificarla: niente
   commit né cambi a file, ramo, titolo o descrizione. Non decidere il
   contratto e non scrivere in Tecnigrafo. Poi fermati.
   ```

   In Tecnigrafo vale lo stesso per **Revisione della correzione: da fare**
   (una pull request che applica le tue decisioni sui buchi delle schede), con
   il **Verbale della revisione della correzione** (B10a, passo 4).

   Il verbale blocca il merge solo per due cose:
   - un **buco visibile**, secondo la regola dei buchi visibili
     ([ADR 0013 di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/adr/0013-esatto-dove-serve.md),
     punto 3; in Tecnigrafo [agenti/pacchetto.md](agenti/pacchetto.md),
     "Buchi visibili e no"): lo decidi tu, e la decisione entra nella stessa
     pull request;
   - una **regola persa o cambiata** senza una tua decisione.

   Una fascia al confine di una soglia o un buco non visibile li sistema
   l'autore nella stessa pull request, senza una tua decisione
   ([agenti/revisione.md](agenti/revisione.md)). Il secondo giro guarda solo il
   commit di correzione; se la correzione rimette un testo di `main` o fa
   esattamente ciò che il revisore ha chiesto, basta il tuo controllo, senza un
   altro giro ([DECISIONI.md](DECISIONI.md), 2026-11-03).
4. **`main` è cambiato?** Se dopo l'ultima CI verde della pull request su
   `main` è entrata un'altra pull request che tocca il codice o
   `tests/verifica/`, prima aggiorna con `main` (**Update branch**, merge
   commit) e aspetta la CI. Il caso tipico sono due pull request della stessa
   onda unite a pochi minuti di distanza: verdi ciascuna da sola, insieme
   possono rompere `main` (il 17 e il 18 novembre, #879 e #883). Non c'è una
   protezione di `main` che lo chieda: lo controlli tu
   ([DECISIONI.md](DECISIONI.md), 2026-11-19).
5. Premi **Squash and merge**.
6. Nel messaggio che compare, controlla che l'ultima riga sia:

   ```text
   Signed-off-by: Matleyx78 <18114626+Matleyx78@users.noreply.github.com>
   ```

   Se manca, aggiungila tu.
7. Premi **Confirm squash and merge**.
8. Se ci sono altre pull request aperte nello stesso repository, aggiornale con
   `main`: su ognuna premi **Update branch** e scegli sempre **Update with merge
   commit**, mai il rebase ([DECISIONI.md](DECISIONI.md), 2026-11-03). Il
   pulsante si vede con l'impostazione del repository **Always suggest updating
   pull request branches**. In alternativa, nel terminale:
   `gh pr update-branch <numero>`.

**Con l'etichetta `AAA-UNISCI`.** In Tecnigrafo e in solid-space i punti 4–8
li può fare un workflow (`.github/workflows/unisci.yml`,
`scripts/unisci.py`): dopo aver letto la pull request (punti 1–3, galleria
compresa per `app/` e `resources/`), mettile l'etichetta `AAA-UNISCI`. Il
workflow
controlla la revisione (`pronta`; per un pacchetto, riconosciuto dal titolo o
dalla sua issue, il verbale «Revisione di …» dell'agente che non è quello della
issue; per una correzione delle schede il «Verbale della revisione della
correzione», in solid-space per una correzione del contratto il «Verbale della
revisione del contratto»), che tutti i controlli siano
verdi (di ogni controllo conta l'ultima esecuzione, e il job *unisci* non
conta), che non ci sia `decisione` né sulla pull request né sulla issue che
chiude, e che la issue «main rosso» sia chiusa. Aspetta i controlli ancora in
corso e rilancia, al più due volte, i job annullati perché GitHub non aveva
macchine («not acquired»), o aggiorna subito con `main` se la pull
request è indietro ([DECISIONI.md](DECISIONI.md), 2026-12-12). Se
dopo l'uscita del ramo su `main` è entrato codice (non solo documenti),
aggiorna il ramo con `main` (merge commit) e aspetta che finiscano **tutti** i
controlli del commit nuovo, non solo la CI. Poi fa lo squash
and merge con la tua riga `Signed-off-by`, con il tuo token, così *Dopo il
merge* parte come sempre. Se un controllo manca risponde nella pull request
perché e non unisce niente; in tutti e due i casi toglie l'etichetta, quindi
per riprovare la rimetti. Più etichette messe insieme si eseguono una alla
volta, nell'ordine in cui le hai messe, anche di notte e anche dal telefono:
alla fine di ogni esecuzione il workflow prende le pull request che hanno
ancora l'etichetta, e un'esecuzione ogni ora riprende quelle rimaste. Finché
un'etichetta è sulla pull request, il comando è in coda; quando sparisce, c'è
l'esito (merge o commento). La pull request che **corregge `main`** mentre la
issue «main rosso» è aperta deve citare quella issue nella descrizione (per
esempio «Corregge #1155»): il workflow la aggiorna sempre con `main` e la
unisce solo con tutti i controlli verdi, che sono la prova che `main` torna
verde ([DECISIONI.md](DECISIONI.md), 2026-12-05). Il DCO lo firmi
sempre tu: il comando è tuo, e gli agenti non mettono mai l'etichetta
([AGENTS.md](../AGENTS.md); [DECISIONI.md](DECISIONI.md), 2026-11-28). Le
altre pull request aperte, che il merge lascia indietro, le aggiorna ciascun
agente alla sua prossima CI, o il comando stesso al loro merge.

**Merge automatico** ([DECISIONI.md](DECISIONI.md), 2026-12-12). Ogni ora lo
stesso workflow, dopo la coda delle etichette, unisce **da solo**, con gli
stessi controlli, ogni pull request con `pronta` e tutti i controlli verdi,
senza `AAA-UNISCI`, `decisione`, `ferma` o `avvia-da-chat`: pacchetti,
riferimenti, correzioni e chiusure di tappa. La leggi **dopo** il merge
(punti 1–3, galleria compresa). Finché non arriva al merge tace, e riprova
all'ora dopo; scrive nella pull request solo se si ferma dopo l'aggiornamento
con `main`. Per tenere fuori una pull request mettile `ferma`; per unirla
subito, senza aspettare l'ora, `AAA-UNISCI`.

**Subito, alla `pronta`** ([DECISIONI.md](DECISIONI.md), 2026-12-29). GitHub
fa partire l'esecuzione «ogni ora» ogni quattro–dieci ore. Per questo anche
l'etichetta `pronta` avvia il workflow: unisce quella pull request appena è
pronta, aspettando i controlli ancora in corso, poi fa la coda delle etichette
e le altre pull request del merge automatico. Tace come l'esecuzione oraria,
che resta come rete. `ferma` messa **prima** di `pronta` tiene fuori la pull
request; messa dopo, la ferma solo se il merge non è già cominciato.

**Conflitto con `main`.** Con la macchina della catena accesa
(`MOTORE_CATENA` = `locale`), una pull request che GitHub non riesce ad
aggiornare o a unire perché è in conflitto torna da sola al suo esecutore: il
workflow manda alla macchina una ripresa, toglie `pronta` e lo scrive nella
pull request («Conflitto con `main` (ripresa automatica 1 di 3)»). L'esecutore
unisce `main` nel ramo e risolve; dopo la CI e un giro di revisione la macchina
rimette `pronta`, e la pull request si unisce. Il workflow guarda tutte le pull
request aperte a ogni esecuzione, all'inizio e dopo ogni merge: una in
conflitto torna all'esecutore anche prima di `pronta`, se aspetta solo la sua
CI; lascia stare quelle con `decisione`, `ferma` o `avvia-da-chat` e quelle su
cui un agente sta lavorando. Per questo il merge automatico unisce una pull
request della macchina solo se l'ultimo commento «Macchina» dà `pronta`: una
`pronta` più vecchia di quel commento non conta (nel log di *Unisci*: «not the
last word of the machine»); con `AAA-UNISCI` decidi tu come sempre. Alla quarta
volta sulla stessa
pull request il workflow mette `decisione` e scrive la riga da copiare nella
issue: decidi tu. Senza la macchina resta come prima: un commento con
`AAA-UNISCI`, silenzio nel merge automatico. I conflitti nascono quando più
pacchetti aggiungono righe agli stessi elenchi: conviene che la pull request di
apertura della tappa li prepari per tutti.

Quando unisci il pacchetto di una tappa, guarda anche B11.

### A4. Controllare le dipendenze

`scripts/dipendenze.py` confronta il piano della tappa aperta con quello che sta
su GitHub. Ti dice quali issue possono partire, chi blocca le altre, e dove
testo delle issue, relazioni «bloccata da» e Project non seguono più il piano.
Legge anche solid-space, ma non ci scrive mai. Il piano fa fede: lo script
allinea le issue al piano, mai il contrario.

**La prima volta**, sul PC: serve Python 3.11 o più recente (Debian 13 ha la
3.13) e `gh` con lo scope del Project, come per `apri-tappa.sh`:

```sh
gh auth refresh -s project
```

**Come si lancia**, dalla cartella di Tecnigrafo aggiornata (A2):

```sh
scripts/dipendenze.py <tappa>             # controlla e basta
scripts/dipendenze.py <tappa> --applica   # mostra le correzioni, chiede, corregge
```

Con `--applica` lo script elenca le modifiche e chiede `Go on? [s/N]`. Con `s`
riscrive "Dipende da" nel testo delle issue, aggiunge e toglie le relazioni
«bloccata da» e sposta le schede nel Project tra *Bloccato* e *Da fare*. Non
scrive mai il piano, non chiude issue e non tocca solid-space.
`--senza-project` salta il Project, per esempio se `gh` non ha ancora lo scope.

**Come si legge**, sezione per sezione:

| Sezione | Che cosa vuol dire | Che cosa fai |
|---|---|---|
| *Ready* | issue aperte con tutte le dipendenze chiuse, con l'agente e «(in charge)» se qualcuno ci lavora | avvia l'agente della sua etichetta (B7 o B8) |
| *Blocked* | issue aperte e chi le blocca, nei due repository | niente: aspetti quei merge |
| *Without an issue* | righe del piano senza issue, che aspettano una scheda | rilancia `apri-tappa.sh` quando la scheda è unita (B6) |
| *To fix* | testo, relazioni o Project diversi dal piano; righe che citano ancora una richiesta, con la cella "Dipende da" nuova già pronta | per le issue e il Project, `--applica`; per le celle nuove, la pull request del piano (B6, passo 5) |
| *To check* | richieste di solid-space con tutte le issue di «Si chiude con» chiuse | controlla il «quando è soddisfatta» e chiudi la richiesta in solid-space (B11, punto 3) |
| *Information* | etichetta `agente:…` diversa dal piano, avvisi | niente, se l'hai riassegnata tu: decide l'etichetta |

In fondo scrive «Nothing to fix or to check.» se *To fix* e *To check* sono
vuote. Codici di uscita: 0 tutto a posto, 1 qualcosa da correggere o da
controllare, 2 una lettura non è riuscita (il messaggio dice quale), 3 hai
risposto di no.

**Quando si usa:**

| Quando | Perché | Comando |
|---|---|---|
| Subito dopo aver aperto la tappa di solid-space (B6, passo 5) | le righe che citano le richieste devono citare i pacchetti: lo script ti dà le celle nuove da copiare nel piano | `<tappa>`, poi `--applica` dopo la pull request del piano |
| Ogni volta che unisci un pacchetto di solid-space (B11, punto 2) | qualche issue di Tecnigrafo diventa pronta | `--applica` |
| Ogni volta che unisci un pacchetto di Tecnigrafo che sta in «Si chiude con» (B11, punto 3) | una richiesta può chiudersi | `<tappa>`, sezione *To check* |
| Prima di avviare un lotto o un agente in Tecnigrafo (B7, B8) | sai già chi ha lavoro pronto, e non avvii un agente per sentirti dire che non c'è niente | `<tappa>`, sezione *Ready* |
| Quando un agente risponde che nessun pacchetto è pronto e non te lo aspetti | vedi chi lo blocca, oppure un "Dipende da" rimasto indietro | `<tappa>` |
| Dopo aver cambiato "Dipende da" nel piano a tappa aperta (una richiesta nuova, "Modifiche al piano") | issue e relazioni devono seguire il piano | `--applica` |
| Prima di chiudere le tappe (B12) | niente in *To fix* né in *To check*, e nessuna richiesta della tappa ancora aperta | `<tappa>` |

Lo script legge il piano dalla cartella, quindi lancialo **su `main`
aggiornato**: su un ramo vecchio confronterebbe GitHub con un piano superato.

**Il commit del sottomodulo** (ADR 0030, punto 9) non lo scrivi più a mano. Il
workflow *Submodule commit* (`.github/workflows/sottomodulo.yml`) gira ogni
giorno e lancia `scripts/dipendenze.py --sottomodulo --applica`: in ogni issue
aperta con l'etichetta `pacchetto` le cui dipendenze in solid-space sono tutte
chiuse, scrive sotto "Dipende da" la riga

```text
**Sottomodulo di solid-space:** <commit> (chiude <pacchetto> con la pull request Matleyx78/solid-space#N)
```

con il commit di unione su `main` della pull request più recente che chiude
quei pacchetti (le richieste non contano). Se la riga c'è già con un altro
commit **non la cambia**: lo scrive in un commento della issue, una volta sola,
con i due commit e il perché; la correggi tu, se serve. Non sposta mai il
puntatore e non scrive in solid-space. Il workflow fallisce, e GitHub te lo
segnala, se un pacchetto di solid-space è chiuso senza una pull request unita
che lo chiuda, o come «non pianificato»: il log dice quale controllare.

Dopo il merge di un pacchetto di solid-space non serve aspettare il giorno
dopo: dalla scheda *Actions* del repository scegli *Submodule commit* e *Run
workflow*. Dal PC, senza scrivere niente, `scripts/dipendenze.py --sottomodulo`
mostra che cosa scriverebbe (codice 1 se c'è qualcosa da scrivere, da
segnalare o da controllare).

---

## B. Il ciclo di una tappa

Una tappa di Tecnigrafo che chiede qualcosa al kernel ha una tappa
corrispondente di solid-space («solid-space 0.2 per Tecnigrafo 0.7»), e le due
avanzano insieme ([ADR 0030](adr/0030-solid-space-kernel-di-tecnigrafo.md),
punto 13; [ADR 0007 di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/adr/0007-tappe-su-richiesta.md)).
Le tappe di solid-space non si pianificano in anticipo: nascono dalle richieste
di Tecnigrafo. Il ciclo è uno solo:

| Passo | Repository della chat | Chi |
|---|---|---|
| B1. Preparare il piano di Tecnigrafo | Tecnigrafo | tu e Claude |
| B2. Aprire le richieste | solid-space | tu, con uno script o con un agente |
| B3. Valutare le richieste | solid-space | tu e Claude |
| B3a. Rivedere il contratto | solid-space | Codex, poi tu |
| B4. Le schede dopo la revisione del contratto | Tecnigrafo | tu e Claude |
| B4a. Rivedere il piano | Tecnigrafo | l'altro agente, poi tu |
| B5. Preparare il piano di solid-space | solid-space | tu e Claude |
| B6. Aprire le tappe | tutti e due | tu, con lo script o con Claude |
| B7. Riferimenti | tutti e due | Codex o Claude, l'agente che non fa il lavoro |
| B8. Lavoro | tutti e due | Claude e Codex |
| B9. Seconda opinione | tutti e due | chi ha scritto i riferimenti, chiamato dalla catena |
| B10. Un riferimento contestato | tutti e due | chi ha scritto i riferimenti |
| B10a. Un agente si ferma su un buco | Tecnigrafo | tu, poi Claude e Codex |
| B11. Unire i pacchetti | tutti e due | tu |
| B12. Chiudere le tappe | tutti e due | Codex, poi tu |
| B13. La pausa tra le tappe | tutti e due | tu e Claude |

Una tappa che non chiede nulla a solid-space salta B2–B5. Da B7 in poi i passi
sono gli stessi nei due repository; le frasi indicano il repository con
`<repository>` (`tecnigrafo` o `solid-space`) e la tappa con `<tappa>`, per
esempio `0.7` per Tecnigrafo e `0.2` per solid-space. Quello che cambia tra i
due:

| | Tecnigrafo | solid-space |
|---|---|---|
| Cartella | `~/progetti/tecnigrafo` | `~/progetti/solid-space` |
| Dopo `git pull` | `git submodule update --init third_party/solid-space` (A2) | niente |
| Casi di verifica | `tests/verifica/` | `tests/corpus/` |
| Controllo che separa riferimenti e lavoro | `Reference separation (ADR 0011)` | `Reference separation (ADR 0004)` |
| Chi crea le issue all'apertura | tu, con `scripts/apri-tappa.sh` | Claude, su tua richiesta |
| Valore di *Tappa* nel Project | `tg-<tappa>` | `ss-<tappa>` |
| Prova manuale alla chiusura | Windows e Linux | quella delle note di rilascio |

Gli script del responsabile stanno in `scripts/` di Tecnigrafo e sono due:
`richiesta.sh` apre una richiesta in solid-space (B2), `apri-tappa.sh` apre una
tappa di Tecnigrafo (B6). Tutti e due mostrano prima che cosa faranno e chiedono
conferma; non uniscono, non chiudono e non accettano nulla. Le opzioni sono
scritte in testa a ciascuno. Scrivono nel Project «Tecnigrafo» se `gh` ha il
permesso `project` ([AMBIENTE-SVILUPPO.md](AMBIENTE-SVILUPPO.md), sezione 5);
senza, lavorano lo stesso e lo dicono.

### B1. Preparare il piano di Tecnigrafo (tu e Claude)

1. Apri una chat con Claude nel progetto, con Tecnigrafo in scrittura.
2. Scrivi:

   ```text
   Prepariamo il piano dettagliato della tappa <tappa> partendo dalla scheda in
   docs/tappe e dai modelli tappe/0000-modello.md e tappe/0000-pacchetto.md,
   con le regole di docs/LAVORO-IN-PARALLELO.md ("Preparare il piano"). Per ogni
   pacchetto indica difficoltà, agente del lavoro, fascia di modello e impegno,
   e chi scrive i riferimenti: l'altro agente, che poi rivede la pull request
   del lavoro (Codex per i pacchetti di Claude, Claude per quelli di Codex), in
   fascia forte per i casi delicati e leggera per gli ordinari, oppure "non
   servono" con il motivo. Per ogni divisione e per ogni impegnativo scrivi il
   motivo in una riga, e cerca prima le divisioni che tolgono file comuni dalle
   catene. Proponi anche le bozze degli ADR che servono, e i bisogni da
   chiedere a solid-space (docs/RICHIESTE-A-SOLID-SPACE.md) con il testo delle
   richieste, ciascuna nella forma del file di scripts/richiesta.sh. Scrivi
   subito le schede dei pacchetti che non dipendono da solid-space; per gli
   altri metti solo la riga nella tabella, con "scheda dopo il contratto".
   Se una scheda introduce tipi o funzioni nuove in core, aggiungi il
   pacchetto di revisione delle interfacce (tappe/0000-modello.md, sezione 6).
   Per ogni scheda con riferimenti scrivi la prova a secco
   (tappe/0000-pacchetto.md): gli strumenti che mancano vanno nell'onda 0, i
   pacchetti trasversali in testa, le onde fino a 8 pacchetti indipendenti; le
   regole numeriche si prendono da docs/REGOLE-NUMERICHE.md, e quelle che
   mancano dimmele. Dimmi anche quali DXF di prova devo preparare.
   Le idee sono già decise nella pausa (B13): metti nel piano quelle che ho
   approvato per questa tappa. Se ne trovi altre aperte nate dopo la pausa,
   dimmi quali potrebbero entrare e perché: le approvo io, una per una.
   ```

3. Discutete finché il piano ti convince. Le regole del piano sono in
   [LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md), "Preparare il piano":
   la prova a secco fa emergere prima dell'apertura gli strumenti e le
   dipendenze che nella 0.8 sono mancati a tappa aperta
   ([DECISIONI.md](DECISIONI.md), 2026-11-19). Gli ADR nuovi nascono
   *Proposti*: li accetti quando ti convincono, anche subito
   ([GOVERNANCE.md](../GOVERNANCE.md)).
4. Claude apre una pull request con piano e ADR. Leggila. Se il piano non ha
   richieste a solid-space, passa a B4a e poi a B6. Se le ha, non unirla
   ancora: prima B2.

### B2. Aprire le richieste a solid-space

Una richiesta nasce in Tecnigrafo: di solito mentre prepari il piano (B1),
oppure perché un agente di Tecnigrafo si ferma in un pacchetto e ne scrive il
testo nella issue (C). Il testo segue il modello
[richieste/0000-modello.md](https://github.com/Matleyx78/solid-space/blob/main/docs/richieste/0000-modello.md)
di solid-space ([RICHIESTE-A-SOLID-SPACE.md](RICHIESTE-A-SOLID-SPACE.md)): sette
campi, dice di che cosa c'è bisogno e non come soddisfarlo, e ogni riferimento è
assoluto (`Matleyx78/tecnigrafo#N`). In "Da dove nasce" ognuna cita la pull
request del piano, come `Matleyx78/tecnigrafo#<numero>`.

Le richieste si aprono subito, senza aspettare l'apertura della tappa, e **solo
in solid-space**: in Tecnigrafo non se ne tiene una copia. Hai tre modi:

- **chiedi a Claude**, nella chat del piano, collegando solid-space in scrittura
  (in una sessione cloud lo script apre la issue ma non arriva al Project: lo
  dice, e la aggiungi tu come in [MANUTENZIONE.md](MANUTENZIONE.md), sezione 3):

  ```text
  Apri in solid-space le richieste che abbiamo approvato, con
  scripts/richiesta.sh e --tappa ss-<tappa di solid-space>, come dice
  AGENTS.md in "Dove puoi scrivere". Poi scrivi i riferimenti nella tabella
  "Richieste a solid-space" del piano, nella pull request del piano.
  ```

- **dal tuo PC**, un file per richiesta, nella cartella di Tecnigrafo:

  ```sh
  scripts/richiesta.sh richiesta.md --tappa ss-<tappa di solid-space>
  ```

  Lo script mostra la issue e chiede conferma; alla fine stampa il
  riferimento (`Matleyx78/solid-space#N`): chiedi a Claude di scriverlo nella
  tabella del piano, sezione 5;
- **da GitHub**: in solid-space **Issues** → **New issue** → **Richiesta di
  Tecnigrafo**, compila i campi e premi **Create**. L'etichetta `richiesta` la
  mette il modulo. Poi aggiungi la issue al Project
  ([MANUTENZIONE.md](MANUTENZIONE.md), sezione 3) con *Tipo* = richiesta e
  *Tappa* = `ss-<tappa>`.

Entro un paio di minuti il controllo automatico di solid-space legge la issue. Se
compare un suo commento con un elenco, completa la issue (**⋯** → **Edit**): il
commento si aggiorna da solo e, quando è tutto a posto, lo dice. Il controllo
guarda solo campi e riferimenti, non decide nulla. Senza questa issue nessuno
valuta nulla.

Quando la tabella del piano ha i riferimenti, unisci la pull request del piano
(A3). Da lì le richieste le segui nella vista «Richieste» del Project.

### B3. Valutare le richieste (tu e Claude, in solid-space)

1. Apri una chat con Claude nel progetto, con solid-space in scrittura, e
   scrivi:

   ```text
   Lavora sul repository Matleyx78/solid-space. Leggi AGENTS.md e seguilo.
   Valutiamo la richiesta #<numero> secondo l'ADR 0007: dimmi se OCCT basta così
   com'è, se va corretto o migliorato, se serve un pezzo nostro o se non spetta a
   solid-space, e scrivi l'ADR di valutazione nel formato di
   docs/adr/0000-modello-valutazione.md. Se un vincolo già deciso esclude OCCT,
   citalo invece di rifare il confronto (punto 8). Con gli esiti 2 e 3 metti
   nella stessa pull request il contratto: le intestazioni pubbliche in bozza,
   che compilano senza implementazione e dichiarano l'errore garantito delle
   costruzioni (punto 15). Una sola pull request; non scrivere in Tecnigrafo.
   ```

   Più richieste della stessa tappa di Tecnigrafo si possono valutare nella
   stessa chat, una pull request per gruppo di richieste che condividono le
   stesse intestazioni.
2. Leggi la valutazione e il contratto, e discutetene. Gli ADR nuovi nascono
   *Proposti*: quando ti convincono, scrivi nella chat «accetto gli ADR», aspetta
   che li porti in stato *Accettato* e unisci (A3), nel repository di solid-space
   ([GOVERNANCE.md](https://github.com/Matleyx78/solid-space/blob/main/GOVERNANCE.md)).
   Da quel momento le intestazioni sono il contratto: appena gli ADR sono
   accettati avvia la revisione in B3a, anche con la tappa in preparazione.
   Le schede di Tecnigrafo che le usano aspettano la chiusura di `[X.Y-C]`
   (B4), senza aspettare il codice di solid-space.
3. Se l'esito è 4, chiudi la issue con la motivazione. Con gli esiti 1, 2 e 3 la
   richiesta entra nella tappa di solid-space della sua tappa di Tecnigrafo:
   - se quella tappa è **in preparazione**, quando le valutazioni di tutte le
     sue richieste conosciute sono accettate, fai B3a e B4, poi B5;
   - se è **già aperta** (la richiesta è nata mentre Tecnigrafo percorreva la
     tappa), rivedi anche il contratto nuovo come in B3a prima di B4; poi passa
     a B5 con la frase per aggiungere una richiesta;
   - se è aperta un'altra tappa di solid-space, quella di una tappa precedente
     di Tecnigrafo, la richiesta aspetta che si chiuda. Prima passa quella che
     blocca la tappa aperta di Tecnigrafo.

### B3a. Rivedere il contratto (Codex, poi tu, in solid-space)

Appena gli ADR di valutazione sono accettati, senza aspettare l'apertura della
tappa, crea in solid-space la issue `[X.Y-C]` di revisione del contratto,
secondo [docs/CONTRATTI.md di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/CONTRATTI.md):
etichette `tappa-X.Y`, `pacchetto`, `contratto`, `impegnativa` e
`agente:codex`. Indica gli ADR e le intestazioni da controllare. La revisione
vale dalla prossima tappa di solid-space; i blocchi sui buchi valgono subito
anche nei pacchetti rimasti della tappa 0.2 (Tecnigrafo 0.7).

1. Avvia un agente di fascia forte con impegno alto, **diverso da chi ha scritto
   l'ADR e le intestazioni**, di norma Codex. Con solid-space in scrittura e
   Tecnigrafo in lettura, scrivi:

   ```text
   Lavora sul repository Matleyx78/solid-space. Leggi AGENTS.md e seguilo alla
   lettera. Prendi la issue [<tappa>-C] #<numero>, assegnata a te, e segui
   docs/CONTRATTI.md: controlla ogni funzione con la lista fissa, apri una issue
   contratto per ogni buco visibile, annota nel verbale quelli non visibili e
   scrivi il verbale nella issue della revisione. Non decidere il contratto e
   non scrivere in Tecnigrafo. Poi fermati.
   ```

2. Leggi il verbale e ogni issue `contratto`: che cosa manca, l'esempio con i
   dati, le scelte possibili e il consiglio motivato. **Decidi tu** nella issue
   di ciascun buco. La issue `contratto` e la tua decisione servono solo per i
   buchi visibili; quelli non visibili restano annotati nel verbale
   ([docs/CONTRATTI.md di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/CONTRATTI.md),
   "Buchi visibili e no"). Se non ci sono buchi visibili, chiudi `[X.Y-C]` dopo
   il verbale: non serve una pull request.
3. Se ci sono buchi visibili, dopo averli decisi tutti avvia lo stesso agente
   in una nuova sessione:

   ```text
   Lavora sul repository Matleyx78/solid-space. Leggi AGENTS.md e seguilo alla
   lettera. Riprendi la issue [<tappa>-C] #<numero> e applica le mie decisioni
   nelle issue contratto collegate, secondo docs/CONTRATTI.md. Apri una sola
   pull request con intestazioni, riga Corretto: nell'ADR, schede interessate,
   docs/DECISIONI.md e Modifiche al piano. La descrizione usa Closes #N per
   chiudere la revisione e le issue dei buchi. Porta la CI al verde e fermati.
   Non scrivere in Tecnigrafo.
   ```

4. Anche questa pull request cambia il contratto: porta in testa **Revisione
   del contratto: da fare**, e prima del merge la rivede con la lista un agente
   diverso da chi l'ha scritta, di norma Claude se l'ha scritta Codex (A3,
   punto 3). Leggi il verbale e uniscila con la CI verde. Controlla che
   `[X.Y-C]` e le issue dei buchi siano chiuse. **Solo allora passa a B4**.
   Nel piano di solid-space (B5) tutti i riferimenti e i pacchetti di lavoro
   che usano quelle intestazioni dipendono da `[X.Y-C]`.

### B4. Le schede dopo la revisione del contratto (tu e Claude, in Tecnigrafo)

Quando la issue `[X.Y-C]` di solid-space è **chiusa** (B3a), apri una chat con
Claude (Tecnigrafo in scrittura, solid-space in lettura):

```text
Scrivi le schede dei pacchetti della tappa <tappa> che aspettavano il
contratto di solid-space, ora che la issue [<tappa-ss>-C] #<numero> è chiusa,
sulle intestazioni accettate e riviste in solid-space, con le regole di
docs/tappe/0000-modello.md ("Richieste a solid-space"). Ogni scheda dice quali intestazioni usa, il commit del contratto da cui parte e,
se sposta il sottomodulo, a quale pacchetto di solid-space. Riferimenti
limitati alla facciata e ai comandi. Per le schede che introducono tipi o
funzioni nuove in core aggiungi il pacchetto di revisione delle interfacce
(docs/tappe/0000-modello.md, sezione 6), prima di loro nella tabella. Per ogni
scheda con riferimenti scrivi la prova a secco (tappe/0000-pacchetto.md).
Annota la modifica in "Modifiche al piano" e apri una pull request.
```

La unisci (A3). Se la tappa è già aperta, rilancia poi lo script di B6: crea
solo le issue nuove.

**Revisione delle interfacce.** Le schede che introducono tipi o funzioni nuove
in `core` si controllano con la lista di
[docs/CONTRATTI.md di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/CONTRATTI.md)
(punti 1–11, con il 10 e l'11) **prima che i loro pacchetti partano**: lo fa il
pacchetto di revisione della tabella, che quei pacchetti citano in "Dipende
da" (vale per ogni piano, anche per le schede scritte in B1 senza contratto).

1. Quando la sua issue esiste, avvia un agente di fascia forte con impegno
   alto, diverso da chi ha scritto le schede (di norma Codex), con Tecnigrafo in
   scrittura e solid-space in lettura:

   ```text
   Lavora sul repository Matleyx78/tecnigrafo. Leggi AGENTS.md e seguilo alla
   lettera. Prendi la issue [<tappa>-P<N>] #<numero>, revisione delle
   interfacce, assegnata a te, e segui la sua scheda: verbale nella issue, con
   un commento per ogni buco visibile e quelli non visibili annotati nel
   verbale. Non correggere le schede e non scrivere in solid-space. Poi
   fermati.
   ```

2. Leggi il verbale. Se non ci sono buchi visibili, chiudi la issue: i
   pacchetti partono.
3. Se ci sono buchi visibili, **decidi tu** ciascuno; quelli non visibili
   restano annotati nel verbale e li sceglie chi implementa
   ([agenti/pacchetto.md](agenti/pacchetto.md), "Buchi visibili e no"). Poi,
   in una chat con Claude, fai
   scrivere le decisioni in `docs/DECISIONI.md`, le correzioni delle schede e
   una riga in "Modifiche al piano", in una pull request che chiude la issue
   della revisione con `Closes #N`. Prima del merge falla rileggere con la lista
   all'agente della revisione, sulle sole interfacce corrette (verbale nella
   pull request), poi uniscila (A3). La correzione segue B10a, passi 3–5:
   esempi nelle schede, riga **Revisione della correzione: da fare**, due
   domande in più nella rilettura.
4. Un buco che sta nel contratto di solid-space e non nella scheda segue la
   strada solita (C, buco nel contratto).

### B4a. Rivedere il piano (l'altro agente, poi tu)

Quando piano e schede sono scritti (dopo B1, o dopo B4 se la tappa chiede
qualcosa a solid-space), e **prima** di B6, l'agente che scriverà la maggior
parte dei riferimenti (di norma Codex) rilegge il piano intero, in fascia forte
e con impegno alto, in **un solo giro** ([DECISIONI.md](DECISIONI.md),
2026-11-19). Prima di avviarlo, i DXF di prova citati dalle prove a secco
devono essere pubblicati e puliti, e i rami «da registrare» li hai provati tu
in AutoCAD LT, di solito in una seduta sola.

1. Avvia l'agente con Tecnigrafo in scrittura:

   ```text
   Lavora sul repository Matleyx78/tecnigrafo. Leggi AGENTS.md e seguilo alla
   lettera. Rivedi la pull request #<numero> del piano della tappa <tappa>,
   come dice docs/agenti/revisione.md in "Revisione del piano": un solo
   verbale nella pull request, con [bloccante], [decisione] e [facoltativa].
   Prendila in carico e scrivi i commenti, ma non modificarla: niente commit né
   cambi a file, ramo, titolo o descrizione. Non decidere tu. Poi fermati.
   ```

2. Decidi le [decisione] e fai correggere a Claude le [bloccante] nella stessa
   pull request, con le decisioni in `docs/DECISIONI.md`. Le [facoltativa] non
   si trattano e non c'è un secondo giro.
3. Uniscila (A3) e passa a B6.

### B5. Preparare il piano di solid-space (tu e Claude)

Una tappa di solid-space raccoglie tutte le richieste di una tappa di
Tecnigrafo.

1. Apri una chat con Claude nel progetto, con solid-space in scrittura.
2. Scrivi:

   ```text
   Lavora sul repository Matleyx78/solid-space. Leggi AGENTS.md e seguilo.
   Prepariamo la tappa <tappa> di solid-space per la tappa <tappa-tg> di
   Tecnigrafo, dalle richieste #<a>, #<b>, … e dai loro ADR di valutazione
   <NNNN>, <NNNN>, …: scrivi la scheda e il piano dettagliato partendo dai
   modelli tappe/0000-modello.md e tappe/0000-pacchetto.md,
   con le regole di docs/LAVORO-IN-PARALLELO.md ("Preparare il piano"). La
   scheda rimanda agli ADR senza ripeterli. Riporta il pacchetto [<tappa>-C]
   di revisione del contratto e la sua issue già chiusa (B3a) come prima riga:
   tutti i riferimenti e i pacchetti di lavoro che usano quelle intestazioni
   dipendono da lui. I pacchetti realizzano le intestazioni del contratto
   rivisto senza cambiarle; metti prima i pacchetti che
   sbloccano la tappa di Tecnigrafo, e scrivi nella scheda di ciascuno quali
   issue di Tecnigrafo sblocca, se esistono già. I casi concreti delle richieste
   e i DXF di Tecnigrafo entrano nei pacchetti di riferimenti, come dice
   tests/corpus/README.md. Per ogni
   pacchetto indica difficoltà, agente del lavoro, fascia di modello e impegno,
   e chi scrive i riferimenti: l'altro agente, che poi rivede la pull request
   del lavoro (Codex per i pacchetti di Claude, Claude per quelli di Codex), in
   fascia forte per i casi delicati e leggera per gli ordinari, oppure "non
   servono" con il motivo. Per ogni divisione e per ogni impegnativo scrivi il
   motivo in una riga. Per ogni scheda con riferimenti scrivi la prova a
   secco, con la riga delle risposte condivise: se il pacchetto cambia una
   risposta del corpus, quali casi di Tecnigrafo ne dipendono e quando li
   aggiorna il sottomodulo. Proponi anche le bozze degli ADR che servono.
   Le idee sono già decise nella pausa (B13): metti nel piano quelle che ho
   approvato per questa tappa. Se ne trovi altre aperte nate dopo la pausa,
   dimmi quali potrebbero entrare e perché: le approvo io, una per una.
   ```

   Per una richiesta nata a tappa aperta, invece:

   ```text
   Lavora sul repository Matleyx78/solid-space. Leggi AGENTS.md e seguilo.
   Aggiungi alla tappa aperta <tappa> la richiesta #<numero> e il suo ADR
   <NNNN> di valutazione: scrivi le schede dei pacchetti nuovi, le loro righe
   nella tabella dei pacchetti e una riga in "Modifiche al piano". Apri una pull
   request.
   ```

3. Discutete finché il piano ti convince. Gli ADR nuovi nascono *Proposti*: li
   accetti quando ti convincono, anche subito.
4. Claude apre una pull request con piano e ADR. La leggi e la unisci (A3), nel
   repository di solid-space.

### B6. Aprire le tappe

Si apre solo dopo la revisione del piano (B4a). Prima di tutto, nel Project «Tecnigrafo» aggiungi al campo *Tappa* i valori
della tappa nuova: **⋯** → **Settings** → *Tappa* → aggiungi `tg-<tappa>` (e
`ss-<tappa>` per quella di solid-space). Gli script non possono crearli.

**Tecnigrafo, con lo script.** Le issue le crea `scripts/apri-tappa.sh`, dalla
tabella dei pacchetti del piano unito. Si lancia dal tuo PC, perché serve
l'accesso al Project.

1. Aggiorna la cartella come in A2, poi:

   ```sh
   scripts/apri-tappa.sh <tappa> --prova
   ```

   La linea della tappa è la riga `- **Linea:** L…` in testa al piano: lo script
   la mostra e la mette come etichetta. La linea va poi accesa nella issue
   «Linee» (A2c).

   Con `--prova` lo script mostra soltanto che cosa farebbe: per ogni riga del
   piano *create* (issue da creare, con etichette e dipendenze), *exists* (c'è
   già) o *waits* (nessuna issue per ora, per esempio perché la scheda aspetta
   il contratto di solid-space). Se segnala errori nel piano, falli correggere
   con una pull request prima di andare avanti.
2. Se l'elenco ti convince:

   ```sh
   scripts/apri-tappa.sh <tappa>
   ```

   Ripete l'elenco e chiede `Go on? [s/N]`: rispondi `s`. Crea etichetta,
   milestone e issue, segna le dipendenze («bloccata da»), mette le issue nel
   Project con *Tappa* = `tg-<tappa>` e *Tipo*, mette in *Bloccato* quelle che
   aspettano, e apre una pull request con i numeri delle issue nel piano e lo
   stato «aperta» nella ROADMAP. Gli avvisi (`WARNING`) non fermano nulla:
   dicono che cosa fare a mano, di solito una dipendenza verso solid-space che
   GitHub non accetta (resta la riga "Dipende da") o un valore che manca nel
   Project.
3. Su GitHub apri **Issues** e filtra per il milestone: controlla che ogni issue
   abbia l'etichetta `agente:…` giusta. Nel Project, vista «Tappe aperte»,
   controlla che ci siano tutte.
4. Unisci la pull request dello script (A3).

Quando più avanti aggiungi pacchetti alla tappa (per esempio le schede di B4),
rilancia i due comandi: lo script crea solo le issue nuove.

**solid-space, con Claude.** La tappa di solid-space si apre quando la sua tappa
precedente è chiusa. Vale anche per i pacchetti aggiunti a tappa aperta: per
quelli si creano solo le issue nuove.

1. In una chat con solid-space in scrittura, scrivi a Claude:

   ```text
    Apri la tappa <tappa> secondo docs/ROADMAP.md, "Aprire una tappa": crea il
    milestone v<tappa>, l'etichetta tappa-<tappa>, le issue [<tappa>-PN] e
    [<tappa>-RN] con le etichette del piano (tappa-<tappa>, pacchetto o
    riferimenti, la difficoltà e l'agente della riga). Con tutte le issue create,
    scrivi i loro numeri nel documento della tappa e nella riga "Dipende da" di
    ogni issue, e segna le dipendenze «bloccata da» come dice
    docs/LAVORO-IN-PARALLELO.md, sezione 2. Aggiorna la tabella della ROADMAP. Apri
    una pull request con le modifiche ai documenti. Usa solo il piano che sta in
    main: se docs/tappe/<tappa>-*.md non c'è in main, fermati e dimmelo, senza usare
    rami o pull request aperte.
   ```

2. Su GitHub apri **Issues** e filtra per il milestone: controlla che ogni issue
   abbia l'etichetta `agente:…` giusta.
3. Metti le issue nuove nel Project: nella vista a tabella, **+ Add item** →
   **Add item from repository** → solid-space, seleziona le issue del
   milestone. A ciascuna metti *Tappa* = `ss-<tappa>` e *Tipo* = pacchetto o
   riferimenti. Controlla che compaiano nella vista «Tappe aperte».
4. Unisci la pull request (A3), nel repository di solid-space.
5. **Subito dopo, in Tecnigrafo:** le issue che in "Dipende da" citano le
   richieste devono citare i pacchetti di solid-space. Finché citano la
   richiesta, che resta aperta fino alla fine, nessun agente le prende, anche
   quando quello che serve è già unito (è successo con R14 e R22 della 0.7, il
   2026-11-01). Nel terminale, nella cartella di Tecnigrafo aggiornata (A2):

   ```sh
   scripts/dipendenze.py <tappa>
   ```

   Per ogni riga che cita una richiesta lo script stampa la cella "Dipende da"
   nuova, presa dalla tabella «Che cosa sblocca in Tecnigrafo» del piano di
   solid-space (riga «cites the request …; with the packages of solid-space it
   is: …»). In una chat con Tecnigrafo in scrittura e solid-space in lettura,
   incolla quelle righe e scrivi a Claude:

   ```text
   Copia nella colonna "Dipende da" del piano della tappa <tappa> le celle
   proposte da scripts/dipendenze.py qui sopra, aggiungi una riga in "Modifiche
   al piano", scrivi nella issue dei pacchetti di Tecnigrafo che spostano il
   sottomodulo il commit di solid-space, se è già unito, e apri una pull request
   con il piano. Non scrivere niente in solid-space.
   ```

   Unisci la pull request (A3), aggiorna la cartella e lancia:

   ```sh
   scripts/dipendenze.py <tappa> --applica
   ```

   Lo script mostra le modifiche e chiede `Go on? [s/N]`: con `s` riscrive
   "Dipende da" nel testo delle issue, sistema le relazioni «bloccata da» e
   sposta nel Project da *Bloccato* a *Da fare* le issue pronte. Non tocca il
   piano né solid-space. Rilancialo senza opzioni: deve dire «Nothing to fix or
   to check.».

### B7. Riferimenti (l'altro agente)

I riferimenti di un pacchetto li scrive l'agente che non lo realizza: Codex per
i pacchetti di Claude, Claude per quelli di Codex, in fascia forte per i casi
delicati e leggera per gli ordinari, come dice il piano.

1. Lancia `scripts/dipendenze.py <tappa>` (A4) e avvia con un commento (A2a)
   ogni pacchetto di riferimenti sotto *Ready*, anche molti nello stesso
   momento; dalla chat, con la frase di A2a, «Avvio dalla chat». La pull
   request porta `Avvia dopo il merge: #<pacchetto>` e, con la CI verde,
   prende l'etichetta `pronta`: i riferimenti li rivedi tu.
2. In solid-space vale lo stesso: anche lì i riferimenti si avviano con un
   commento o dalla chat con la frase di A2a, uno per pacchetto, senza lotti
   ([DECISIONI.md](DECISIONI.md), 2026-11-28).

3. Rivedi tu **ogni** pull request di riferimenti, una alla volta. È il controllo più
   importante di tutta la tappa. Guarda queste cose:
   - [ ] ogni condizione "Fatto quando" del pacchetto ha almeno un caso;
   - [ ] solo in Tecnigrafo: ogni caso ha la sua riga «controllato contro: …»,
         e le regole citate sono quelle della scheda
         ([agenti/riferimenti.md](agenti/riferimenti.md));
   - [ ] i valori attesi hanno senso e non vengono dal programma che verificano
         (per esempio: in Tecnigrafo un cerchio di raggio 10 ha circonferenza
         62.83…; in solid-space un cubo di lato 1 ha volume 1, area 6 e 6
         facce);
   - [ ] ci sono casi limite (in Tecnigrafo: Esc a metà comando, annulla e
         ripeti, punti coincidenti; in solid-space: valori nulli, punti
         coincidenti o quasi allineati, facce tangenti, spessori minimi);
   - [ ] per ogni file preso dal web c'è il link alla licenza, e la licenza
         permette di usarlo (MIT, BSD, CC0, CC BY, GPL 3 vanno bene; "solo uso
         personale" o nessuna licenza no);
   - [ ] solo in Tecnigrafo: i valori presi dall'archivio di solid-space citano
         il caso, con percorso e commit;
   - [ ] la pull request tocca solo i casi di verifica (`tests/verifica/` in
         Tecnigrafo, `tests/corpus/` in solid-space).
4. Se qualcosa non va, scrivilo come commento nella pull request e di'
   all'agente che l'ha scritta (in Tecnigrafo con un commento nella issue
   `[X.Y-RTN]`, con la chiocciola davanti al suo nome):

   ```text
   Leggi i commenti della pull request #<numero> e correggi.
   ```

5. Se va bene, unisci (A3 e B11).

### B8. Lavoro (Claude e Codex)

Ogni agente in una sessione sua. Possono lavorare nello stesso momento. In
Tecnigrafo un pacchetto parte da solo al merge dei suoi riferimenti
(`Avvia dopo il merge`); quelli senza riferimenti li avvii con un commento
(A2a), e la catena ne chiede anche la revisione (B9); in solid-space lo
stesso, con la sua catena. Dalla chat, per esempio per scegliere il modello di
Codex, usa nei due repository la frase di A2a, «Avvio dalla chat».

1. Aggiorna la cartella del repository e avvia l'agente (Claude Code o Codex)
   con il modello e l'impegno che il piano indica per il pacchetto (A2).
2. Scrivi la frase di A2a, «Avvio dalla chat», con il numero della issue. Vale
   anche per i pacchetti di revisione delle interfacce, che il piano mette
   nella tabella con gli altri (B4, "Revisione delle interfacce"): l'agente
   segue la loro scheda, con il verbale nella issue e senza pull request.

3. Se l'agente risponde che il pacchetto non è pronto, è normale: vuol dire che
   aspetta un merge (una dipendenza o i suoi riferimenti). Riprovi dopo. In
   Tecnigrafo, per sapere che cosa aspetta, e per non avviarlo a vuoto, guarda
   prima *Ready* e *Blocked* di `scripts/dipendenze.py <tappa>` (A4).

Gli agenti fanno le prove locali con `scripts/controlla.sh` (AGENTS.md,
"Comandi"), aspettano la CI con `scripts/ci-attendi.sh` e, se è rossa, ne leggono
la causa con `scripts/ci-errori.sh` (AGENTS.md, "Quando fermarsi"). Una pull
request di soli documenti, commenti o casi non si compila in locale (AGENTS.md,
"Prima di dichiarare il lavoro finito"). Per te non cambia niente: conta solo la
CI verde della pull request.

### B9. Seconda opinione (chi ha scritto i riferimenti)

Una pull request di lavoro con la CI verde la rivede l'agente che ha scritto i
riferimenti del pacchetto: Codex le pull request di Claude, Claude quelle di
Codex. Le pull request in fascia media che toccano parti delicate hanno una
revisione mirata in fascia forte. In Tecnigrafo la revisione la chiede la
catena: l'esecutore passa la pull request al revisore con `scripts/passa.sh`,
fino a tre giri, e tu la trovi con `pronta`, o con `decisione` se serve una
tua scelta ([agenti/catena.md](agenti/catena.md), "Revisione"). In
solid-space lo stesso, con la sua catena. Leggi i verbali prima di unire.

### B10. Un riferimento contestato

Un agente di lavoro che trova un caso di verifica sbagliato si ferma e lo scrive
nella issue del pacchetto (AGENTS.md, "Modalità di controllo e riferimenti").
Leggi il suo commento: se ha torto, rispondi nella issue e fallo continuare. Se
ha ragione, o se non sai decidere, avvia l'agente che ha scritto i riferimenti
(A2) e scrivi:

```text
Lavora sul repository Matleyx78/<repository>. Leggi AGENTS.md e seguilo alla
lettera. Leggi i commenti della issue #<numero>: l'agente che lavora al
pacchetto segnala un errore nei riferimenti della pull request #<numero>. Se ha
ragione, correggi i riferimenti; altrimenti spiega il perché in poche righe in
un commento della issue.
```

Quando i riferimenti corretti sono uniti, il pacchetto di lavoro si riprende con
la frase di B8.

Nella catena l'agente di lavoro mette `decisione` e lascia la riga per chi ha
scritto i riferimenti, da scrivere nella issue `[X.Y-RTN]`: se ha ragione,
scrivi lì la decisione; i riferimenti corretti portano
`Avvia dopo il merge: #<pacchetto>` e, al merge, il pacchetto riparte da solo.
Se ha torto, scrivi la decisione nella issue del pacchetto, con il suo nome.

### B10a. Un agente si ferma su un buco (tu, poi Claude e Codex)

Un agente si ferma **solo per un buco visibile**, anche nelle schede
([agenti/pacchetto.md](agenti/pacchetto.md), "Buchi visibili e no"; ADR 0013 di
solid-space, punto 3). Si ferma prima di scrivere codice o casi e scrive nella
issue del suo pacchetto i buchi, ciascuno con un esempio e le scelte possibili.
Un buco non visibile invece non lo ferma: lo sceglie chi implementa, lo scrive
nella scheda o nel commento dell'interfaccia, lo fissa con un test e lo segnala
nella pull request. Tu lo leggi al merge (A3).

Succederà ancora: la revisione delle interfacce riduce i buchi, non li elimina,
e una decisione scritta come regola breve può aprirne di nuovi (B10 e B11 della
#464 hanno aperto due dei quattro buchi di P22 nella #373). Per i buchi
visibili, ogni volta:

1. **Smista.** Per ogni buco: sta nella **scheda** (il contratto di solid-space
   determina la risposta, Tecnigrafo no), nel **contratto** (manca anche in
   solid-space) o **non si sa**. Un buco che non si sa lo smisti tu, in chat
   con Claude, prima di decidere. I buchi nel contratto prendono la strada di
   C (issue `contratto` in solid-space); gli altri restano qui.
2. **Decidi** nella issue del pacchetto, un buco per commento, scegliendo una
   delle uscite scritte dall'agente (A, B, …) o scrivendone una con lo stesso
   esempio. Se una scelta dipende da AutoCAD, la prova a mano si fa **prima**
   di decidere ([dxf-di-prova.md](tappe/0.7/dxf-di-prova.md)).
3. **Una sola pull request di correzione.** La scrive l'agente che si era
   fermato, quando riparte dalla tua decisione, come dice
   [agenti/catena.md](agenti/catena.md), "Ripresa dopo una decisione":
   `docs/DECISIONI.md`, le schede che usano le interfacce corrette, la riga
   Corretto: degli ADR se il loro testo cambia e Modifiche al piano; ogni
   decisione va nella scheda con il suo esempio e la risposta scelta, in "Test
   richiesti". La descrizione comincia con **Revisione della correzione: da
   fare** e le regole che cambiano. La pull request di un pacchetto non chiude
   la sua issue e porta `Avvia dopo il merge: #<pacchetto>`; quella di una
   **revisione delle interfacce** porta `Closes #<issue della revisione>`. Se
   un buco va in solid-space, la pull request lo scrive nella scheda ("Dipende
   da") e il pacchetto aspetta anche la issue `contratto`.
4. **Rilettura con la lista.** L'agente la passa all'altro, che la rilegge
   sulle sole regole nuove o corrette ([agenti/revisione.md](agenti/revisione.md),
   "Le correzioni delle schede si rivedono"). Se il verbale apre buchi visibili
   nuovi, la trovi con `decisione` e torni al passo 2 sulla stessa pull
   request; altrimenti la trovi con `pronta`.
5. **Unisci** (A3). Se una decisione cambia una risposta che si vede con una
   domanda del catalogo ([verifica/domande.md](verifica/domande.md)), apri una
   issue di riferimenti con la lettera dopo il numero (`[X.Y-R<N>b]`, di chi ha
   scritto i riferimenti del pacchetto) e
   aggiungila in "Dipende da" del pacchetto; altrimenti bastano i test della
   scheda.
6. **Il pacchetto riparte da solo** al merge, con la riga
   `Avvia dopo il merge`.

Tu scrivi solo le decisioni (passo 2), **sempre nella issue** indicata, con la
riga che l'agente ti ha lasciato: i passi 3–6 li fa la catena, senza frasi
dalla chat ([DECISIONI.md](DECISIONI.md), 2026-11-28). Lo smistamento in chat
con Claude (passo 1) resta possibile, ma finisce con la decisione scritta nella
issue.

### B11. Unire i pacchetti

Ogni pull request si unisce come in A3. In più, durante una tappa:

1. **Avvia ciò che il merge ha sbloccato.** In Tecnigrafo partono da sole le
   issue delle righe `Avvia dopo il merge: #N` e quelle che il merge libera
   (le righe "Dipende da" e "Riferimenti" ora tutte chiuse), fino a 8 catene
   aperte ([agenti/catena.md](agenti/catena.md), "Dopo il merge"). Quelle oltre
   il limite te le scrive *Dopo il merge* nella pull request unita: partono da
   sole quando c'è posto (*Liberati*), o le avvii tu con
   `scripts/avvia.sh <numero>`, guardando *Ready* di
   `scripts/dipendenze.py <tappa>`. In solid-space le issue delle righe
   `Avvia dopo il merge` partono da sole come qui; le altre sbloccate le avvii
   con un commento (A2a) o con `scripts/avvia.sh` di solid-space.
2. **Quando unisci un pacchetto di solid-space**, la sua pull request elenca
   nella riga «Sblocca:» le issue di Tecnigrafo che aspettavano proprio quel
   pacchetto: possono partire subito, senza aspettare la fine della tappa di
   solid-space. La riga «Sblocca:» è un promemoria scritto a mano: fa fede
   "Dipende da" della issue di Tecnigrafo. Nella cartella di Tecnigrafo lancia
   `scripts/dipendenze.py <tappa> --applica`: elenca sotto «Ready» le issue
   che possono partire, e con `s` le sposta da *Bloccato* a *Da fare* nel
   Project. Non chiudere la richiesta anche se tutti i suoi pacchetti sono
   uniti: si chiude al punto 3.
   La riga «Sottomodulo di solid-space» della issue la scrive il workflow
   *Submodule commit* (A4): lancialo a mano dopo il merge, se l'agente deve
   partire subito.
3. **Quando unisci il pacchetto di Tecnigrafo che usa il pezzo nuovo**, il
   sottomodulo deve stare al commit della riga «Sottomodulo di solid-space»
   della sua issue, o a uno successivo di `main` di solid-space (ADR 0030, punto
   9). Lo controlla il lavoro *Submodule pointer (ADR 0030)* della CI: fallisce,
   dicendo perché, se il puntatore non è su `main` di solid-space, se è
   precedente al commit della riga, o se la issue non ha la riga (allora lancia
   *Submodule commit* e rilancia il lavoro). Ogni issue chiusa deve avere la
   sua riga. Una tua pull request senza issue da chiudere controlla solo che il
   commit sia su `main`. Il controllo legge i `Closes #N` della descrizione,
   quindi la CI riparte, tutta, anche quando la descrizione cambia. Se il pacchetto è
   l'ultimo della colonna «Si chiude con» di una richiesta (piano, sezione 5,
   «Richieste a solid-space»), controlla il «quando è soddisfatta»
   della richiesta e chiudi la sua issue in solid-space. `scripts/dipendenze.py
   <tappa>` lo segnala sotto «To check».

Ripeti B7–B11 finché nel milestone non restano issue aperte.

### B12. Chiudere le tappe

Si chiude prima la tappa di solid-space, se c'è, poi quella di Tecnigrafo.
Prima di cominciare, `scripts/dipendenze.py <tappa>` di Tecnigrafo (A4) non deve
avere niente in *To fix* né in *To check*: le richieste della tappa sono già
chiuse.

Se una tappa con il numero minore, su un'altra linea, non è ancora pubblicata,
questa aspetta: le versioni si pubblicano in ordine di numero
([ROADMAP.md](ROADMAP.md), "Chiudere una tappa"). Intanto la linea può passare
alla pausa (B13) e alla tappa dopo.

Le regole di metodo non cambiano durante una tappa, salvo un vero blocco: un
lavoro che non può andare avanti con le regole attuali, e lo stabilisci tu.
Durante la tappa le proposte si raccolgono in una issue per tappa, «[X.Y]
Proposte di metodo», con l'etichetta `proposta`, e si decidono nella pausa dopo
la chiusura (B13; [DECISIONI.md](DECISIONI.md), 2026-11-03 e 2026-11-07).

1. Avvia Codex, in fascia leggera (A2), e scrivi:

   ```text
   Lavora sul repository Matleyx78/<repository>. Leggi AGENTS.md. Tutte le issue
   del milestone v<tappa> sono chiuse: prepara la pull request di chiusura della
   tappa come descritto in docs/LAVORO-IN-PARALLELO.md, "Chiudere la tappa", sul
   ramo docs/chiusura-<tappa>, e alla fine fai il passaggio di
   docs/agenti/catena.md (l'etichetta pronta).
   ```

2. Leggi la pull request: per ogni criterio di chiusura deve esserci la prova (un
   caso di verifica o un test), oppure "da provare a mano". In Tecnigrafo
   controlla anche che `project(... VERSION <tappa>.0)` nel `CMakeLists.txt`
   principale sia aggiornato (`VERSION <tappa>` per una tappa con tre numeri,
   come `0.8.1`) e che `third_party/solid-space` punti al tag della versione
   di solid-space appena pubblicata, se la tappa gemella c'è
   ([DECISIONI.md](DECISIONI.md), 2026-11-21).
3. Fai la **prova manuale** descritta nelle note di rilascio (per Tecnigrafo su
   Windows e su Linux) e scrivi l'esito nella tabella. Puoi chiedere all'agente
   di compilarla per te, dandogli gli esiti.
4. Unisci (A3).
5. Nel terminale, nella cartella del repository:

   ```sh
   git checkout main && git pull
   git tag -a v<tappa>.0 -m "<Tecnigrafo o solid-space> <tappa>.0"
   git push origin v<tappa>.0
   ```

   Per una tappa con tre numeri il tag è la tappa stessa, senza `.0`:
   `v0.8.1`, come per `v0.7.5`.

6. Su GitHub: **Releases** → **Draft a new release** → scegli il tag
   `v<tappa>.0` (o `v<tappa>` per tre numeri) → copia nel testo le note di `docs/rilasci/<tappa>.md` →
   **Publish release**.
7. Solo per solid-space: le richieste della tappa dovrebbero essere già chiuse
   (B11, punto 3). Per quelle ancora aperte controlla dal lato di Tecnigrafo il
   «quando è soddisfatta» e chiudile, oppure scrivi nella issue che cosa manca.
8. Passa alla pausa (B13), e solo dopo a B1 per la tappa successiva di
   Tecnigrafo. Se ha già richieste valutate, prepara anche la sua tappa di
   solid-space (B5); altrimenti solid-space aspetta le prossime richieste (B2).

### B13. La pausa tra le tappe

Chiusa una tappa (con la sua gemella, se c'è), la **sua linea è ferma** (nessun
pacchetto aperto, nessun agente al lavoro) e si ragiona prima di ripartire. Solo
quando tutto è deciso e sistemato si apre la tappa successiva della linea (B1).
Le altre linee continuano a lavorare: una regola di metodo che cambia vale anche
per loro, quindi gli agenti la trovano al prossimo avvio.

1. Apri una chat con Claude nel progetto e scrivi:

   ```text
   Le tappe sono chiuse. Analizza tutte le issue aperte dei due repository con
   l'etichetta idea e le issue «Proposte di metodo» e «Documenti da
   sistemare»: per ognuna dimmi se è già decisa e come, oppure che cosa resta
   da decidere.
   ```

2. Decidi, issue per issue: un'idea entra nella prossima tappa, resta per dopo
   o si scarta; ogni proposta di metodo si applica o si scarta, con il motivo;
   ogni correzione dei documenti si fa.
3. Claude apre, in ciascun repository, una pull request di soli documenti che
   registra le decisioni in `docs/DECISIONI.md`, applica le regole di metodo
   (lo stesso testo nei due repository per le voci comuni), corregge i
   documenti, prepara la scheda della tappa successiva e chiude con
   `Closes #N` le issue esaurite; per le altre scrive un commento con la
   decisione.
4. Leggila, falla correggere se serve e uniscila (A3).
5. Passa a B1.

---

## C. Se qualcosa va storto

| Cosa succede | Cosa fai |
|---|---|
| La CI è rossa | Non unire. Scrivi all'agente: `La CI della pull request #<numero> è rossa: leggi l'errore e correggi.` |
| Fallisce *Reference separation* | La pull request mescola riferimenti e codice. Scrivi all'agente: `Dividi la pull request #<numero> in due, come chiede ADR <0011 in Tecnigrafo, 0004 in solid-space>.` |
| Un agente dice che un riferimento è sbagliato | B10. |
| Conflitto con `main` | Scrivi all'agente di quella pull request: `Aggiorna la pull request #<numero> con main e risolvi i conflitti.` |
| Una issue ha `AA-Presa in carico` ma nessuno ci lavora più | Togli l'etichetta a mano e riavvia l'agente. |
| Una issue o pull request ha `ferma` | A2a, "Che cosa ti torna". |
| La catena non parte dopo un commento o un merge | Guarda *Actions* (*Claude*, *Dopo il merge*) e, per Codex, i lavori sul suo sito: la causa più comune è la quota di Codex, o una issue che aspetta ancora un'altra (lo dice il log di *Dopo il merge*). Riavvia con un commento (A2a). |
| Con la macchina accesa, un commento o un merge non avvia niente | A2b: controlla `MOTORE_CATENA`, che il commento cominci con le parole giuste e sia nella issue, e la issue «Stato della macchina». In *Actions* guarda il workflow che doveva mandare il lavoro: la causa può essere un token scaduto. |
| C'è la issue «Macchina ferma» | La macchina è spenta o non raggiunge GitHub: riaccendila o controlla i suoi runner (docs/MACCHINA.md, A2b). I lavori ripartono da soli; se deve restare spenta, torna a `github` (A2b, "Accendere e spegnere"). |
| Un agente non risponde da 14 giorni | Il pacchetto torna libero: cambi l'etichetta `agente:…` e lo assegni a un altro. |
| Arriva una pull request fuori pacchetto, fuori tappa o con la CI rossa da chi contribuisce | Chiudila con un rimando a `CONTRIBUTING.md`, senza discutere il codice ([ROADMAP.md](ROADMAP.md), "Cosa si può fare fuori dalla tappa aperta"). |
| Un agente di Tecnigrafo si ferma e scrive il testo di una richiesta a solid-space nella issue | Leggi il testo. Se serve davvero, aprila in solid-space come in B2 (lo script legge quel testo così com'è, salvato in un file), e annota la modifica nel piano in "Modifiche al piano"; il pacchetto aspetta valutazione e revisione del contratto (B3, B3a, B4). Se non serve, rispondi nella issue e fallo continuare. |
| Un riferimento di Tecnigrafo e l'archivio dei casi di solid-space non concordano | Apri una issue in solid-space con i due valori: decide l'archivio (ADR 0030, punto 14; in solid-space, `tests/corpus/README.md`, "Disaccordi con Tecnigrafo"). Se è sbagliato l'archivio, lo corregge un pacchetto di riferimenti di solid-space; se è sbagliato il riferimento, un pacchetto di riferimenti di Tecnigrafo. |
| Il controllo automatico ha commentato una richiesta di solid-space | Completa la issue come dice il commento (B2). Il commento si aggiorna da solo a ogni modifica; non decide nulla, quindi puoi anche ignorarlo se il riferimento che segnala è voluto. |
| Un agente di Tecnigrafo trova un buco visibile nel contratto di solid-space | Si ferma prima di scrivere codice o casi e scrive nella issue del suo pacchetto il testo della issue `contratto`: che cosa manca, un esempio con i dati, le scelte possibili, titolo con il nome dell'intestazione. La apri tu in solid-space e decidi lì; finché è aperta non parte nessun pacchetto che usa quell'intestazione. Fai applicare la decisione in solid-space e aggiorna le schede di Tecnigrafo interessate (B10a, passi 3–5); poi fai riprendere il pacchetto (AGENTS.md, "Se serve qualcosa a solid-space"). Per un buco non visibile l'agente non si ferma (B10a). |
| Un agente di Tecnigrafo trova un buco visibile nella sua scheda: un'interfaccia di Tecnigrafo che intestazione, ADR e scheda non determinano, mentre il contratto di solid-space sì (come in #359) | B10a: smista i buchi, decidi nella issue, fai scrivere a Claude una sola pull request di correzione con **Revisione della correzione: da fare**, falla rileggere con la lista a Codex, uniscila e fai riprendere il pacchetto. Nessuna issue in solid-space, salvo per i buchi che risultano nel contratto. Un buco non visibile non lo ferma: lo sceglie chi implementa, lo scrive, lo fissa con un test e lo segnala nella pull request, e tu lo leggi al merge (B10a). |
| Serve cambiare un'intestazione di solid-space già accettata come contratto | Apri in solid-space una issue con l'etichetta `contratto` che dice che cosa cambia e perché, e guarda quali schede di Tecnigrafo la usano. Decidi tu per i due progetti; se approvi, la scheda del pacchetto che la cambia lo dice esplicitamente, e in Tecnigrafo si aggiornano le schede che la usano (ADR 0007 di solid-space, punto 15). |
| Un agente ha scritto o proposto qualcosa nell'altro repository senza che tu l'abbia chiesto | Non unire e non rispondere. Chiudi la pull request o cancella il commento, e di' all'agente: `La regola "Dove puoi scrivere" di AGENTS.md vieta di scrivere nell'altro repository: spiega cos'è successo.` (A1) |
| `apri-tappa.sh` o `richiesta.sh` dice che il piano o il file non è pronto | Elenca che cosa correggere, riga per riga. Correggi (o fai correggere a Claude) e rilancia: finché non è tutto a posto non scrive nulla. |
| Non sai più a che punto sei | Scrivi `SITUAZIONE GENERALE` in una chat. |
| Non sai cosa fare | Apri una chat con Claude nel progetto e incolla questa riga: `Sono al passo <passo> della guida e succede questo: …` |
