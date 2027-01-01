# Regole numeriche

Le regole su pareggi, riduzioni e soglie che decidono un risultato quando i
numeri sono uguali, quasi uguali o fuori misura. Le ha prese il responsabile
una alla volta, dalla tappa 0.3 in poi, quasi tutte nelle tappe 0.7 e 0.8; qui
sono raccolte in un posto solo ([DECISIONI.md](DECISIONI.md), 2026-11-19, «Le
proposte di metodo della 0.8»).

- **Chi scrive una scheda** che confronta angoli, distanze o candidati rimanda
  alla regola di questo documento che la decide, invece di riscriverla.
- **Chi rivede il piano** controlla che la regola ci sia (punto 5 di
  [agenti/revisione.md](agenti/revisione.md), "Revisione del piano"):
  altrimenti è una [decisione].
- **Una regola nuova** si scrive qui, nella sezione giusta, con il rimando alla
  voce di [DECISIONI.md](DECISIONI.md) o al punto dell'ADR che la decide. Il
  registro resta la storia; questo documento è la regola com'è oggi.
- **Ogni regola vale dove dice la sua fonte**, non oltre: una regola scritta per
  il tracciamento non vale da sé per lo snap. Un caso nuovo che nessuna regola
  copre si tratta come ogni buco di una scheda: se è visibile lo decide il
  responsabile; se non lo è, chi realizza sceglie la risposta più semplice, la
  scrive nella scheda o nel commento dell'interfaccia, la fissa con un test e
  la segnala nella pull request
  ([agenti/pacchetto.md](agenti/pacchetto.md), "Buchi visibili e no").

## 1. Principi

1. **Decisioni esatte, costruzioni entro un errore** (solid-space). Le
   decisioni del kernel (il lato, se e quante volte due curve si incontrano, la
   coincidenza, quale diagnosi e in che ordine) sono esatte; le costruzioni
   (punti, raggi, centri, stazioni, lunghezze, bulge) valgono entro l'errore
   dichiarato, senza promettere quale `double` esce. Restano esatti i valori
   che il contratto copia o fissa per struttura (per esempio il centro
   conservato di un arco spostato, il raggio richiesto, il bulge 0 dei pezzi
   dritti); un valore esatto entro `kMaxCoordinate` non si restituisce oltre
   (se l'arrotondamento lo supererebbe, si restituisce il confine); le costanti
   angolari di `curves.hpp` sono i `double` più vicini ai valori esatti. Tutto
   è deterministico: stesso ingresso, stessi bit su Linux e Windows ([ADR 0013 di
   solid-space](https://github.com/Matleyx78/solid-space/blob/main/docs/adr/0013-esatto-dove-serve.md),
   punto 1).
2. **Le soglie geometriche sono di solid-space.** Tecnigrafo non scrive soglie
   geometriche proprie per le decisioni nuove; dove una decisione di Tecnigrafo
   ne ha bisogno (pezzi degeneri, curva parallela, raccordo degenere,
   coincidenze di `JOIN`) usa la regola delle tolleranze di solid-space per
   l'unità del documento. Le decisioni esatte (si intersecano, da che parte, in
   che ordine) **non la usano mai**
   ([ADR 0036](adr/0036-tolleranze-di-tecnigrafo.md), punti 1 e 2). Le soglie
   che `core` ha già sono nell'ADR 0036, punto 7; le tolleranze in pixel nel
   punto 3.
3. **Fascia.** Quando un esito dipende solo da quale `double` una costruzione
   sceglie entro il suo errore dichiarato, quell'esito è libero dentro la
   **fascia**: l'insieme dei dati per cui due scelte lecite danno esiti diversi.
   Dentro la fascia l'esito resta deterministico, ma il contratto non lo fissa e
   nessun caso lo impone; ogni funzione che ha esiti così scrive la sua fascia
   nel suo commento (ADR 0013 di solid-space, punto 4;
   [agenti/revisione.md](agenti/revisione.md), "La fascia di una soglia").
4. **Dominio in alto.** Le funzioni di `geom2d` rifiutano con `outOfDomain` una
   coordinata, un raggio o il punto m di un segmento curvo di grandezza oltre
   `kMaxCoordinate` (2^50, circa 1.1e15, in valore assoluto: anche `-2^51` è
   fuori), e un `Arc` con `startAngle` o `startAngle + sweep` di grandezza
   oltre `kMaxTrigArgument`, anche se l'angolo finale riportato a un giro
   starebbe entro il limite. Nei controlli di ogni curva `outOfDomain` viene
   dopo `invalidValue` (NaN, infinito, raggio negativo) (`curves.hpp`,
   «Checking the data»). Le curve
   rifiutate non tagliano, non si raccordano e non si uniscono, e il comando lo
   dice con il messaggio dell'operazione non riuscita
   ([ADR 0035](adr/0035-taglio-offset-raccordi-unione.md), punto 23).
5. **Dominio in basso.** I limiti d'errore delle costruzioni valgono per dati
   di grandezza almeno 2^-50. Sotto, subnormali compresi, il contratto
   garantisce solo niente crash, nessuna eccezione oltre a `std::bad_alloc`,
   niente risultati fuori dominio e il determinismo. Le decisioni di `robust` e
   di `geom2d` restano esatte per ogni `double` finito (ADR 0013 di
   solid-space, punto 2).
6. **Ingressi fuori dall'uso reale** (angoli di migliaia di giri, coordinate o
   scale molti ordini di grandezza oltre ciò che si disegna, numeri al limite
   del `double`): non sono un buco visibile, né per chi rivede né per chi
   realizza. Basta che il programma non si arresti; poi vale la fascia
   dichiarata o una diagnosi ([DECISIONI.md](DECISIONI.md), 2026-11-12,
   «Ingressi fuori dall'uso reale»; [agenti/revisione.md](agenti/revisione.md),
   "Che cosa blocca una revisione").
