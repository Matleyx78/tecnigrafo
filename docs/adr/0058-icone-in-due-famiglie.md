# ADR 0058: Icone in due famiglie

- **Stato:** Accettato
- **Data:** 2026-11-30
- **Sostituisce:** [ADR 0040](0040-icone-a-ruoli.md), e con esso il tratto
  della voce del 2026-11-10 in [DECISIONI.md](../DECISIONI.md) («Icone a tratto
  da 1 px»), che qui resta com'è

## Contesto

Le 113 icone di oggi seguono l'ADR 0040 e il tratto da 1 px del 2026-11-10:
sono giuste (la geometria la controlla la CI) e nitide, ma povere. Sono solo
contorni, con lo stesso peso dappertutto; la tavolozza ha quattro ruoli, e
fogli, cartelle, dischetti e layer finiscono tutti nel colore del testo; i
punti, di raggio 2,5 sulla griglia da 32, coprono il disegno; il margine di
2 px lascia per il disegno 28 px su 32.

Il responsabile ha raccolto il 2026-11-21 una serie di schermate di AutoCAD
LT come riferimento di **qualità**, non di forme. Misurate sulle schermate (a
scala 100%), le icone di LT stanno sulle stesse due griglie, 32 e 16 px, ma
quelle grandi arrivano fino al bordo. Ciò che le rende più curate sono tre
scelte che le regole dell'ADR 0040 vietano: due famiglie (i comandi sulla
geometria a filo sottile, gli oggetti come superfici piene in due toni), accenti
piccoli, e un segno nell'angolo per l'azione su un oggetto.

Il 2026-11-29 e il 2026-11-30 Claude ha disegnato dodici icone di prova con
queste idee, in due giri (il secondo con margine 1 px anche sulla griglia da
32), e poi tutte le 113 icone del programma con le regole di questo ADR. Il
responsabile ha approvato lo stile e il margine. Nessuna forma è presa da LT o
da altri programmi.

## Decisione

### 1. Due famiglie

- **Comandi sulla geometria** (disegno, modifica, quote, snap, aiuti): filo da
  1 px. Ciò che il comando **crea** è `geo`; ciò che c'è già e su cui lavora è
  `esist`; ciò che il comando **toglie** (la parte tagliata da `TRIM`, lo
  spigolo di `FILLET`, la posizione di partenza di `MOVE`) è `cost`
  tratteggiato; raggi, assi e direzioni sono `cost`; i punti che l'utente
  indica sono `pt`. Le figure chiuse che il comando crea hanno una
  **velatura** (`vel`).
- **Oggetti** (file, documenti, layer, blocchi, pannelli, impostazioni):
  superfici piene in due toni, `sup` per la faccia in luce e `omb` per quella
  in ombra, con il contorno nel colore del bordo; l'ambra (`amb`, `ambo`) per
  cartelle, lucchetti, avvertimenti; un **segno** nell'angolo in basso a
  destra per l'azione (punto 5).

### 2. Ruoli: un colore di tratto e uno di riempimento

Ogni elemento ha **uno e un solo** ruolo, scritto come classe, come nell'ADR
0040. Ogni ruolo ha due colori, uno per il tratto e uno per il riempimento,
dati dal **tema**; il file scrive solo `none` o `currentColor`, e `themedIcon`
mette al posto di `currentColor` il colore di tratto del ruolo in `stroke` e
quello di riempimento in `fill`.

| Classe | Uso | Tratto scuro | Riempimento scuro | Tratto chiaro | Riempimento chiaro |
|---|---|---|---|---|---|
| `geo` | geometria che il comando crea; frecce di quota, campioni pieni | `#4dabf7` | `#4dabf7` | `#1971c2` | `#1971c2` |
| `vel` | velatura dentro una figura chiusa che il comando crea | — | `#4dabf7` al 16% | — | `#1971c2` al 12% |
| `pt` | punti che l'utente indica; l'elemento attivo | `#ff922b` | `#ff922b` | `#e8590c` | `#e8590c` |
| `cost` | costruzione: raggi, assi, direzioni, parti tolte | `#7f8996` | `#7f8996` | `#98a1ab` | `#98a1ab` |
| `esist` | oggetti già nel disegno; righe e simboli neutri | `#c5cbd3` | `#c5cbd3` | `#4a525c` | `#4a525c` |
| `sup` | superficie in luce di un oggetto | `#5d6773` | `#e3e7ec` | `#6b7480` | `#ffffff` |
| `omb` | superficie in ombra di un oggetto | `#5d6773` | `#a7b0bb` | `#6b7480` | `#c9d0d8` |
| `amb` | ambra: cartella aperta, lucchetto, avvertimento, matita | `#8a5f14` | `#f5c25a` | `#a06c12` | `#f7cd72` |
| `ambo` | ambra in ombra: il fondo della cartella | `#8a5f14` | `#d39a35` | `#a06c12` | `#e1a743` |
| `ok` | segno verde: nuovo, aggiungi, corrente; asse Y | `#37b24d` | `#37b24d` | `#2f9e44` | `#2f9e44` |
| `ko` | segno rosso: elimina; asse X; calamita, puntina, gommino | `#f03e3e` | `#f03e3e` | `#e03131` | `#e03131` |
| `seg` | glifo bianco sopra un segno o una superficie piena | `#ffffff` | `#ffffff` | `#ffffff` | `#ffffff` |
| `fondo` | anello del colore dello sfondo, che stacca un segno dal disegno | sfondo | sfondo | sfondo | sfondo |

