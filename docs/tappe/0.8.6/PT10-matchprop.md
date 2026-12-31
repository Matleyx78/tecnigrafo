# [0.8.6-PT10] `cmd`: `MATCHPROP`

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.6-RT10]` (#…), agente codex
- **Dipende da:** PT2, PT4, RT10
- **Modulo:** `cmd`
- **Da leggere:** [ADR 0032](../../adr/0032-richieste-di-oggetti-e-sequenze-degli-script.md),
  punti 1 e 3; `cmd/src/command_runner.cpp` (`pickObject`, `applyToSelection`);
  `cmd/src/commands/chprop_command.cpp`; `edit/include/tg/edit/editor.hpp`
  (`setProperties`, `replace`); `core/include/tg/core/entity_properties.hpp`,
  `core/include/tg/core/dimension.hpp`, `hatch.hpp`, `text.hpp`; i disegni di
  `autocad-matchprop-align`

## File

- `cmd/include/tg/cmd/commands/matchprop_command.hpp`,
  `cmd/src/commands/matchprop_command.cpp`
- `cmd/include/tg/cmd/command_protocol.hpp`, `cmd/include/tg/cmd/input.hpp` (solo il
  commento di `ObjectInput`), `cmd/include/tg/cmd/command_runner.hpp`,
  `cmd/src/command_runner.cpp` (come una domanda accetta gli oggetti, punto 2)
- `tests/cmd/matchprop_command_test.cpp`, `tests/cmd/command_runner_test.cpp`

## Cosa fare

`MATCHPROP` (alias `MA`, anche `PAINTER`; decisione D4).

1. **L'oggetto di partenza:** una domanda `Object`. Poi `Current active settings:`
   con le sole voci che copiamo (`Color Layer Ltype Ltscale Lineweight Dim Text
   Hatch Polyline`) e la domanda degli oggetti di destinazione, finché Invio. Ogni
   gesto di selezione si applica subito.
2. **Come arrivano gli oggetti.** Oggi il runner scarta gli oggetti sui layer bloccati
   prima del comando, e una domanda `Selection` consegna gli oggetti solo con Invio.
   `Prompt` riceve in fondo `PickOptions pick{}`:

   ```cpp
   /// What an Object or a Selection prompt does beyond docs/adr/0032. The
   /// defaults are the rules of every other command.
   struct PickOptions {
       /// Objects on a locked layer reach the command too, which must check
       /// them before it changes anything.
       bool lockedObjects{false};
       /// Selection only: every gesture that finds something is sent at once as
       /// a SelectionInput, without the "n found" messages, and the question
       /// stays. Enter sends an empty one.
       bool eachGesture{false};
       friend bool operator==(const PickOptions&, const PickOptions&) = default;
   };
   ```

   - **La partenza** ha `lockedObjects`: il comando la legge soltanto, e non la passa mai
     all'editor.
   - **Le destinazioni** hanno tutti e due: il comando guarda il layer di ogni oggetto e
     rifiuta i bloccati, con il messaggio del punto 6.
   - Senza queste opzioni non cambia niente: per tutti gli altri comandi vale la regola
     dell'ADR 0032, con `1 was on a locked layer.` L'eccezione di `MATCHPROP` è scritta
     anche lì, ai punti 1 e 3.
3. **Sempre:** layer, colore, tipo di linea, scala del tipo di linea, spessore di
   linea. AutoCAD copia anche lo spessore dell'oggetto (gruppo 39, *Thickness*) e
   la trasparenza: qui no, perché per `CHPROP` arrivano con la 0.9
   ([comandi.md](../../parita/comandi.md)); l'oggetto di destinazione tiene i suoi.
4. **Fra oggetti dello stesso tipo**, in più:

   | Tipo | Proprietà |
   |---|---|
   | `TEXT`, `MTEXT`, `ATTDEF`, anche fra loro | stile, altezza e **rotazione**; fra `TEXT` e `ATTDEF` anche larghezza e obliquo. Da `MTEXT` a `TEXT` larghezza e obliquo della destinazione restano, anche se lo stile ne ha altri |
   | quote | stile di quota e variabili sovrascritte; la quota si rigenera |
   | retini | motivo, scala, angolo, isole, anche fra pieno e a righe; le righe si ricalcolano con l'origine della destinazione |
   | polilinee | larghezza costante e generazione del tipo di linea |

   Il resto non cambia: mai il valore di un testo, la geometria, i punti. Angolo,
   isole e origine dei retini sono uguali in tutto il disegno di prova, quindi
   AutoCAD non li conferma: la regola è nostra, e RT10 non li usa.
5. **Fuori:** la finestra *Settings*. La domanda di AutoCAD ha l'opzione
   *Settings*: qui il testo resta senza.
6. Un oggetto su un layer bloccato non cambia: `Destination object on a locked
   layer. Cannot be updated.`, e la domanda torna. L'oggetto di partenza può stare
   su un layer bloccato, e la destinazione finisce su quel layer. Con una finestra che
   prende più oggetti, uno o più bloccati, gli altri cambiano e il messaggio si scrive
   una volta: non è registrato, la regola è nostra, e RT10 non lo usa.
7. Un passo di annullamento `Match Properties` per tutto il comando; Esc tiene
   quello che è già cambiato
   ([ADR 0015](../../adr/0015-esc-conserva-il-lavoro.md)).

## Regole della tappa che valgono qui

- **Tipi che non conosce:** la visita ha un ramo generico, che copia le sole proprietà generali. Così PT3, che
  aggiunge tre tipi nello stesso periodo, compila senza toccare questo file.
- Richieste e messaggi in inglese, dalla cronologia di `autocad-matchprop-align` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- Un cambio di layer segue le regole dell'[ADR 0023](../../adr/0023-layer-e-proprieta.md).
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- Una linea verso cerchio, testo e quota; testo ruotato verso testo e `MTEXT`;
  `MTEXT` verso testo; quota con una
  variabile sovrascritta; retino pieno verso retino a righe; polilinea con
  larghezze per vertice; destinazione uguale alla partenza; Esc dopo due oggetti.
- Partenza su un layer bloccato, scelta e rimasta com'era; destinazione su un layer
  bloccato, rifiutata e rimasta com'era, poi una buona nella stessa domanda; una finestra
  con dentro tutte e due.
- Nel runner: una domanda `Object` e una `Selection` senza opzioni rifiutano ancora i
  layer bloccati, con i messaggi di prima; una finestra vuota non risponde alla domanda.

## Fatto quando

- I casi di RT10 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/matchprop/generali-e-testi/script.tgs
OPEN
ingresso.dxf
MATCHPROP
0,0
100,0
100,40

!report
```