7. **Valori scritti dall'utente.** Un raggio, una distanza o un fattore sono
   zero solo al confronto esatto con 0: il numero scritto è un dato, non un
   risultato da arrotondare. Raggio 0 in `FILLET` dà lo spigolo; distanza 0 in
   `OFFSET` e fattore 0 in `SCALE` si rifiutano (ADR 0036, punto 6).
8. **Degeneri.** Un pezzo che dopo un taglio, una curva parallela o un raccordo
   la regola trova degenere non si crea (ADR 0036, punto 5). Un pezzo di
   polilinea è degenere quando lo sono tutti i suoi segmenti
   ([DECISIONI.md](DECISIONI.md), 2026-11-01, «Buchi delle schede P15–P23: le
   decisioni», B4).
9. **La retta portante** (dalla tappa 0.8.6). Una `XLINE` o un `RAY` passa a
   solid-space come una linea con il suo prolungamento, dalla base al punto
   `base + (L / |direzione|) · direzione`. `L` è la più piccola potenza di 2 non
   minore di 1, delle coordinate della base e di quelle degli altri dati della
   domanda, in valore assoluto: preso a distanza 1 da una base a coordinate
   grandi, il secondo punto si arrotonderebbe e la retta ruoterebbe. Un punto che
   esce da `kMaxCoordinate` dà `outOfDomain`, come ogni altra linea
   ([DECISIONI.md](DECISIONI.md), 2026-12-30, «Decisioni D1–D9 e regola N1 del
   piano della 0.8.6»; [ADR 0064](adr/0064-punti-e-rette-illimitate.md), punto 4).
10. **Il segno di un'area** (dalla tappa 0.8.6). Un'area con segno conta come zero quando
    `|A| ≤ ε(M) · L`, con `ε(M)` la regola del documento (punto 2), `M` la più grande
    coordinata del contorno in valore assoluto e `L` la sua lunghezza: è quanto può
    cambiare l'area se i punti si spostano di `ε(M)`. La usa `REVCLOUD` per il segno del
    bulge di un contorno chiuso, con lo stesso limite per le sue due aree: quella del
    contorno, poi quella dei vertici della nuvola, poi positivo
    ([DECISIONI.md](DECISIONI.md), 2026-12-31, «Decisioni
    dopo le prove in AutoCAD della 0.8.6», punto 1;
    [0.8.6-PT12](tappe/0.8.6/PT12-donut-revcloud.md), punto 2).

## 2. Angoli

1. **Direzioni e quarti di giro esatti.** `cardinalSinCos` (`tg/core/math.hpp`)
   dà `sinCos(angolo)`, ma una componente sotto `2^-48` in modulo diventa
   esattamente 0 e l'altra esattamente ±1, con il suo segno. La usano le
   direzioni delle famiglie dei retini (anche dopo `ROTATE` e `MIRROR` e per lo
   scostamento calcolato dai `.pat`), `Similarity::matrix`, per rotazione e
   riflessione, e dalla tappa 0.8.1 le direzioni calcolate di `RECTANG`
   (*Rotation*) e di `POLYGON`: `ROTATE` di un multiplo di 90°, `MIRROR` su un
   asse a un multiplo di 45° e i vertici di `RECTANG` e `POLYGON` a un quarto di
   giro danno coordinate esatte, per gli angoli digitati e per quelli entro la
   fascia dichiarata nel commento di `cardinalSinCos`. Fuori da quella fascia,
   un angolo calcolato dà il risultato di `sinCos`
   ([DECISIONI.md](DECISIONI.md), 2026-11-12, «Direzioni cardinali esatte delle
   righe dei motivi» e «Quarti di giro esatti»;
   [0.8-PT1](tappe/0.8/PT1-trigonometria-1.md), punti 1 e 4; per `RECTANG` e
   `POLYGON` 2026-11-22, «Decisioni D1–D10 del piano della 0.8.1», punto 8).
