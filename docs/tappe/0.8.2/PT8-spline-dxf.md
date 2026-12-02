# [0.8.2-PT8] `io`: la `SPLINE` nel DXF e nel formato nativo

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[0.8.2-RT8]` (#…), agente claude, fascia leggera
- **Dipende da:** PT2 (oracolo), PT6, PT7, RT8
- **Modulo:** `io`
- **Da leggere:** [ADR 0059](../../adr/0059-spline.md), punti 1 e 4;
  [ADR 0018](../../adr/0018-conservazione-dati-non-gestiti.md), punti 3–5;
  [ADR 0006](../../adr/0006-modello-dati-dwg-e-formato-cadx.md) (si conserva tutto);
  `io/src/dxf_ellipse.cpp` (come è fatto un codec, con `splitEntityGroups`,
  `writePlacement`, `writeEntityTail`), `io/src/dxf_entities.cpp`,
  `io/src/dxf_entity_common.hpp`; la scheda [PT6](PT6-spline-core.md)
  (`supported`), [PT7](PT7-rapporto.md) (le righe che i casi confrontano);
  [dxf-di-prova.md](dxf-di-prova.md)

## File

- `io/src/dxf_spline.cpp` (nuovo)
- `io/src/dxf_entities.cpp`, `io/src/dxf_entity_common.hpp`, `io/CMakeLists.txt`
  (file comuni: una riga per il codec)
- `tests/io/dxf_spline_test.cpp` (nuovo), `tests/CMakeLists.txt` (file comune)
- `tests/verifica/oracolo/ezdxf_attesi.py` (solo l'elenco dei tipi attivi:
  `SPLINE`)
- `tests/verifica/casi/**/domande.tgq` (solo le righe `? count` e
  `? unhandled` che cambiano, copiate dal log dell'oracolo; elenco sotto)

## Cosa fare

1. **Lettura** di `SPLINE` (ADR 0059, punto 1): marcatore `AcDbSpline`; 70, 71,
   72, 73, 74, 42, 43 una volta ciascuno; 44 al più una volta (AutoCAD lo
   scrive solo con i punti di passaggio: le spline per vertici di
   `autocad-spline-vertici` e quelle che li hanno persi non lo hanno; senza 44
   `fitTolerance` è vuota); 12/22/32 e 13/23/33 al più una volta; 40 ripetuto (i nodi), 41 ripetuto (i pesi), 10/20/30 e 11/21/31
   ripetuti nell'ordine del file. Il codec associa e valida X, Y e Z di ogni
   punto prima di qualunque separazione in `geometry` e `extras.placement`:
   non usa `splitEntityGroups` in una forma che perda la posizione relativa
   dei gruppi. Resta **non gestita** (tutti i gruppi
   grezzi, ADR 0018, punto 3) una spline con: un valore che manca o non è un
   numero; i conteggi 72, 73, 74 diversi dai gruppi letti; pesi presenti ma
   non uno per punto; una normale 210/220/230 diversa da `(0,0,1)`; Z diverse
   fra i punti di controllo e di passaggio, o diverse da 0 nelle tangenti; una
   spline che `core::supported` rifiuta (PT6). La Z comune va in `Spline::z`;
   la normale `(0,0,1)`, quando c'è, resta fra i gruppi di posizione degli
   `extras`, come fa l'ellisse con la sua estrusione. L'assenza della normale
   letta resta distinta dalla normale predefinita emessa per un'entità nuova.
   Gli altri gruppi in `extras`.
2. **Scrittura** nell'ordine del riferimento DXF e di AutoCAD
   (`autocad-spline-passaggi.dxf`): `100 AcDbSpline`, la normale (quella letta,
   oppure `210 0`, `220 0`, `230 1` per una spline nuova, come AutoCAD), 70, 71,
   72, 73, 74, 42, 43, 44 (solo con `fitTolerance`), le tangenti, i nodi, i
   pesi, i punti di controllo con la loro Z, i punti di passaggio con la loro Z,
   poi il resto dell'entità. Una spline letta e non toccata si riscrive uguale,
   gruppo per gruppo, tranne la forma dei numeri.
3. **Spline per passaggi con nodi *Square root* o *Uniform*** (bit 64 o 128):
   si scrivono **senza** punti di passaggio, tangenti e 44, con i bit di 70
   come sono, come AutoCAD (ADR 0059, punto 5; decisione D7 del 2026-12-01):
   AutoCAD rifà con *Chord* ogni spline che li ha (`autocad-spline-sqrt`).
   Lo stesso per una spline con i bit 1, 2 e 2048 insieme (chiusa e periodica
   della `SPLINE` nuova o di *Close* di `SPLINEDIT`, `70` 3115: F2 di
   `autocad-spline-cv-a-mano`, F1 di `autocad-splinedit`; decisione D14 del
   2026-12-02); la chiusa con tangente della `SPLINE` della console (`70`
   1067, S6–S8 di `autocad-spline-passaggi`) si scrive con i suoi punti.
   Lo stesso, infine, per una spline con `fitByTecnigrafo` (decisione D11 del
   2026-12-02: AutoCAD rifà dai punti di passaggio ogni spline con tolleranza
   che li ha, `autocad-spline-tolleranza`); le spline lette da un file hanno
   il campo spento e si riscrivono con i loro punti (S5, S8).
   Il modello in memoria non cambia.
4. **Nei blocchi** e nel **formato nativo** `.cadx` (che contiene un DXF) vale
   lo stesso codec, senza righe proprie.
5. Aggiungere `SPLINE` all'elenco dei tipi attivi nell'oracolo ezdxf e, nella
   stessa pull request, aggiornare dal log dell'oracolo le righe `count` e
   `unhandled` dei casi che cambiano: l'eccezione del 2026-11-16 per i tipi che
   diventano gestiti ([DECISIONI.md](../../DECISIONI.md); come PT48 della 0.8).

## Regole della tappa che valgono qui

- Si conserva tutto ciò che non si gestisce (ADR 0006): una spline non
  gestita resta com'è, gruppo per gruppo.
- File comuni: `io/src/dxf_entities.cpp`, `io/src/dxf_entity_common.hpp`,
  `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- `dxf_spline_test.cpp`: giro senza perdite di S1, S2, S5, S6, R1, VC, G1, K2
  (dati dei file di prova); una spline con Z 7,5; ognuna delle condizioni del
  punto 1 che la lascia non gestita, con i gruppi grezzi intatti; in
  particolare il primo controllo senza 30 e il secondo con 30 duplicato non
  passa per il solo conteggio totale; una spline
  nuova scritta con la normale e senza 44; una spline con punti di passaggio e
  `70` 3115 scritta senza (D14), una con `70` 1067 scritta con i suoi (S6);
  la quadratica razionale della scheda PT6 con `70=8` gira conservando i tre
  gruppi 41 e il bit 4 spento, e `pointAt(0.5)` resta
  `(√2/2,√2/2)` entro 1e-15; una normale assente gira ancora assente, mentre
  una spline nuova riceve `(0,0,1)`.
