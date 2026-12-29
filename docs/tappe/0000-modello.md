# Tappa X.Y — Titolo

- **Stato:** in programma | aperta | chiusa
- **Milestone GitHub:** `vX.Y`
- **Linea:** LN, da L1 a L6 ([LAVORO-IN-PARALLELO.md](../LAVORO-IN-PARALLELO.md), "Le linee")
- **Apertura:** AAAA-MM-GG — **Chiusura:** AAAA-MM-GG

<!--
Una tappa "in programma" compila solo le sezioni 1-4 (la scheda).
All'apertura il responsabile aggiunge le sezioni 5-8 (il piano dettagliato).
-->

## 1. Obiettivo

Cosa sarà possibile fare alla fine della tappa, in una o due frasi, dal punto di
vista di chi usa il programma.

## 2. Confini

**Dentro:** l'elenco esatto di ciò che la tappa realizza.

**Fuori:** ciò che sembra collegato ma appartiene ad altre tappe (indicare quale).

## 3. Criteri di chiusura

Verificabili, uno per riga, con casella da spuntare alla chiusura.

- [ ] …
- [ ] Ogni comando nuovo ha la sua icona e le sue voci di menu, ribbon e barre
      (solo se la tappa aggiunge comandi;
      [LAVORO-IN-PARALLELO.md](../LAVORO-IN-PARALLELO.md), "Comandi
      nell'interfaccia")

## 4. Progetto di massima

Moduli coinvolti, nuove classi principali, ADR da scrivere, rischi, e che cosa
servirà chiedere a solid-space (si dettaglia nella sezione 5).

## 5. Prerequisiti

Tappe chiuse e ADR accettati da cui questa dipende.

### Richieste a solid-space

I bisogni geometrici che spettano al kernel ([ADR 0030](../adr/0030-solid-space-kernel-di-tecnigrafo.md),
punto 2), cercati mentre si prepara il piano e aperti in solid-space con le
regole di [RICHIESTE-A-SOLID-SPACE.md](../RICHIESTE-A-SOLID-SPACE.md). Qui c'è
solo il collegamento: il testo della richiesta sta nella issue di solid-space, e
il suo stato si legge nel Project «Tecnigrafo». Un bisogno emerso durante la
tappa si aggiunge qui e si annota in "Modifiche al piano". Se non ne servono, si
scrive "nessuna" e perché.

| Richiesta | Pacchetti che ne dipendono | Si chiude con |
|---|---|---|
| [Matleyx78/solid-space#…](https://github.com/Matleyx78/solid-space/issues/…) | PT… | PT… |

*Si chiude con* elenca i pacchetti che usano per primi il pezzo nuovo: la
richiesta si chiude quando sono uniti, perché il suo «quando è soddisfatta» si
osserva nella CI di Tecnigrafo ([RICHIESTE-A-SOLID-SPACE.md](../RICHIESTE-A-SOLID-SPACE.md),
"Che cosa succede dopo").

Un piano con richieste si scrive **in due tempi** (ADR 0030, punto 13):

1. subito, le schede dei pacchetti che non dipendono da solid-space; i pacchetti
   che ne dipendono hanno una riga nella tabella, con «scheda dopo il contratto»
   al posto del link, e stanno dopo gli altri;
2. dopo che la issue `[X.Y-CS]` (prima della 0.8, `[X.Y-C]`) di revisione del
   contratto in solid-space è chiusa, le loro schede, scritte sulle intestazioni accettate e riviste
   ([CONTRATTI.md di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/CONTRATTI.md)).
   La revisione parte appena le valutazioni sono accettate, anche con la tappa
   in preparazione. Ogni scheda dice quali intestazioni usa, il commit del
   contratto da cui parte e, se il pacchetto sposta il sottomodulo, a quale
   pacchetto di solid-space (ADR 0030, punto 9). Le schede che introducono tipi
   o funzioni nuove in `core` passano poi la revisione delle interfacce
   (sezione 6).

In "Dipende da" questi pacchetti citano la richiesta (`Matleyx78/solid-space#N`)
finché la tappa di solid-space non ha i suoi pacchetti, poi il pacchetto di
solid-space che serve. I loro riferimenti prendono i valori geometrici
dall'archivio dei casi di solid-space, citando il caso (ADR 0030, punto 14), e
verificano facciata e comandi.

## 6. Pacchetti di lavoro

Dalla tappa 0.8 si usano `PT`/`RT`/`CT` in Tecnigrafo e `PS`/`RS`/`CS`
in solid-space; fino alla 0.7.5 restano `P`/`R`/`C`, senza rinominare nulla.
I rami seguono: `pt0.8-05-…` e `rt0.8-05-…`.

Ogni pacchetto è **una pull request**. I pacchetti senza dipendenze tra loro si
possono fare in parallelo; due pacchetti che toccano gli stessi file sono legati
da "Dipende da" ([LAVORO-IN-PARALLELO.md](../LAVORO-IN-PARALLELO.md),
"Preparare il piano").

Un pacchetto che cambia il comportamento del programma ha anche un pacchetto di
riferimenti `RTN`, scritto da un altro agente e unito prima del lavoro
(ADR 0011). La sua issue si cita in "Dipende da".

**Revisione delle interfacce.** Le schede che introducono tipi o funzioni nuove
in `core` si controllano, prima che i loro pacchetti partano, con la lista di
[CONTRATTI.md di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/CONTRATTI.md)
(punti 1–11, compresi il 10, scelte libere entro un errore, e l'11, che cosa
arriva al chiamante), sulle interfacce che la scheda scrive e su come passa i
risultati da una funzione all'altra. Lo fa un pacchetto di revisione nella
tabella, prima dei pacchetti che rivede, che lo citano in "Dipende da":
difficoltà impegnativa, fascia forte, impegno alto, di un agente diverso da chi
ha scritto le schede (di norma Codex, perché le schede le scrive Claude con il
responsabile); riferimenti: non servono, è una revisione di documenti. Il
verbale sta nella sua issue; i buchi li decide il responsabile in
[DECISIONI.md](../DECISIONI.md), e una pull request li applica alle schede e
chiude la issue. Senza buchi, la chiude il responsabile dopo il verbale. Le
schede dei pacchetti che usano il contratto si rivedono dopo che sono scritte
(sezione 5, secondo tempo). Esempio: [0.7-P25](0.7/P25-revisione-interfacce.md).

Dalla tappa 0.5 questa sezione contiene **solo la tabella**: ogni pacchetto ha
una sua **scheda** in `docs/tappe/X.Y/PTN-<nome>.md` (modello in
[0000-pacchetto.md](0000-pacchetto.md)), e la sua issue la cita. Così un agente
legge la scheda del suo pacchetto e non tutto il piano. Le regole per dividere
il lavoro sono in [LAVORO-IN-PARALLELO.md](../LAVORO-IN-PARALLELO.md), sezione
"Preparare il piano".

| Pacchetto | Scheda | Issue | Dipende da | Riferimenti | Difficoltà | Agente | Modello | Impegno |
|---|---|---|---|---|---|---|---|---|
| PT1 Titolo | [PT1](X.Y/PT1-nome.md) | #… | — | RT1 (codex) / non servono: motivo | facile / media / impegnativa | claude / codex | leggero / medio / forte | basso / medio / alto |

L'**ordine delle righe** è l'ordine in cui gli agenti prendono "il prossimo
pacchetto" (AGENTS.md). Le issue di riferimenti `[X.Y-RTN]` hanno una riga
ciascuna, prima del loro pacchetto di lavoro; i riferimenti di un pacchetto li
scrive l'altro agente, che poi ne rivede la pull request (Codex per i pacchetti
di Claude, Claude per quelli di Codex).

**Onde.** Le righe si raggruppano in onde di pacchetti indipendenti, fino a
**8** per onda come obiettivo, senza obbligo. L'**onda 0** contiene gli
strumenti di verifica che le prove a secco hanno trovato mancanti (direttive,
domande, estensioni dell'oracolo) e i **pacchetti trasversali**, quelli che
cambiano righe che tutti i rapporti contengono: tutti e due vanno in testa, e
gli RT che li usano li citano in "Dipende da". Un trasversale in coda solo con
il motivo e l'elenco dei casi da aggiornare, qui sotto la tabella; mai in mezzo
([LAVORO-IN-PARALLELO.md](../LAVORO-IN-PARALLELO.md), "Preparare il piano").

**Motivi, sotto la tabella.** Una riga per ogni pacchetto che resta
impegnativo (perché la fascia forte serve lì) e una per ogni divisione (supera
la misura; toglie una parte da una catena di file comuni o da un'attesa di
solid-space; separa le decisioni dal codice). Regole in
[LAVORO-IN-PARALLELO.md](../LAVORO-IN-PARALLELO.md), «Pacchetti leggeri» e
«Modello e impegno».

La tabella la legge `scripts/apri-tappa.sh`, che crea le issue all'apertura
(GUIDA-RESPONSABILE.md, B6), quindi segue queste regole: le colonne con questi
nomi; la prima cella comincia con `PTN` o `RTN` seguito dal titolo della issue; la
scheda è un link a un file che esiste, oppure un testo (per esempio «scheda dopo
il contratto») se non c'è ancora; la colonna Agente contiene solo il nome
dell'etichetta `agente:…` (`claude`, `codex`), mai il
modello tra parentesi, che si dice nella colonna Modello; "Dipende da" elenca,
separati da virgole, pacchetti delle righe precedenti (`PT3`, `RT3`), issue di
Tecnigrafo (`#12`) o di altri repository (`Matleyx78/solid-space#20`), oppure
`—`, e mai una pull request: al suo posto la issue che chiude, perché GitHub non
accetta una issue «bloccata da» una pull request; la colonna Issue resta `#…` finché lo script non ci scrive il numero.

**File comuni.** I file che più pacchetti toccano nello stesso periodo (di norma
i `CMakeLists.txt` e i registri come `builtin_commands.cpp`): ognuno aggiunge
solo le sue righe, in ordine alfabetico, e chi arriva dopo si aggiorna. Si
elencano qui e si ripetono nelle schede che li toccano.

## 7. Prova manuale

Passi da eseguire a mano su ogni sistema operativo prima della chiusura.

## 8. Modifiche al piano

Cambiamenti decisi durante la tappa, con data e motivo.