2. **Angoli in gradi ridotti a un giro, prima della conversione.**
   `reducedDegreesToRadians`, con un argomento finito, riduce l'angolo
   a [0, 360) con `std::fmod` (esatto), aggiunge 360 a un resto negativo, porta a +0
   un risultato che arrotonda a 360 o è −0, e solo dopo converte in radianti.
   Ridurre dopo, in radianti, non basta: l'errore nasce nella conversione. Fra
   gli angoli che entrano già in gradi si applica a questi, e solo a questi:
   - gli angoli dei retini letti dal DXF (gruppi 52 e 53; il DXF si riscrive
     con l'angolo ridotto) e l'angolo digitato in `-HATCH`;
   - il valore di una richiesta `PromptKind::Angle` (l'angolo di `ROTATE`,
     quelli della sua opzione *Reference*, la rotazione di `TEXT`);
   - l'angolo di una coordinata polare `d<a`;
   - la rotazione di ogni copia di una serie polare di `ARRAY` (dalla tappa 0.8.6),
     calcolata in gradi. **Non si riducono** l'angolo da riempire e quello fra gli
     elementi, da cui nasce: il segno dà il verso (−90 non è 270) e 360 è un giro
     intero, non 0 ([0.8.6-PT9](tappe/0.8.6/PT9-array.md), punto 2);
   - la rotazione della figura di un `POINT` letto dal DXF (dalla tappa 0.8.6), dal gruppo
     50 con il segno che gli dà la normale. Il gruppo 50 invece si riscrive com'era, non
     ridotto ([0.8.6-PT13](tappe/0.8.6/PT13-lettura-scrittura.md), punto 1).

   ([DECISIONI.md](DECISIONI.md), 2026-11-12, «Angoli in gradi ridotti a un
   giro» e «Angoli digitati ridotti a un giro»; PT1, punti 1 e 5.)
3. **Angoli calcolati** (per esempio da due punti): non passano dalla
   riduzione; vale la fascia di `cardinalSinCos` (stesse voci). L'eccezione è la
   rotazione di `TEXT`, al punto seguente.
4. **Rotazione del comando `TEXT` in [0°, 360°).** Il valore che `TEXT`
   propone alla domanda successiva e quello che salva nell'entità (gruppo DXF
   50) stanno sempre in [0°, 360°), qualunque sia il percorso d'ingresso: anche
   l'angolo dato con un punto, convertito in gradi, passa da
   `reducedDegreesToRadians(radiansToDegrees(atan2(…)))`, così `-90`
   digitato e il punto a −90° danno gli stessi bit di `270`, e un giro intero
   dà 0°. Il testo della domanda segue lo stesso intervallo: quando
   l'arrotondamento a quattro decimali scrive `360`, la domanda mostra `<0>`,
   mentre Invio e il gruppo DXF 50 usano il valore memorizzato. Vale per il
   comando: le entità lette da un DXF tengono la loro rotazione
   ([DECISIONI.md](DECISIONI.md), 2026-11-13, «Rotazione di TEXT in [0°,
   360°)» e «Domanda di TEXT a 360°»; PT1, punto 5).
5. **Ampiezza di un `ARC` per solid-space.** L'ampiezza è `endAngle −
   startAngle`, a cui si aggiunge `kFullTurn` se non è positiva, calcolata in
   `double` in quest'ordine ([ADR 0035](adr/0035-taglio-offset-raccordi-unione.md),
   punto 1).
6. **Angoli dei nuovi estremi di un arco** tagliato, prolungato o raccordato:
   si ricavano dai punti di solid-space con `solid_space::robust::atan2` e si
   riportano in [0, 2π) (ADR 0035, punto 1).
7. **Asse di un'ellisse con rapporto 1.** Un cerchio ha l'asse su X positivo;
   altrimenti l'asse maggiore sta in [0°, 180°). Se il grip di un asse
   accorcia il maggiore sotto il minore, gli assi si scambiano, e a rapporto 1
   esatto vale l'asse su X positivo ([DECISIONI.md](DECISIONI.md), 2026-11-14,
   «Revisione delle interfacce PT4», P12 e P14, e «Secondo giro delle
   revisioni PT4 e PT5», P14).
8. **Pezzi di archi, cerchi e segmenti curvi** (`partOf`, `extendTo`):
   - **collasso** (B1): se i due angoli di un arco, o i due vertici di un
     segmento curvo, coincidono, il pezzo corto è vuoto (`Empty`) e quello
     lungo non rappresentabile (`NotRepresentable`), mai un cerchio; in una
     parte di polilinea con più segmenti, il tratto curvo collassato prende
     bulge 0 conservando i punti ricevuti ([DECISIONI.md](DECISIONI.md),
     2026-11-01, «Buchi delle schede P15–P23: le decisioni», B1; 2026-11-03,
     «Revisione P15: angoli invertiti e identificativo dello snap»);
   - **correzione angolare minima**: quando gli angoli calcolati contraddicono
     `PartCourse` o il contenimento del pezzo esatto nell'arco originale, vince
     la correzione che minimizza la somma degli spostamenti angolari circolari
     fra il collasso (B1) e il riporto di uno o di tutti e due gli angoli agli
     estremi originali, oppure, per un cerchio, al taglio 0/2π dal lato
     richiesto da `PartCourse`. Confronti esatti sui valori calcolati, senza
     soglie; a parità prevale l'inizio originale, poi quello del pezzo. Vale per
     `Arc`, cerchio con `Direct` e `AcrossStart`, segmenti curvi nei due versi
     ed `extendTo`; per il prolungamento l'intervallo consentito è il
     complemento dell'arco, con scelta fra prolungamento minimo e chiusura non
     rappresentabile, sempre preferendo l'inizio originale a parità
     ([DECISIONI.md](DECISIONI.md), 2026-11-03, «P15: correzione angolare
     minima, decisione C completa»);
   - **fascia al taglio 0/2π**: quando i *due* posti esatti di un cerchio
     stanno entro l'errore dichiarato dal taglio, da lati opposti, l'esito
     della correzione è libero e deterministico, con `Direct` e con
     `AcrossStart` ([DECISIONI.md](DECISIONI.md), 2026-11-03, «P15, terzo
     verbale: fascia del cerchio al taglio 0/2π»).
9. **Scala e angolo di un retino con un motivo non generabile** (dalla tappa
   0.8.1). Per un motivo letto dal DXF che il programma non genera, cambiare
   la scala da `s` a `s'` e l'angolo da `a` ad `a'` trasforma le famiglie del
   file in proporzione, con `k = s' / s` e `Δ = a' − a`: il gruppo 53 di ogni
   famiglia diventa `a53 + Δ`, ridotto a un giro (punto 2); il punto base
   (43/44) diventa `o + R(Δ) · k · (b − o)`, con `o` l'origine del retino;
   lo scostamento (45/46) `R(Δ) · k · v`; i trattini (49) `k · l`. `R(Δ)` usa
   `cardinalSinCos` di `Δ` ridotto (punto 1), così un quarto di giro è
   esatto; le scale non finite o non positive si rifiutano
   ([DECISIONI.md](DECISIONI.md), 2026-11-22, «Decisioni D1–D10 del piano
   della 0.8.1», punto 10).