`esist` diventa un grigio chiaro (scuro nel tema chiaro) un po' più tenue del
testo, perché geometria e punti risaltino. `fondo` ha il colore del ribbon e
dei pannelli; su uno sfondo un po' diverso (una riga selezionata) l'anello si
vede appena, e va bene così. I valori sono quelli iniziali: li cambia il tema,
non le icone.

### 3. Griglie, margine, tratto

| Griglia | Dove | Margine | Punti (raggio) | Tratto | Tratteggio |
|---|---|---|---|---|---|
| 32 px | pulsanti grandi del ribbon, pagina iniziale | **1 px** | **2** | 1 px | `2 2` |
| 16 px | menu, pulsanti piccoli, barre, pannelli | 1 px | 1,5 | 1 px | `2 2` |

- Il margine scende a 1 px anche sulla griglia da 32: il disegno usa 30 px su
  32. Nel margine non c'è inchiostro, tratto compreso; solo un anello `fondo`
  può arrivare al bordo, perché non è inchiostro ma sfondo.
- Il resto dell'allineamento ai pixel resta quello di
  [ICONE.md](../ICONE.md): linee orizzontali e verticali con la mezzeria in
  `n + 0,5`, cerchi e archi con centro più e meno raggio su un mezzo pixel,
  centro dei punti in `n + 0,5`, riempimenti senza tratto con i lati su pixel
  interi. Fanno eccezione la velatura, che ha la stessa forma del contorno che
  riempie, e i punti da 2 px di raggio, che restano rotondi e quindi sfumati
  sul bordo.
- Le diagonali non sono più obbligate a 45°: si scelgono pulite, a 45° dove
  il disegno lo permette.
- Le due griglie si disegnano a parte, come prima; la 16 semplifica (meno
  frecce, meno tacche, niente velature dove non si vedrebbero).

### 4. Riempimenti ammessi

L'ADR 0040 riempiva solo i punti. Ora si riempiono:

- i **punti** (`pt`), cerchi pieni senza tratto del raggio della griglia;
- le **superfici** degli oggetti (`sup`, `omb`, `amb`, `ambo`), con il loro
  tratto;
- la **velatura** (`vel`) delle figure chiuse create dal comando, senza
  tratto, sotto il contorno `geo`;
- i **segni** (`ok`, `ko`) e i loro anelli `fondo`;
- piccoli elementi pieni di `geo`, `esist` o `seg`: frecce delle quote, righe
  di testo stilizzate, l'etichetta del dischetto, l'iride dell'occhio.

Un foro in una superficie (la squadra) si fa con `fill-rule="evenodd"`.
Restano vietati gradienti, filtri, ombre, trasparenze scritte nel file
(l'unica trasparenza è quella della velatura, che dà il tema).

### 5. Forme che si ripetono

- **Parti tolte:** tratteggio `cost` sulla forma che il comando toglie.
- **Segni dell'azione:** cerchio pieno in basso a destra (sulla 32 centro
  (23,5; 23,5), raggio 6,5; sulla 16 centro (11,5; 11,5), raggio 3,5), con un
  anello `fondo` più largo di 1 px e il glifo `seg`: più verde per nuovo o
  aggiungi, spunta verde per corrente, croce rossa per elimina.
- **Modifica:** una matita in basso a destra, puntata verso il basso a
  sinistra: corpo `amb`, cono `sup`, gommino `ko`.
- **Fogli e dischetti:** foglio `sup` con l'angolo piegato `omb`; dischetto
  `sup` con lo sportello `omb` e l'etichetta `geo` piena.
