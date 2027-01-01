# Roadmap

Tecnigrafo cresce per **tappe**. Ogni tappa ha un obiettivo, dei confini precisi e
dei criteri di chiusura verificabili. Le tappe si percorrono per **linee**
([LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md), "Le linee"): in ogni linea una
alla volta, in ordine, e la successiva si apre solo quando la precedente della
stessa linea è chiusa, salvo le eccezioni di "Aprire una tappa".

Le tappe le definisce e le pubblica il responsabile del progetto. Chi contribuisce
lavora **solo** sui pacchetti di lavoro di una tappa aperta.

## Stato

| Tappa | Versione | Obiettivo | Stato | Documento |
|---|---|---|---|---|
| 1 | 0.1 | Fondamenta: architettura, CI, polilinee, vista navigabile | **chiusa** | [0.1](tappe/0.1-fondamenta.md) |
| 2 | 0.2 | Riga di comando, primo comando di disegno, annullamento | **chiusa** | [0.2](tappe/0.2-comandi-e-annullamento.md) |
| 3 | 0.3 | Selezione, cancellazione, snap e orto | **chiusa** | [0.3](tappe/0.3-selezione-e-snap.md) |
| 4 | 0.4 | Entità base: linea, cerchio, arco, testo | **chiusa** | [0.4](tappe/0.4-entita-base.md) |
| 5 | 0.5 | File: formato nativo e DXF | **chiusa** | [0.5](tappe/0.5-file-e-dxf.md) |
| 6 | 0.6 | Layer, colori, tipi di linea, proprietà; impianto dell'interfaccia; descrizione dei comandi e server MCP di sviluppo | **chiusa** | [0.6](tappe/0.6-layer-e-proprieta.md) |
| 7 | 0.7 | Comandi di modifica | **chiusa** | [0.7](tappe/0.7-modifiche.md) |
| 7.5 | 0.7.5 | Correzione di rotta: CI e metodo, interfaccia rifatta e pronta per gli ambienti, basi della 0.8 e del 3D | **chiusa** | [0.7.5](tappe/0.7.5-correzione-di-rotta.md) |
| 8 | 0.8 | Quote, retini, blocchi; canale MCP per l'assistente IA dell'utente | **chiusa** | [0.8](tappe/0.8-quote-retini-blocchi.md) |
| 8.1 | 0.8.1 | Completamenti senza richieste al kernel: pannello delle proprietà, `QSELECT` e `-HATCHEDIT` per i tipi della 0.8 (#913); comandi degli attributi (`-ATTDEF`, `ATTREQ`, `-ATTEDIT`, `ATTSYNC`, `BATTMAN`, `ATTDISP`); editor del testo con i formati e `TEXTEDIT` (#662); griglia, snap alla griglia e icona dell'UCS, anche dal DXF (#664); snap *Vicino*, *Prolungamento* e *Parallelo* (#665); segno sul grip del vertice corrente scorso con *Current Vertex* nel pannello Proprietà (#799); selezione *Last* e *Previous*; calamita degli snap; prefisso `#` con l'immissione dinamica; contorni evidenziati in `-HATCH`; alias brevi di AutoCAD; `ELLIPSE` nel manuale; `RECTANG` e `POLYGON` | **chiusa** | [0.8.1](tappe/0.8.1-completamenti.md) |
| 8.2 | 0.8.2 | Curve, con la tappa gemella di solid-space: `SPLINE` completa come AutoCAD (#888), ellissi in `TRIM`, `EXTEND`, `OFFSET`, `FILLET` e `JOIN` (#663), `BREAK` e `LENGTHEN` | **chiusa** | [0.8.2](tappe/0.8.2-curve.md) |
| 8.3 | 0.8.3 | DWG in lettura (#1075): DWG 2010, 2013 e 2018 in `OPEN` e `-INSERT`, con gli oggetti non decodificati conservati come bit; codec ibrido dopo l'analisi di ACadSharp e LibreDWG (#1082) | **chiusa** | [0.8.3](tappe/0.8.3-dwg-lettura.md) |
| 8.4 | 0.8.4 | DWG in scrittura (#1075): `SAVE`, `QSAVE` e `SAVEAS` in DWG, avvisi di perdita, controllo con AutoCAD 2021 e sigillo dei file accettati | **aperta** | [0.8.4](tappe/0.8.4-dwg-scrittura.md) |
| 8.5 | 0.8.5 | Blocchi e simboli: finestre di `BLOCK` e `INSERT` con la libreria di simboli, editor dei blocchi (`BEDIT`, `BCLOSE`), `WBLOCK`, `PURGE` e `RENAME` (#919); tipi di linea e larghezze continui negli inserimenti stirati (#762); Tecnifont, il font con i simboli del disegno tecnico (#1011); contorni dei retini con ellissi e spline, dalla 0.8.2, con la tappa gemella di solid-space, aperta in anticipo durante la 0.8.3 e chiusa insieme alla 0.8.5 (DECISIONI.md, 2026-12-12) | in programma | [0.8.5](tappe/0.8.5-blocchi.md) |
| 8.6 | 0.8.6 | Comandi mancanti: i 18 comandi assenti dal catalogo di parità, `STRETCH`, `ARRAY`, `MATCHPROP`, `ALIGN`, `DIST`, `AREA`, `ID`, `LIST`, `ZOOM`, `PAN`, `REGEN`, `POINT`, `XLINE`, `RAY`, `DIVIDE`, `MEASURE`, `DONUT` e `REVCLOUD`; sulla linea L3, insieme alle tappe del DWG (DECISIONI.md, 2026-12-29) | **aperta** | [0.8.6](tappe/0.8.6-comandi-mancanti.md) |
| 9 | 0.9 | Stampa, PDF, traduzioni, installatori | in programma | [0.9](tappe/0.9-stampa-e-distribuzione.md) |
| 10 | 1.0 | Stabilità e prestazioni: CAD 2D per lavoro reale | in programma | [1.0](tappe/1.0-stabilita.md) |
| — | 2.0 | tecnimech, fetta sottile: un profilo, un'estrusione, la vista 3D, la scelta di una faccia che resiste alle modifiche, salva e riapri; fuori dal programma rilasciato | in programma | [2.0](tappe/2.0-parte-e-vista-3d.md) |
| — | 3.0 | tecnischema, la prima tappa: il modello degli schemi, fuori dal programma rilasciato | in preparazione | [3.0](tappe/3.0-modello-degli-schemi.md) |
| — | 2.1–2.6 | tecnimech: schizzi vincolati, lavorare il pezzo, finiture, tavole della parte, assiemi, tavole d'assieme e prova finale | da definire | [2.x](tappe/2.x-modellatore-3d.md) |

## Regole delle tappe

### Stati

- **In programma**: esiste una *scheda* con obiettivo, confini, criteri di chiusura
  e progetto di massima. Non si scrive codice.
- **In preparazione**: il *piano dettagliato* è scritto, ma ADR, milestone e issue
  non sono ancora pubblicati. Si può discutere il piano, non si scrive codice.
- **Aperta**: il piano dettagliato è pubblicato, con il milestone su GitHub e una
  issue per ogni pacchetto di lavoro. Si lavora solo sulle tappe aperte, al più
  una per linea.
- **Chiusa**: tutti i criteri di chiusura sono verificati, la versione è pubblicata
  con le note di rilascio. Il documento della tappa diventa storia e non si modifica.

### Aprire una tappa

Solo il responsabile apre una tappa, e solo dopo aver chiuso la precedente della
stessa linea, o quando la sua chiusura aspetta soltanto un'altra tappa ("Chiudere una
tappa", punto 4; per solid-space,
[ADR 0028 di solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/adr/0028-linee.md),
punto 3, e DECISIONI.md, 2026-12-31, «Quando si libera la linea di una tappa gemella»):

1. trasforma la scheda in piano dettagliato, partendo da
   [tappe/0000-modello.md](tappe/0000-modello.md);
2. scrive e accetta gli ADR che la tappa richiede;
3. crea su GitHub il milestone `vX.Y`, una issue per ogni pacchetto di lavoro,
   con le etichette `tappa-X.Y`, `pacchetto`, la difficoltà, l'agente e la
   linea, e una
   issue `[X.Y-RN]` con l'etichetta `riferimenti` per ogni pacchetto che ha
   riferimenti (ADR 0011, [LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md));
4. aggiorna la tabella qui sopra.

I punti 3 e 4 li fa `scripts/apri-tappa.sh X.Y`, dalla tabella dei pacchetti
del piano ([GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md), B6). Se la tappa
chiede qualcosa a solid-space, si apre insieme a lei la tappa corrispondente di
solid-space, e le due avanzano insieme
([ADR 0030](adr/0030-solid-space-kernel-di-tecnigrafo.md), punto 13).

### Chiudere una tappa

1. Tutti i pacchetti sono uniti e tutti i criteri di chiusura sono verificati, uno
   per uno, e spuntati nel documento della tappa. Lo fa la pull request di
   chiusura, che aggiorna il [catalogo di parità](parita/comandi.md) e prepara
   anche le note di rilascio
   ([LAVORO-IN-PARALLELO.md](LAVORO-IN-PARALLELO.md), "Chiudere la tappa").
2. La CI è verde sui due sistemi garantiti: su Windows e Linux il programma si
   compila senza avvisi e tutti i test automatici passano.
3. La prova manuale descritta nel documento è stata eseguita su Windows e Linux.
   macOS non è garantito: non si prova, e un difetto che si vede solo lì non
   blocca la chiusura ([ADR 0065](adr/0065-piattaforme-garantite.md)).
   Per le sottotappe 0.8.x la prova si fa una volta sola, al termine di tutte
   ([DECISIONI.md](DECISIONI.md), 2026-11-28).
4. Si crea il tag `vX.Y.0` con le note di rilascio (`docs/rilasci/X.Y.md`); per
   una tappa con tre numeri il tag è `vX.Y.Z` (come `v0.7.5`). Se la tappa
   gemella di solid-space ha pubblicato una versione, la pull request di
   chiusura porta il sottomodulo al suo tag ([DECISIONI.md](DECISIONI.md),
   2026-11-21).
   Le versioni si pubblicano **in ordine di numero**: se una tappa finisce quando
   una con il numero minore, su un'altra linea, non è ancora pubblicata, la sua
   chiusura (pull request, versione, tag e rilascio) aspetta. Intanto la sua linea
   può aprire la tappa dopo. Le tappe 2.x e 3.x non pubblicano una versione finché il loro modulo non
   entra nel programma ([DECISIONI.md](DECISIONI.md), 2026-12-29).
5. Si aggiorna la tabella. Poi la **pausa tra le tappe**: con la linea ferma, il
   responsabile decide le idee aperte, le proposte di metodo e le correzioni dei
   documenti, che una pull request di soli documenti applica
   ([GUIDA-RESPONSABILE.md](GUIDA-RESPONSABILE.md), B13). Solo dopo si apre la
   tappa successiva della linea; le altre linee non si fermano.

### Cosa si può fare fuori dalla tappa aperta

- Correggere bug delle tappe chiuse e completare: una versione `X.Y.Z`
  contiene correzioni di bug **e completamenti**, cioè parti di funzioni già
  presenti che una tappa ha lasciato fuori esplicitamente, o lacune rispetto ad
  AutoCAD che il responsabile giudica importanti per l'uso reale. Mai funzioni
  di un'area nuova ([DECISIONI.md](DECISIONI.md), 2026-11-18).
- Lavorare sulla grafica **a lato** della tappa aperta: in ogni tappa si può
  aprire un pacchetto fuori tappa che tocca solo l'aspetto dell'interfaccia,
  come [F6](tappe/fuori-tappa/F6-aspetto-dell-interfaccia.md). Corre in
  parallelo ai pacchetti senza fermarli; alla fine si riallinea con `main`,
  porta l'aspetto anche sui comandi nuovi e si unisce una volta sola
  ([DECISIONI.md](DECISIONI.md), 2026-11-21).
- Migliorare documentazione e test.
- Proporre idee per le tappe future, con una issue *Idea*. Le idee si discutono,
  non si implementano: se approvate, il responsabile le inserisce in una scheda.

Nient'altro. Un lavoro fuori da queste categorie viene chiuso senza revisione,
anche se è scritto bene.

### Spostare o cambiare una tappa

Il contenuto di una tappa *in programma* può cambiare con una decisione del
responsabile, registrata in [DECISIONI.md](DECISIONI.md). Il contenuto della tappa *aperta* cambia
solo se un pacchetto si rivela impossibile o sbagliato: si aggiorna il piano e se
ne spiega il motivo nella sezione "Modifiche al piano" del documento della tappa.

## Decisioni

Le decisioni del responsabile che cambiano le regole o le tappe, in ordine di
data, sono in [DECISIONI.md](DECISIONI.md).