10. **Gli angoli delle polilinee larghe** (dalla tappa 0.8.6). Fra due segmenti dritti con
    la stessa larghezza nel vertice i bordi si prolungano se `1 / sin(θ / 2) ≤ 4`, con `θ`
    l'angolo fra i due segmenti: da circa 28,955° in su. Si confronta il coseno,
    `u · v ≤ 7/8` con `u` e `v` i versori che escono dal vertice, in `double` e senza
    soglia; l'uguale si prolunga. È solo disegno: nessun rapporto lo vede
    ([DECISIONI.md](DECISIONI.md), 2026-12-31, «Decisioni
    dopo le prove in AutoCAD della 0.8.6», punto 4;
    [0.8.6-PT21](tappe/0.8.6/PT21-larghezze.md), punto 2).

## 3. Distanze e punti indicati

1. **Al quadrato, nel tracciamento.** Il tracciamento degli snap confronta le
   distanze dal puntatore al quadrato (`dx*dx + dy*dy` in `double`), senza
   radice; a quadrati uguali valgono i pareggi del tracciamento (sezione 4)
   ([DECISIONI.md](DECISIONI.md), 2026-11-14, «Distanze confrontate al
   quadrato»; [0.8-PT34](tappe/0.8/PT34-otrack-cmd.md), punto 3). Fuori dal
   tracciamento la regola non è decisa: una scheda che confronta distanze la
   cita solo se il responsabile la estende. Estesa all'estremo di `LENGTHEN`
   (punto 9).
2. **Clic sul taglio.** In `TRIM`, se il punto del clic, portato sull'oggetto
   con la proiezione di Tecnigrafo, cade esattamente su un taglio, si toglie il
   pezzo che segue (ADR 0035, punto 5).
3. **Lato di `OFFSET`.** Per una polilinea vale il segmento più vicino al punto
   indicato, con la proiezione di Tecnigrafo, e a pari distanza il primo. Un
   punto esattamente sulla retta o sul cerchio di quel segmento non indica un
   lato: nessuna copia, con il messaggio di AutoCAD (ADR 0035, punto 10).
4. **Distanze di `CHAMFER`.** Una distanza di smusso, o la lunghezza, più lunga
   della parte tenuta della sua linea dà `DistanceTooLarge` (`Chamfer distance
   too large.`); con una distanza zero e l'altra troppo lunga prevale `None`,
   in tutti e due gli ordini. Con *Angle*: prima si controlla la lunghezza
   sulla prima linea, e se supera la parte tenuta l'esito è `DistanceTooLarge`,
   anche se la retta dello smusso è parallela alla seconda o la incontra nello
   spigolo o dalla parte opposta; superato quel controllo, una retta parallela
   alla seconda linea o un incontro nello spigolo o dalla parte opposta dà
   `None`, e un incontro dalla parte tenuta della seconda linea ma oltre la
   fine di quella parte dà `DistanceTooLarge`
   ([0.7-P21](tappe/0.7/P21-chamfer.md), *Angle*; [DECISIONI.md](DECISIONI.md),
   2026-11-05, «Esiti di `FILLET` e `CHAMFER`
   non riusciti», e 2026-11-06, «P21, precedenza della prima lunghezza in
   Angle»; ADR 0035, punto 15).
5. **Unione con distanza di `PEDIT`.** Si parte dalla fine della polilinea,
   poi dall'inizio. A ogni passo si attacca, fra gli oggetti
   non usati, quello con un estremo alla distanza minima ≤ `fuzz`
   dall'estremità della polilinea; a pari distanza il primo in `others`; un
   oggetto con i due estremi alla stessa distanza si attacca dal suo inizio. Un
   oggetto che coincide secondo la regola del documento passa prima della
   graduatoria per `fuzz`, anche quando `fuzz` è più piccolo della tolleranza.
   Con `fuzz` uguale a 0 vale la regola di `JOIN`
   ([DECISIONI.md](DECISIONI.md), 2026-11-14, «Revisione delle interfacce
   PT5», B21; [0.8-PT32](tappe/0.8/PT32-unione-con-distanza.md), punto 3).
