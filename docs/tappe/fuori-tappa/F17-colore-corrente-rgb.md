<!--
SPDX-License-Identifier: GPL-3.0-or-later
Copyright (C) 2026 The Tecnigrafo authors
-->

# [F17] `io`: il colore corrente RGB nell'intestazione DXF

- **Tappa:** fuori tappa, per correggere un difetto delle tappe chiuse
  (decisione del responsabile del 2027-01-01)
- **Issue:** #1482
- **Difficoltà:** facile
- **Modello e impegno della scheda:** medio, impegno medio
- **Riferimenti:** la prova del responsabile in AutoCAD 2021 del 2027-01-01
  e i test di unità
- **Dipende da:** —

## Perché

Con un colore corrente RGB impostato da `-COLOR` con l'opzione Truecolor,
Tecnigrafo scrive i gruppi 62 e 420 in `$CECOLOR`. AutoCAD 2021 scrive lì
solo il 62 e scarta il disegno di Tecnigrafo con «Error 372 in drawing
header». Il difetto è già presente nella 0.8.3.

## Regola

1. In ogni versione DXF e nel `drawing.dxf` dei `.cadx`, `$CECOLOR` si
   scrive con il solo gruppo 62. Per un RGB si usa l'indice più vicino
   (`nearestAci`, [ADR 0024](../../adr/0024-colori.md), punto 4).
2. Alla riapertura il colore corrente è quell'indice. Gli oggetti già
   disegnati conservano il loro RGB nel gruppo 420.
3. I file delle versioni precedenti con il 420 in `$CECOLOR` si leggono ancora
   come RGB e si riscrivono con il solo 62.
4. Il salvataggio conserva il colore corrente RGB nella sessione. Per il DWG
   resta valida la regola del suo formato.

## File

- `io/src/dxf_header.cpp`
- `tests/io/dxf_tables_test.cpp` e `tests/io/cadx_test.cpp`
- [ADR 0023](../../adr/0023-layer-e-proprieta.md), punto 3 e riga **Precisazione:**
- [Manuale di COLOR](../../manuale/comandi.md#colore-corrente-color),
  [DECISIONI.md](../../DECISIONI.md) e questa scheda

## Test richiesti

- In DXF e in `.cadx`, salvare un disegno nuovo o letto con colore corrente
  RGB `254,0,0` scrive solo `62 = 1` in `$CECOLOR`. Alla riapertura il colore
  corrente è ACI 1, mentre il documento appena salvato conserva il suo RGB.
- Un file precedente con `62 = 3` e `420 = 16646144` in `$CECOLOR` si legge
  con colore corrente RGB `254,0,0`. La riscrittura produce solo `62 = 1`,
  in ciascuna versione DXF supportata e nel DXF interno al `.cadx`.
- Una linea RGB `254,0,0` conserva il gruppo 420 con valore `16646144` e si
  riapre con lo stesso RGB.

## Fatto quando

- I test sono presenti e la CI è verde. I casi di `tests/verifica/` restano
  uguali. Se un caso cambia, ci si ferma.
- **Prova in AutoCAD del responsabile:** un disegno nuovo con colore corrente
  RGB, salvato in DXF e via `.cadx`, si apre con 0 errori di `AUDIT`.
