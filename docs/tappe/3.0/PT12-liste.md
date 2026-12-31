# [3.0-PT12] `schematic`: distinta, lista dei fili e piano dei morsetti

- **Tappa:** 3.0 — [piano](../3.0-modello-degli-schemi.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** claude
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[3.0-RT12]` (#…), agente codex
- **Dipende da:** PT10, RT12
- **Modulo:** `schematic`
- **Da leggere:** [ADR 0066](../../adr/0066-modello-degli-schemi.md), punto 11; [PT4](PT4-scheletro-e-domande.md);
  [REGOLE-NUMERICHE.md](../../REGOLE-NUMERICHE.md), sezione 4, punto sull'ordine delle sigle

## File

- `schematic/include/tg/schematic/lists.hpp`, `schematic/src/lists.cpp`
- `schematic/questions/list_questions.cpp`
- `tests/schematic/lists_test.cpp`
- gli altri file di `schematic/src/`, solo per un difetto che il caso dell'esempio fa
  vedere: la pull request dice quale

## Cosa fare

1. **La distinta**, una riga per componente:
   `=A1+Q1-K1 class=coil desc="Contattore pompa" mfr="" partno=""`.
   - I dati vengono dal primo simbolo del componente che li ha: il `master`, poi gli altri.
   - Una parte con un `TG_PARTNO` suo ha una riga dopo il componente. Senza, non compare.
   - I rimandi di foglio, le etichette e i simboli senza sigla non ci sono.
2. **La lista dei fili**, una riga per collegamento:
   `number="101" potential="" domain=electrical ports==A1+P1-S0:12,=A1+Q1-F2:95`.
   Le porte hanno la sigla completa; una parte ha la sua, non quella del componente.
   Un simbolo senza sigla si scrive con il suo tipo fra parentesi, `(silencer)`.
3. **Il piano dei morsetti** di una morsettiera, una riga per morsetto:
   `1 a==A1+Q1-K1:A2 a-wire="104" b==A1+M1-Y1:A1 b-wire="104" potential=""`. Il lato `a`
   è la porta 1, `b` la porta 2. Più porte da un lato si separano con la virgola.
4. **L'ordine:** la distinta per `=`, `+`, poi prodotto; i fili per numero, quelli senza in
   fondo nell'ordine del modello; i morsetti per numero. Sempre l'**ordine naturale**:
   `-K2` prima di `-K10`.

## Regole della tappa che valgono qui

- Le liste sono dati, non testo impaginato: la scrittura in un file è di un'altra tappa.
- **Il caso `schemi/esempio-completo`** è il controllo dell'insieme: distinta, fili e
  morsetti dei due disegni, ricavati **dal disegno**, con ezdxf e a occhio dalla stampa,
  senza guardare le risposte degli altri RT. I rimandi degli stessi disegni li verifica
  RT11. Se contraddice un caso già unito, è un riferimento da contestare, non codice da
  adattare ([pacchetto.md](../../agenti/pacchetto.md)).
- Con tre o più porte la riga le elenca tutte: non si inventano i fili.

## Test richiesti

- Ordine naturale: `-K2`, `-K10`, `-K10a`, `1V2`, `1V10`; lettere maiuscole e minuscole.
- Bobina con e senza codice articolo; componente i cui dati stanno sul secondo simbolo.
- Morsetto con un lato vuoto, con due fili su un lato.

## Fatto quando

- I casi di RT12 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/schemi/esempio-completo/domande.tgq
E = DXF source=schemi-elettrico
P = DXF source=schemi-pneumatico
S = SCHEMATIC E P
? sch-bom S -> …
? sch-wires S -> …
? sch-terminals S "=A1+Q1-X1" -> …
? sch-warnings S kinds=orphan-slave,near-miss,unnumbered-wire -> …
```

- **Strumenti:** le domande annunciate da PT4.
- **Dipendenze:** i due disegni d'esempio; PT10. L'ordine naturale si prova anche a mano.
- **Risposte condivise:** nessuna che cambi. Gli avvisi del caso arrivano già con PT8–PT10 e da lì si confrontano, ma il caso resta in attesa per le liste: lo fa passare PT12, che lo toglie.
- **Regole già scritte:** le sigle come le scrive `toString`; `desc`, `mfr` e `partno` fra virgolette come i testi del rapporto.