6. **Snap alla griglia** (dalla tappa 0.8.1). Con lo snap alla griglia acceso,
   un punto indicato va sul nodo più vicino, asse per asse: nodo = `SNAPBASE` +
   `std::round((p - SNAPBASE) / SNAPUNIT) · SNAPUNIT`, con `SNAPUNIT` di X per
   la x e di Y per la y. Il pareggio esatto a metà fra due nodi va al nodo più
   lontano da `SNAPBASE`, come fa `std::round` sul quoziente. Le coordinate scritte non passano dallo
   snap, e uno snap a oggetto trovato vince sulla griglia
   ([DECISIONI.md](DECISIONI.md), 2026-11-21, «Testo formattato, griglia, snap
   e attributi della 0.8.1», punto 5).
7. **Griglia adattiva con `GRIDMAJOR` 1** (dalla tappa 0.8.1). Con la griglia
   adattiva e `GRIDMAJOR` 1 il passo mostrato si moltiplica per 5 (il
   `GRIDMAJOR` di `acadiso.dwt`) finché le linee non distano almeno
   `SceneStyle::minGridSpacingPx`; ingrandendo non si suddivide. Con gli altri
   valori di `GRIDMAJOR` vale
   l'[ADR 0055](adr/0055-griglia-snap-alla-griglia-icona-ucs.md), punto 5
   ([DECISIONI.md](DECISIONI.md), 2026-11-22, «Decisioni D1–D10 del piano della
   0.8.1», punto 9).
8. **I due punti di `BREAK`** (dalla tappa 0.8.2, su linee, archi, cerchi e
   polilinee). Ciascun punto si porta sull'oggetto con la proiezione di
   Tecnigrafo (`closestPoint` e `nearestPosition`); i due punti si ordinano
   per segmento e poi per stazione. A stazioni uguali sullo stesso segmento
   valgono come `@`: un taglio solo, due pezzi sulle entità aperte. Sul
   cerchio si toglie sempre il tratto antiorario dal primo al secondo punto;
   sul cerchio e su una polilinea chiusa due punti con lo stesso posto di
   taglio danno il rispettivo messaggio di AutoCAD e nessun cambiamento
   ([DECISIONI.md](DECISIONI.md), 2026-11-30, «Decisioni D1–D10 e regole
   N1–N3 del piano della 0.8.2», N1; ADR 0060, punto 5).
9. **L'estremo di `LENGTHEN`** (dalla tappa 0.8.2). Cambia l'estremo più
   vicino al punto del clic, con le distanze al quadrato del punto 1; a
   quadrati uguali l'estremo finale (stessa decisione, N2; ADR 0060, punto 6).
10. ***DYnamic* di `LENGTHEN`** (dalla tappa 0.8.2). Il punto indicato si porta
    sulla retta della linea o del segmento, o sul cerchio dell'arco, con la
    proiezione di Tecnigrafo; la lunghezza nuova è la sua stazione, e una
    stazione che non supera 0 si rifiuta con il messaggio di AutoCAD (stessa
    decisione, N3). Se il punto è esattamente il centro del cerchio di un arco
    o di un segmento con bulge, la direzione radiale non esiste: ai due estremi
    si rifiuta con `Cannot LENGTHEN this object by dynamic point.`, senza
    modifiche, e il comando prosegue come dopo il rifiuto di una stazione non
    positiva. Il confronto è esatto, senza la tolleranza del documento; per un
    segmento con bulge vale il centro costruito da `arcFromBulge`. Con il
    puntatore nel centro l'anteprima non mostra modifiche
    ([DECISIONI.md](DECISIONI.md), 2026-12-04, «Centro del cerchio in
    *LENGTHEN* *DYnamic*»).
11. **Da dove parte `MEASURE`** (dalla tappa 0.8.6). Su una curva aperta
    dall'estremo più vicino al clic, come al punto 9. Su una curva chiusa
    (polilinea, ellisse, spline) dal suo inizio: in avanti se il punto del clic,
    portato sull'oggetto, è prima della metà della lunghezza, altrimenti
    all'indietro, anche a metà esatta. Su un cerchio sempre dall'angolo 0, in
    senso antiorario. È ciò che fa AutoCAD in `autocad-punti`
    ([0.8.6-PT17](tappe/0.8.6/PT17-divide-measure.md), punto 3).
12. **La direzione su un vertice** (dalla tappa 0.8.6). Nei punti di `DIVIDE` e `MEASURE`
    la direzione su un vertice di una polilinea è quella del primo segmento non nullo che
    comincia lì, nel verso della polilinea, anche misurando dalla fine. Si saltano i segmenti
    con estremi esattamente uguali. All'estremo finale di una polilinea aperta si usa
    l'ultimo segmento non nullo, anche con duplicati in coda. Sul punto iniziale di una
    chiusa si usa il primo segmento non nullo, a progressiva `0` o `L`. Se tutti i segmenti
    sono nulli vale la regola 1.6. Una distanza che cade su un vertice entro l'errore della
    lunghezza conta come il vertice, e il punto è il vertice esatto: altrimenti
    l'arrotondamento di `k · L / n` sceglierebbe il segmento
    ([DECISIONI.md](DECISIONI.md), 2026-12-31, «Decisioni
    dopo le prove in AutoCAD della 0.8.6», punto 2;
    [0.8.6-PT17](tappe/0.8.6/PT17-divide-measure.md), punto 4).
