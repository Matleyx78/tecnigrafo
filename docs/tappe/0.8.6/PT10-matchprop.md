# [0.8.6-PT10] `cmd`: `MATCHPROP`

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.6-RT10]` (#…), agente codex
- **Dipende da:** PT2, RT10
- **Modulo:** `cmd`
- **Da leggere:** `cmd/src/commands/chprop_command.cpp`; `edit/include/tg/edit/editor.hpp`
  (`setProperties`, `replace`); `core/include/tg/core/entity_properties.hpp`,
  `core/include/tg/core/dimension.hpp`, `hatch.hpp`, `text.hpp`; i disegni di
  `autocad-matchprop-align`

## File

- `cmd/include/tg/cmd/commands/matchprop_command.hpp`,
  `cmd/src/commands/matchprop_command.cpp`
- `tests/cmd/matchprop_command_test.cpp`

## Cosa fare

`MATCHPROP` (alias `MA`, anche `PAINTER`; decisione D4).

1. **L'oggetto di partenza:** una domanda `Object`. Poi la cronologia elenca le
   impostazioni attive e chiede gli oggetti di destinazione, finché Invio. Ogni
   gesto di selezione si applica subito.
2. **Sempre:** layer, colore, tipo di linea, scala del tipo di linea, spessore.
3. **Fra oggetti dello stesso tipo**, in più:

   | Tipo | Proprietà |
   |---|---|
   | `TEXT`, `MTEXT`, `ATTDEF`, anche fra loro | stile e ciò che il disegno di prova mostra (altezza, larghezza, obliquo) |
   | quote | stile di quota e variabili sovrascritte; la quota si rigenera |
   | retini | motivo, scala, angolo, isole; le righe si ricalcolano, l'origine secondo il disegno di prova |
   | polilinee | larghezza costante e generazione del tipo di linea |

   Il resto non cambia: mai il valore di un testo, la geometria, i punti.
4. **Fuori:** la finestra *Settings*. La domanda di AutoCAD ha l'opzione
   *Settings*: qui il testo resta senza.
5. Un oggetto su un layer bloccato non cambia, con il messaggio della selezione.
   L'oggetto di partenza può stare su un layer bloccato, se `autocad-matchprop-align`
   lo conferma: altrimenti si comporta come le altre domande `Object`.
6. Un passo di annullamento `Match Properties` per tutto il comando; Esc tiene
   quello che è già cambiato
   ([ADR 0015](../../adr/0015-esc-conserva-il-lavoro.md)).

## Regole della tappa che valgono qui

- **Tipi che non conosce:** la visita ha un ramo generico, che copia le sole proprietà generali. Così PT3, che
  aggiunge tre tipi nello stesso periodo, compila senza toccare questo file.
- Richieste e messaggi in inglese, dalla cronologia di `autocad-matchprop-align` ([dxf-di-prova.md](dxf-di-prova.md)). Dove questa scheda dice «come la cronologia» e AutoCAD fa altro da ciò che è scritto qui, vale AutoCAD: lo si scrive nella issue e si corregge la scheda.
- Un cambio di layer segue le regole dell'[ADR 0023](../../adr/0023-layer-e-proprieta.md).
- Il comando si registra nel file della sua famiglia, preparato da PT2: `cmd/src/builtin_commands.cpp` non si tocca.

## Test richiesti

- Una linea verso cerchio, testo e quota; testo verso `MTEXT`; quota con una
  variabile sovrascritta; retino pieno verso retino a righe; polilinea con
  larghezze per vertice; destinazione uguale alla partenza; Esc dopo due oggetti.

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

Domande: `properties` di ogni oggetto di destinazione.

- **Strumenti:** `properties` su `main`.
- **Dipendenze:** la fonte `autocad-matchprop-align`; `ingresso.dxf` lo scrive
  RT10.
- **Risposte condivise:** nessuna.
- **Regole già scritte:** le proprietà di [domande.md](../../verifica/domande.md),
  «Layer e proprietà».