`ingresso.dxf` ha una linea con tutte le proprietà generali diverse da quelle di
partenza, e come destinazioni un cerchio e un testo. Righe da controllare, in
`entities:` del rapporto (le domande non vedono un disegno cambiato da uno script, e
`properties` non mostra le proprietà generali né copre le polilinee):

- **generali:** nel `CIRCLE` e nel `TEXT` `layer=`, `color=`, `linetype=`, `ltscale=` e
  `lineweight=` della linea; `thickness=` resta quello di prima;
- **specifiche**, in un secondo caso da testo a testo: `style=`, `height=`,
  `rotation=`, `width-factor=` e `oblique=`; con `value=` e `position=` uguali a prima.
  Nei casi delle altre righe della tabella: `overrides=` delle quote, `pattern=` e
  `scale=` dei retini, `width=` delle polilinee;
- **layer bloccati**, in un terzo caso: `messages:` con il rifiuto, e il `layer=` che
  la destinazione prende da una partenza bloccata;
- `undo:` con il solo passo `Match Properties`.

- **Strumenti:** righe normali su `main`.
- **Dipendenze:** la fonte `autocad-matchprop-align`; `ingresso.dxf` lo scrive
  RT10.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** le proprietà di [rapporto.md](../../verifica/rapporto.md),
  «Tappa 0.5» e «Tappa 0.6: layer e proprietà»; ADR 0032, punto 1.