13. **Quasi collegati, negli schemi** (dalla tappa 3.0). Due punti dello schema sono
    collegati solo se coincidono con la regola delle tolleranze del documento. Un estremo
    libero a non più di 1 mm, nelle unità del disegno, da un altro estremo, da una porta o
    da un filo dello stesso dominio non è collegato e dà un avviso. È una soglia di
    diagnosi: non decide mai un collegamento
    ([ADR 0066](adr/0066-modello-degli-schemi.md), punto 7;
    [3.0-PT8](tappe/3.0/PT8-collegamenti.md)).
14. **La colonna di un foglio** (dalla tappa 3.0). È quella del punto base del simbolo. Un
    punto sul confine fra due colonne, entro la regola delle tolleranze, sta in quella a
    destra nel verso del cartiglio; sull'ultimo bordo, nell'ultima
    ([3.0-PT7](tappe/3.0/PT7-fogli.md)).
15. **Fogli e cornici sovrapposti** (dalla tappa 3.0). Un punto dentro più fogli, o più
    cornici, sta in quello di area minore; a pari area, in quello con l'handle più basso.
    Il bordo fa parte dell'area ([3.0-PT7](tappe/3.0/PT7-fogli.md)).

## 4. Pareggi fra candidati

### Selezione e snap a oggetto

1. **Clic:** a parità di distanza dal clic vince l'entità con l'id più alto
   ([ADR 0008](adr/0008-selezione-e-snap.md), punto 2).
2. **Snap a oggetto:** estremo, intersezione, medio, quadrante, perpendicolare
   e tangente entro l'apertura competono, e vince il più vicino al puntatore; a
   pari distanza vale quest'ordine, e a pari distanza e tipo l'id più alto. Se
   nessuno è entro l'apertura, valgono centro e inserimento dell'entità su cui
   passa il puntatore ([ADR 0033](adr/0033-nuovi-snap-e-tracciamento-polare.md),
   punto 5; ADR 0008, punto 4).
   Dalla tappa 0.8.1 c'è un livello per *Vicino*, fra i due: se nessuno snap
   di punto è entro l'apertura, vale *Vicino* sull'entità più vicina al
   puntatore, e solo dopo centro e inserimento. Con centro e *Vicino* accesi e
   il puntatore sul bordo di un cerchio vince *Vicino*, come in AutoCAD; il
   centro vale con *Vicino* spento o senza un'entità per *Vicino* (testi
   compresi) ([DECISIONI.md](DECISIONI.md), 2026-11-21, «Testo formattato,
   griglia, snap e attributi della 0.8.1», punto 6, ed «Esiti dei DXF di prova
   e della seduta della 0.8.1», punti 1 e 7). Il punto d'inserimento di un
   `INSERT` non è in questo livello: compete con gli snap di punto, per la sua
   distanza dal puntatore, anche lontano dalle forme del blocco
   ([DECISIONI.md](DECISIONI.md), 2026-11-14, «Revisione delle interfacce
   PT4», P4), quindi entro l'apertura vince su *Vicino*; centro e inserimento
   delle altre entità restano dopo *Vicino*.
   **Pareggi di *Vicino*:** a pari distanza dal puntatore fra due curve vince
   l'id più alto, come il clic; dentro una polilinea il primo segmento, come
   la domanda `closest` ([DECISIONI.md](DECISIONI.md), 2026-11-22, «Decisioni
   D1–D10 del piano della 0.8.1», punto 7); fra due forme con lo stesso id (la
   geometria generata di un inserimento, i lati di un `SOLID`) la prima
   nell'ordine di generazione: un `INSERT` con due linee a `y=-1` (la prima
   del blocco) e `y=1`, puntatore `(5,0)`, dà `(5,-1)` ([DECISIONI.md](DECISIONI.md),
   2026-11-22, «Revisione delle interfacce PT5 della 0.8.1», [decisione] 3).
3. **Identificativo di un'intersezione:** il punto di una coppia porta il
   maggiore dei due identificativi; un'autointersezione porta quello della
   polilinea ([DECISIONI.md](DECISIONI.md), 2026-11-03, «Revisione P15: angoli
   invertiti e identificativo dello snap»).

### Orto e polare

1. **Orto:** con l'orto attivo e un punto base del comando in corso, il punto
   va sull'orizzontale o sulla verticale passante per il punto base, quella più
   vicina alla direzione del puntatore; a 45° esatti, l'orizzontale (ADR 0008,
   punto 5).
2. **Polare:** con un punto base, le semirette escono da quel punto, nelle
   direzioni multiple di `POLARANG` misurate dall'asse X del disegno;
   `POLARANG` accetta un valore maggiore di 0 e al più 180. Entro l'apertura da
   due semirette vince la più vicina (ADR 0033, punti 8 e 9); a pari distanza
   vince la semiretta **in senso orario**: base `(0,0)`, passo 90° e puntatore
   `(5,5)` danno `(5,0)`, come fa il programma dalla tappa 0.7 (`polarPoint` in
   `cmd/src/drawing_aids.cpp`, test `HalfwayBetweenTwoRaysTheClockwiseOneWins`;
   [DECISIONI.md](DECISIONI.md), 2026-11-21, «Pareggio fra due semirette del
   polare»).