- **Layer:** fogli visti a 45°, quello in cima `sup` e gli altri `omb`.
- **Quote:** frecce piene `geo`, linee di richiamo `cost`.
- **Testo:** righe stilizzate come barre piene; mai lettere disegnate.

### 6. Che cosa resta dell'ADR 0040

Le icone restano **nostre**, in SVG, con la licenza del progetto, senza forme
copiate da altri programmi o raccolte, nemmeno ridisegnate
([ADR 0009](0009-interfaccia-grafica.md), punto 4): le schermate di LT dicono
il livello di cura, non i disegni. Restano: un ruolo per elemento; nessun
colore nel file; le due griglie disegnate a parte, con i file
`<nome>-32.svg` e `<nome>-16.svg` e la scelta per dimensione logica
(fino a 24 px la 16); gli elementi ammessi; niente testo né lettere; la
**geometria dichiarata** (`data-on`, `data-center-of`) controllata dalla CI
entro 0,1 px; un'icona per ogni comando e ogni variante, nella tappa che lo
aggiunge; ruoli e griglie validi per ogni ambiente.

### 7. Il rifacimento

Tutte le 113 icone si ridisegnano **insieme**, in un pacchetto solo: il
pacchetto di grafica a lato della 0.8.2 ([DECISIONI.md](../DECISIONI.md),
2026-11-21, «Grafica a lato in ogni tappa»). Porta nel repository i disegni, i
gettoni nuovi di `ThemeTokens` (due colori per ruolo), `themedIcon` con il
riempimento per ruolo e l'opacità della velatura, `scripts/icone.py` e
`tests/app/icons_test.cpp` con le regole di questo ADR, e riscrive
[ICONE.md](../ICONE.md). Fino ad allora le icone dei comandi nuovi della 0.8.2
si disegnano con le regole di oggi, e quel pacchetto le porta allo stile nuovo
con le altre. Una bozza completa delle 113 icone, disegnata con queste regole,
esiste già e il pacchetto parte da lì.

### 8. Icone ritoccate nei fuori tappa grafici

L'aspetto delle icone si giudica bene solo dentro l'interfaccia, mentre si
lavora su tutto l'ambiente grafico. Per questo un pacchetto fuori tappa di
grafica ([DECISIONI.md](../DECISIONI.md), 2026-11-21, «Grafica a lato in ogni
tappa») può ritoccare o ridisegnare icone già approvate, comprese quelle di
questo rifacimento, quando il responsabile nelle prove grafiche non le ritiene
adeguate. Non servono una voce nuova in DECISIONI.md né una fermata per
decidere: basta la richiesta del responsabile nel pacchetto.

Il limite sono le regole: un'icona ritoccata resta dentro questo ADR (ruoli,
griglie, margine, allineamento, geometria dichiarata) e passa il controllo
della CI. Cambiare una regola (un ruolo nuovo, un colore di ruolo, il margine,
le griglie) resta un cambio di questo ADR.

Non vale più quindi la regola «le icone approvate non cambiano più; ogni
pacchetto aggiunge le sue» (per esempio nella scheda
[PT37 della 0.8.1](../tappe/0.8.1/PT37-icone-e-voci.md)): un pacchetto di una
tappa aggiunge le icone dei suoi comandi e non tocca le altre, ma i fuori tappa
grafici le possono ritoccare.

## Alternative considerate

- **Tenere lo stile dell'ADR 0040 e ritoccarlo:** punti più piccoli e margine
  1 px migliorano, ma senza superfici gli oggetti restano tutti uguali.
- **Tratto più spesso sulla 32 (1,5 px):** più presenza, ma torna la sfocatura
  che la voce del 2026-11-10 ha tolto.
- **Tutto pieno, senza famiglie:** le icone dei comandi perderebbero la
  leggibilità della geometria (che cosa si crea, che cosa si indica).
- **Una raccolta libera esistente:** già scartata dall'ADR 0009 (stile non
  uniforme, licenze).

## Conseguenze

- I ruoli passano da quattro a tredici e ognuno ha due colori: il tema ha più
  gettoni, il controllo delle icone e i test diventano più articolati.
- Un comando nuovo si disegna sapendo a quale famiglia appartiene; le forme
  che si ripetono (punto 5) rendono le icone nuove simili alle vecchie.
- Il disegno è più grande (30 px su 32): nel ribbon i pulsanti grandi devono
  avere spazio fra loro, da verificare nella prova manuale del pacchetto.
- Il pacchetto del rifacimento è uno solo e grande, ma tocca solo risorse,
  tema, controllo e test, non il comportamento dei comandi.
