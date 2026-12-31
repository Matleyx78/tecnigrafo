# [3.0-PT8] `schematic`: i collegamenti dai fili disegnati

- **Tappa:** 3.0 — [piano](../3.0-modello-degli-schemi.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[3.0-RT8]` (#…), agente codex, fascia forte
- **Dipende da:** PT6, RT8
- **Modulo:** `schematic`
- **Da leggere:** [ADR 0066](../../adr/0066-modello-degli-schemi.md), punti 6 e 7; [PT4](PT4-scheletro-e-domande.md);
  `core/include/tg/core/tolerance.hpp`, `intersections.hpp`, `proximity.hpp`;
  [REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 1, punto 2, e sezione 3, punto 13

## File

- `schematic/include/tg/schematic/net.hpp`, `schematic/src/net.cpp`,
  `schematic/src/junction.hpp`, `schematic/src/junction.cpp`
- `schematic/questions/net_questions.cpp`
- `tests/schematic/net_test.cpp`

## Cosa fare

1. **I fili:** `LINE`, `LWPOLYLINE` aperte e `ARC` sui layer di collegamento, per disegno.
   Una polilinea è un filo solo: i suoi vertici interni sono punti del filo, non estremi.
   Un filo degenere (`isDegenerate`) si ignora. Un filo il cui tipo di linea **effettivo**
   (`effectiveProperties`, quindi anche `ByLayer`) è in `pilotLinetypes` del suo dominio ha
   funzione `Pilot`, ma si collega come gli altri.
2. **I punti:** `SOLID`, polilinee chiuse con larghezza (la ciambella) e retini pieni su
   un layer di collegamento, con un riquadro di lato non oltre 2,5 mm. Forme i cui riquadri
   si toccano sono un punto solo, con il riquadro di tutte: la libreria lo disegna con tre
   `SOLID`. Contiene un incrocio se lo contiene il suo riquadro.
3. **Si uniscono:** estremo su estremo; estremo su filo; porta su filo; porta su porta;
   due fili che si incrociano dove c'è un punto. «Su» è
   `ToleranceRule::coincident` per due punti, e distanza entro `epsilon` per un punto e un
   filo.
4. **Non si uniscono** e danno `domain-mismatch`: porte o fili di domini diversi in
   contatto.
5. **Due fili sovrapposti** per un tratto si uniscono, perché un estremo dell'uno cade
   sull'altro.
6. **`near-miss`:** un estremo libero (che non tocca niente) a non più di 1 mm da un altro
   estremo, da una porta o dal corpo di un filo dello stesso dominio: anche la T che non
   arriva o che passa di poco (ADR, punto 7). Un avviso per estremo.
7. **`bridged`:** due porte dello stesso simbolo unite dallo **stesso filo**. Non lo è un
   simbolo con due porte unite da fili diversi, come un ponte voluto.
8. **`loose-wire`:** un gruppo di fili senza porte. Il pin di un'etichetta non conta, quello
   di un rimando di foglio sì.
9. **I collegamenti:** quelli con almeno una porta collegata a un filo o a un'altra porta.
   Una porta libera non è un collegamento. Le etichette stanno in `Net::ports`, perché
   PT10 le legge, ma `sch-nets` non le scrive. **Un'etichetta non unisce:** se il pin tocca
   fili di collegamenti distinti, anche di domini diversi, sta nei `ports` di ognuno, e i
   collegamenti restano separati, senza `domain-mismatch`.
10. **L'ordine:** le porte per disegno, handle e numero; i collegamenti per la loro prima
    porta.

## Regole della tappa che valgono qui

- Il file delle domande di questo passo dichiara realizzati i suoi tipi di avviso
  ([PT4](PT4-scheletro-e-domande.md), sezione 4): prima `sch-warnings` non li sa chiedere.
- Nessuna soglia nuova: solo quelle di REGOLE-NUMERICHE. Le unità del disegno contano:
  1 mm è `0.001 / unitInMeters(units)`.
- Il motore non nomina un dominio: usa i suoi layer e i suoi indici.
- **La ricerca** passa dall'indice spaziale del documento o da un ordinamento: uno schema
  di 200 fogli in un disegno non può confrontare tutti i fili con tutti.

## Test richiesti

- Ogni riga della tabella dell'ADR, punto 7, nei due versi; con fili inclinati e con
  l'arco del «ponticello».
- Un incrocio con il punto spostato, con il punto troppo grande, con tre `SOLID`.
- Il pin di un'etichetta su un incrocio senza punto: due collegamenti, con l'etichetta in
  tutti e due; con il punto, uno solo.
- Filo che attraversa due porte, tre fili in un punto, estremi a 0,5 mm e a 1,5 mm, in
  millimetri e in pollici.
- Il dominio di prova di PT6 con un layer suo.
- Lo stesso disegno con un filo `TG_PILOT`, sull'entità e da layer, e senza: stessi
  collegamenti, stessi avvisi, e solo quel filo in `sch-pilots`. In elettrico il tipo di
  linea non conta.
- Un disegno generato con 20.000 fili, solo per il tempo, fuori da `ctest`.

## Fatto quando

- I casi di RT8 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/schemi/collegamenti-avviamento/domande.tgq
D = DXF source=elettrico-avviamento-diretto
S = SCHEMATIC D
? sch-nets S -> …
? sch-warnings S kinds=near-miss,bridged,loose-wire,domain-mismatch -> …
# casi/schemi/incrocio/domande.tgq
W = LAYER name="TG_EL_WIRES"
(due blocchi con una porta, quattro inserimenti)
L1 = LINE start=0,0 end=20,0 layer="TG_EL_WIRES"
L2 = LINE start=10,-10 end=10,10 layer="TG_EL_WIRES"
S = SCHEMATIC definitions
? sch-nets S -> …
# casi/schemi/pilotaggio/domande.tgq
T = LTYPE name="TG_PILOT" pattern=1,-0.75
W = LAYER name="TG_PN_LINES"
(due blocchi con una porta, tre inserimenti)
L1 = LINE start=0,0 end=20,0 layer="TG_PN_LINES"
L2 = LINE start=10,0 end=10,10 layer="TG_PN_LINES" linetype="TG_PILOT"
S = SCHEMATIC definitions
? sch-nets S -> …
? sch-pilots S -> …
```

- **Strumenti:** le domande annunciate da PT4.
- **Dipendenze:** `elettrico-avviamento-diretto` (18 collegamenti) e `schemi-cilindro` (8, due senza filo). **Non** `schemi-centralina`: i serbatoi ripetuti si uniscono con PT9, e la risposta cambierebbe.
- **Risposte condivise:** `sch-nets` di un disegno con simboli ripetibili cambia con PT9. Il solo caso è `schemi/serbatoio` di RT9, che ha il suo confine: qui resta in attesa.
- **Regole già scritte:** `SOLID` nell'ordine dei vertici del rapporto. I conti della prova a tavolino dell'ADR sono un controllo, non la fonte: RT8 li rifà con ezdxf.