3. **Con lo snap alla griglia** (dalla tappa 0.8.1): il punto del puntatore va
   prima sul nodo (sezione 3, punto 6), poi l'orto o il polare lo proiettano:
   con l'orto il punto prende la coordinata del nodo lungo la direzione
   scelta e quella del punto base nell'altra, quindi è un nodo solo se il
   punto base ha quella coordinata su un nodo (base `(1,2)`, puntatore
   `(19,4)`, passo 10: `(20,2)`) ([DECISIONI.md](DECISIONI.md), 2026-11-21,
   «Esiti dei DXF di prova e della seduta della 0.8.1», punto 5, senza la
   prova in AutoCAD LT dal 2026-11-22, «Decisioni D1–D10 del piano della
   0.8.1», punto 3).

### Tracciamento degli snap

La priorità è: snap a oggetto, poi incrocio di due guide, poi una guida, poi il
polare, poi l'orto, poi il puntatore così com'è
([ADR 0049](adr/0049-tracciamento-degli-snap-a-oggetto.md), punto 5). Fra più
guide vince la più vicina; il puntatore entro l'apertura da due guide di
**punti diversi** va al loro incrocio, mentre l'orizzontale e la verticale
dello stesso punto non fanno incrocio (ADR 0049, punto 4). A pari distanza dal
puntatore (confrontata al quadrato, sezione 3):

1. **guide di punti diversi:** vince la guida del punto acquisito più di
   recente;
2. **orizzontale e verticale dello stesso punto** (anche con un solo punto
   acquisito): vince l'orizzontale, come l'orto a 45°
   ([DECISIONI.md](DECISIONI.md), 2026-11-13, «Pareggio fra le guide dello
   stesso punto»);
3. **due incroci di guide di punti diversi:** vince quello che usa la guida
   orizzontale del punto più recente; se l'orizzontale è dello stesso punto,
   quello che usa la verticale del punto più recente
   ([DECISIONI.md](DECISIONI.md), 2026-11-13, «Pareggio fra due incroci»);
4. **incrocio di due guide e incrocio di una guida con la semiretta polare:**
   vince il primo, come nella priorità ([DECISIONI.md](DECISIONI.md),
   2026-11-13, «Pareggio fra un incrocio di guide e uno con il polare»);
5. **due incroci con la stessa semiretta polare**, ognuno con una sola guida
   acquisita: vince quello la cui guida è del punto acquisito più di recente
   ([DECISIONI.md](DECISIONI.md), 2026-11-14, «Pareggio fra due incroci con il
   polare»).
6. **guide nuove della 0.8.1** (prolungamenti e parallele,
   [ADR 0057](adr/0057-snap-vicino-prolungamento-parallelo.md), punto 4): vince la
   guida, o l'incrocio, che usa l'acquisizione più recente; fra guide della
   stessa acquisizione (la sosta su un estremo acquisisce il punto e il suo
   prolungamento) vince il prolungamento ([DECISIONI.md](DECISIONI.md),
   2026-11-22, «Decisioni D1–D10 del piano della 0.8.1», punto 6). Se due
   incroci usano tutti e due l'acquisizione più recente, vince quello la cui
   **altra** guida è stata acquisita più di recente. Se i due incroci usano
   le stesse acquisizioni con guide diverse, si confrontano le guide
   acquisizione per acquisizione, dalla più recente, con l'ordine dei punti
   2 e 3 e della frase qui sopra: il prolungamento, poi l'orizzontale, poi la
   verticale. Così un punto `(-1,1)` e poi un prolungamento lungo `y=x`, con
   il puntatore `(0.2,-0.2)`, danno `(1,1)` (stesso prolungamento,
   orizzontale contro verticale); due punti acquisiti con il loro
   prolungamento, `(-1,-4)` lungo `y=2x-2` e poi `(1,4)` lungo `y=2x+2`, con
   il puntatore `(0,0)`, danno `(-1,0)` (dell'acquisizione più recente, il
   prolungamento vince sulla verticale). Se la coppia di guide è la stessa
   (un prolungamento d'arco che incrocia una retta in due punti), il primo
   incrocio lungo il prolungamento, dall'estremo acquisito allontanandosi
   dall'arco ([DECISIONI.md](DECISIONI.md), 2026-11-22, «Revisione delle
   interfacce PT5 della 0.8.1», [decisione] 5 e revisione della correzione).

(I punti 1–5 in [0.8-PT34](tappe/0.8/PT34-otrack-cmd.md), punto 3.)

**Con lo snap alla griglia** (dalla tappa 0.8.1): come per l'orto e il polare,
il punto del puntatore va prima sul nodo (sezione 3, punto 6), poi una guida
lo proietta; l'incrocio di due guide resta il suo punto, senza nodo
([DECISIONI.md](DECISIONI.md), 2026-11-22, «Decisioni D1–D10 del piano della
0.8.1», punto 3).

### `JOIN`

1. **Ordine della catena:** parte dalla sorgente e cresce prima dalla sua
   fine, poi dal suo inizio; a ogni passo si aggiunge la prima entità,
   nell'ordine in cui sono state scelte, che ha un estremo coincidente con
   l'estremo libero della catena; ci si ferma quando nessuna si aggiunge o la
   catena si chiude (ADR 0035, punto 18).
2. **Verso:** se coincidono tutti e due gli estremi della candidata, vince il
   suo inizio, che diventa il vertice comune: dalla fine si aggiunge com'è,
   dall'inizio si gira. Con un solo estremo coincidente, il vertice comune è
   quello e la candidata si orienta allo stesso modo
   ([DECISIONI.md](DECISIONI.md), 2026-11-02, «Buchi della scheda P22: le
   decisioni», punto 1).
