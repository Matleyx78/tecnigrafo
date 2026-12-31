# [3.0-PT6] `schematic`: domini, simboli e porte

- **Tappa:** 3.0 — [piano](../3.0-modello-degli-schemi.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[3.0-RT6]` (#…), agente codex
- **Dipende da:** PT4, RT6
- **Modulo:** `schematic`
- **Da leggere:** [ADR 0066](../../adr/0066-modello-degli-schemi.md), punti 3 e 4; [PT4](PT4-scheletro-e-domande.md);
  `core/include/tg/core/insert.hpp` (`attributesOf`, `insertTransform`);
  [ADR 0045](../../adr/0045-blocchi-e-attributi.md), punto 6

## File

- `schematic/include/tg/schematic/domain.hpp`, `schematic/src/domain.cpp`
- `schematic/include/tg/schematic/symbol.hpp`, `schematic/src/symbol.cpp`
- `schematic/questions/symbol_questions.cpp`
- `tests/schematic/domain_test.cpp`, `tests/schematic/symbol_test.cpp`

## Cosa fare

1. **I tre domini**, come dati:

   | | `electrical` | `pneumatic` | `hydraulic` |
   |---|---|---|---|
   | `TG_MEDIUM` | — | `air` | `oil` |
   | Lettera | — | `P` | `H` |
   | Grandezza | potenziale | pressione | pressione |
   | Layer | `TG_EL_WIRES` | `TG_PN_LINES` | `TG_HY_LINES` |
   | Famiglie | `coils`, `aux_contacts`, `power_contacts`, `control`, `protection`, `supply`, `loads`, `connections`, `sensors` | — | — |
   | Passano il potenziale | `terminal` | — | — |
   | Tipo di linea di pilotaggio | — | `TG_PILOT` | `TG_PILOT` |
   | Ripetibili | — | `position_marker` | `tank`, `position_marker` |

   Funzioni delle porte: in pneumatica `1` alimentazione, `2` e `4` utilizzi, `3` e `5`
   scarichi, `10`, `12` e `14` pilotaggi; in idraulica `P` alimentazione, `T` ritorno, `A`
   e `B` utilizzi, `X` e `Y` pilotaggi, `L` drenaggio. Le altre sono generiche.
2. **Un simbolo** è un `INSERT` del disegno con `TG_CLASS`, letto con `attributesOf`. Se un
   attributo compare due volte vale il primo, come `findAttribute`. Un blocco che manca
   non dà simboli.
3. **Il ruolo** viene da `TG_CLASS` per fogli, etichette e rimandi (`sheet`,
   `potential_label`, `wire_label`, `location_label`, `folio_reference` con
   `TG_FUNCTION`), altrimenti da `TG_ROLE`. Senza `TG_ROLE` è semplice.
4. **Il dominio** nell'ordine dell'ADR: `TG_DOMAIN<n>`, `TG_DOMAIN`, `TG_MEDIUM`,
   `TG_CATEGORY`. Fogli ed etichette non ne hanno, e non danno avvisi. Un `TG_DOMAIN` con
   un valore che nessun dominio ha è come se mancasse il dominio, con l'avviso.
5. **Le porte:** `TG_PIN<n>` con `n` da 1. La direzione `N`, `E`, `S`, `W` si porta nel
   disegno con la parte lineare della trasformazione dell'inserimento, normalizzata: una
   specchiatura la specchia. Per il morsetto il nome è `TG_TERMINAL` su tutte le porte.
6. **L'ordine:** per disegno, poi per handle; le porte per numero.

## Regole della tappa che valgono qui

- Il file delle domande di questo passo dichiara realizzati i suoi tipi di avviso
  ([PT4](PT4-scheletro-e-domande.md), sezione 4): prima `sch-warnings` non li sa chiedere.
- Nessun `if` su un dominio nel motore: solo i dati della tabella. Un **dominio di prova**
  nei test, con nomi e famiglie inventati, si legge senza cambiare una riga di `src`.
- Si leggono anche i simboli su layer spenti o congelati: nascondere non è cancellare.

## Test richiesti

- Simbolo ruotato di 90°, specchiato, con scala 2 e con scala diversa in X e Y: posizione
  e direzione delle porte.
- `TG_DOMAIN<n>` su una porta sola; ladder e GRAFCET fuori, con `unknown-domain`.
- Un simbolo con le porte 1 e 3 senza la 2; una direzione `Q`.

## Fatto quando

- I casi di RT6 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/schemi/simboli-avviamento/domande.tgq
D = DXF source=elettrico-avviamento-diretto
S = SCHEMATIC D
? sch-symbols S -> …
? sch-ports S D:<handle di -K1, bobina> -> …
? sch-warnings S kinds=unknown-domain,bad-symbol -> none
# casi/schemi/simboli-a-mano/domande.tgq
!block "V" base=0,0
A1 = ATTDEF position=0,0 height=1.8 value="S" tag="TG_PIN1" prompt="" invisible=yes constant=yes
A2 = ATTDEF position=0,0 height=1.8 value="valve" tag="TG_CLASS" prompt="" invisible=yes constant=yes
A3 = ATTDEF position=0,0 height=1.8 value="air" tag="TG_MEDIUM" prompt="" invisible=yes constant=yes
!endblock
V1 = INSERT block="V" insertion=10,20 rotation=90
S = SCHEMATIC definitions
? sch-ports S V1 -> …
```

- **Strumenti:** le domande annunciate da PT4.
- **Dipendenze:** `elettrico-avviamento-diretto`, già in `sorgenti.json`; `schemi-cilindro` (piano, sezione 5).
- **Risposte condivise:** nessuna: le domande sono nuove, e gli avvisi si chiedono con `kinds=`.
- **Regole già scritte:** un `ATTDEF` costante vale come un attributo dell'inserimento (`attributesOf`): in un caso scritto a mano anche `TG_REF` si dichiara così, perché le definizioni non hanno gli `ATTRIB`. Gli handle si leggono con ezdxf.