- Il giro completo scrittura → lettura: una spline per vertici senza 44 (V3);
  una spline scritta senza punti di passaggio per D7 (K2), D11
  (`fitByTecnigrafo`) e D14 (F2), che si rilegge uguale tranne i dati di
  passaggio (assenti, con i segnali scritti) e `fitByTecnigrafo` (spento).

## Fatto quando

- I casi di RT8 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/spline/dxf-autocad/domande.tgq
; oracle: ezdxf
D = DXF source=autocad-spline-passaggi
? count D
? unhandled D
? entity D 8D
? roundtrip D
? roundtrip D as=cadx
B = DXF source=autocad-spline-blocco
? entity B AD
? generated B <handle di I1>
```

Righe da controllare: le `SPLINE` di tutti i nove file con `? entity` (S2 con
le tangenti, S5 con la tolleranza, R1 razionale, VC periodica, K2 senza punti
di passaggio); il giro identico in DXF e in `.cadx`; la `? generated` di I1
(la spline del blocco sotto la scala `(2, 1)`, senza punti di passaggio, che
verifica anche PT6); in un caso a parte, con uno script, `MOVE`, `ROTATE`,
`SCALE` e `MIRROR` di S2 letta dal file e le righe che ne escono (PT6, punto
4).

- **Strumenti:** `entity`, `count`, `unhandled`, `generated` e `roundtrip` su
  `main`; la riga `SPLINE` dal pacchetto PT7 e dall'oracolo di PT2, che stanno
  in «Dipende da» (strada **A**). Le fonti le aggiunge RT3 (piano, «Fonti dei
  riferimenti»).
- **Dipendenze:** PT6 (le trasformazioni), PT7 (le righe); nessun comando
  nuovo.
- **Fonte:** i nove DXF della #921, letti con l'oracolo; le trasformazioni di
  `autocad-break-lengthen` per i nodi e i punti di passaggio dopo `SCALE`,
  `ROTATE` e `MIRROR` (D4).
- **Risposte condivise:** `count` e `unhandled` cambiano nei casi già uniti
  che leggono un DXF con una `SPLINE` valida: oggi
  `dxf/r11-public` (`SPLINE 1` in `unhandled`, se la spline di quel file è nel
  piano e valida). `import-blocco/entita-non-spostabile` ha una `SPLINE`
  scritta a mano senza punti di controllo: resta non gestita e il caso non
  cambia. Cercato anche nei `dati.dxf` scritti a mano di `tests/verifica/casi/`
  (gruppo `SPLINE`): nessun altro. PT8 li aggiorna dal log dell'oracolo (punto
  5), senza `in-attesa`.
- **Regole già scritte:** ADR 0018, punti 3–5 (che cosa resta grezzo e la
  posizione); ADR 0059, punto 4 (i punti di passaggio sotto `(2, 1)`);
  rapporto.md, la riga `SPLINE`.