3. **Archi dello stesso cerchio:** ogni arco si copre in senso antiorario a
   partire dall'inizio della sorgente, e l'arco che risulta va dall'inizio della
   sorgente al più lontano dei loro estremi. Prima di tutto almeno un altro arco
   deve unirsi: con la sola sorgente niente si unisce, anche quando le regole
   seguenti darebbero il cerchio. Se il più lontano arriva al giro intero o
   oltre, **oppure** l'angolo finale tornerebbe uguale a quello iniziale, gli
   archi formano un cerchio, con la domanda di conversione. *cLose* di
   `joinToSource` è l'eccezione: dà sempre il cerchio, anche con la sola
   sorgente, senza domanda (ADR 0035, punti 17 e 19;
   [DECISIONI.md](DECISIONI.md), 2026-11-02, «B6 e B11 riviste dopo le prove
   in AutoCAD» e «Buchi della scheda P22: le decisioni», punto 4;
   [0.7-P22](tappe/0.7/P22-unione-core.md)).
4. **Segmento dritto o curvo:** `isStraight` decide sul segmento com'è nella
   sua entità, con gli estremi e il bulge con cui entra nella catena (girato se
   l'entità si gira), prima dello spostamento sul vertice comune, anche alla
   chiusura; un `ARC` si tratta come il suo segmento. Quando costruzioni lecite
   degli estremi e del bulge di un `ARC` danno frecce dai due lati di epsilon,
   l'esito è libero nella fascia ([DECISIONI.md](DECISIONI.md), 2026-11-04,
   «P22: `isStraight` sul segmento d'ingresso»).

### Quote

1. **Fuori dominio:** una quota con valori fuori dominio si conserva e non si
   rigenera (B07).
2. **Misura zero:** una lineare di misura zero ha il testo `0`; un'allineata
   con le origini uguali non si rigenera (B08).
3. **Angolari:** un punto su una semiretta dà l'angolo che segue in senso
   antiorario, e nel vertice la quota non si rigenera (B13); `DIMLFAC` e
   `DIMRND` non si applicano agli angoli (B15).
4. **Radiali e diametrali:** il testo sulla curva conta come dentro; il
   pareggio della diametrale va a `point15` (B16). Con `DIMCEN` negativo e un
   raggio fino a `2·|DIMCEN|` niente linee d'asse, solo la croce
   (secondo giro, B16).

([DECISIONI.md](DECISIONI.md), 2026-11-14, «Revisione delle interfacce PT5» e
«Secondo giro delle revisioni PT4 e PT5».)

### Ordine delle sigle

(Dalla tappa 3.0, [3.0-PT12](tappe/3.0/PT12-liste.md).) Le liste degli schemi sono in
**ordine naturale**: un gruppo di cifre si confronta come numero, il resto carattere per
carattere senza distinguere le maiuscole ASCII. `-K2` viene prima di `-K10`, `1V2` prima di
`1V10`. Due testi uguali così si ordinano per i loro caratteri; due voci uguali, per il
disegno e l'handle del primo simbolo.

## 5. Confronti con i file di AutoCAD

Quanto un valore che Tecnigrafo legge da un DWG può distare da quello del DXF
gemello di AutoCAD (domanda `twin`,
[verifica/domande.md](verifica/domande.md); [ADR 0062](adr/0062-dwg-lettura-e-scrittura.md),
punto 16). Ogni altro numero segue la tolleranza dei casi, 1e-9 assoluto
([ADR 0018](adr/0018-conservazione-dati-non-gestiti.md), punto 6).

1. **Gruppi calcolati di una `SPLINE`** (N1): i punti di controllo (10, 20,
   30) si confrontano entro `kRelativeFitError` · M e i nodi (40) entro
   `kRelativeFitError` · |ultimo nodo|, con `kRelativeFitError` = 2^-44 di
   `solid_space/geom2d/spline_fit.hpp` (`v0.4.0`) e M la più grande coordinata
   in valore assoluto dei punti di passaggio della spline nel documento, o dei
   suoi punti di controllo se non ne ha. Vale per ogni `SPLINE` del confronto:
   un punto copiato dal DWG la rispetta comunque.
2. **Date dell'intestazione** (N2): `$TDCREATE`, `$TDUCREATE`, `$TDUPDATE`,
   `$TDUUPDATE`, `$TDINDWG` e `$TDUSRTIMER` entro 1e-8 giorni, circa un
   millisecondo, la risoluzione del DWG.

([DECISIONI.md](DECISIONI.md), 2026-12-14, «Piano della 0.8.3: D1–D3, N1 e
N2».)

## 6. Che cosa non sta qui

- Le tolleranze dei casi di verifica (`1e-9` assoluto e l'errore dichiarato da
  solid-space): [ADR 0036](adr/0036-tolleranze-di-tecnigrafo.md), punto 4;
  quelle dei confronti con i file di AutoCAD sono nella sezione 5.
- Le tolleranze in pixel (clic, apertura dello snap, grip, polare,
  trascinamento): ADR 0036, punto 3.
- Le regole numeriche interne di solid-space (predicati, errori delle
  costruzioni, fasce di ogni funzione): il contratto di solid-space, nelle
  intestazioni e in
  [CONTRATTI.md](https://github.com/Matleyx78/solid-space/blob/main/docs/CONTRATTI.md).
