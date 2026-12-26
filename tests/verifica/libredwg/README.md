<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 The Tecnigrafo authors -->

# LibreDWG nella CI Linux

Il job `verifica` costruisce e conserva in cache gli eseguibili separati
`dwgread` e `dwg2dxf` di **LibreDWG 0.15** (`a8f182c`). Dopo il download delle
fonti, il passo `LibreDWG reads the DWG sources` esegue `dwgread -O JSON`
su ogni fonte dichiarata con `"format": "dwg"`, con un massimo di 60 secondi
per file. Il controllo passa se il comando esce con 0 e non scrive righe
`ERROR` su standard error, salvo gli errori noti qui sotto. Se mancano fonti
DWG, il passo lo segnala e passa.

LibreDWG è solo un controllo di leggibilità. Il DXF gemello di AutoCAD resta
il riferimento e l'output JSON di LibreDWG viene scartato. Gli eseguibili
sono separati da Tecnigrafo e dai suoi test C++ (ADR 0062, punto 16).

## Errori noti di LibreDWG

Un file sano che LibreDWG non sa leggere del tutto si dichiara in
`KNOWN_ERRORS` di `leggi.py`, con il nome della fonte e la riga `ERROR` che
`dwgread` scrive, anche ripetuta. Il passo lo segna `known LibreDWG error` e
passa solo se ogni riga `ERROR` è esattamente quella e il comando esce con 0. Se l'errore cambia o
sparisce, il passo fallisce: si riguarda il file, o si toglie la voce. Una voce
nuova la decide il responsabile.

| Fonte | Errore con LibreDWG 0.15 | Perché il file è sano |
|---|---|---|
| `dwg-blocchi-2018` | `ERROR: bit_read_RC buffer overflow at 54.3 >= 0`, 9 volte | l'`AUDIT` di AutoCAD trova 0 errori; [dwg-analisi](https://github.com/Matleyx78/dwg-analisi/tree/e8a419e) ha lo stesso errore, con la stessa release; le versioni 2010 e 2013 dello stesso disegno si leggono senza errori |

## Aggiornare LibreDWG

Per aggiornare LibreDWG, segui la revisione delle fonti alla pausa fra tappe
([ADR 0062, punto 18](../../../docs/adr/0062-dwg-lettura-e-scrittura.md#18-come-si-seguono-le-fonti)).
Nel job `verifica` aggiorna insieme `LIBREDWG_VERSION`, `LIBREDWG_COMMIT` e
`LIBREDWG_SHA256`. Calcola lo SHA-256 dell'archivio GitHub del nuovo commit e
aggiorna la release indicata qui. L'archivio non include il sottomodulo
`jsmn` usato dalla build di LibreDWG. Prendi `LIBREDWG_JSMN_COMMIT` dal
sottomodulo della nuova release e calcola `LIBREDWG_JSMN_SHA256` sul suo
`jsmn.h`. La chiave della cache comprende release e commit di LibreDWG.
Verifica nella CI le versioni dei due eseguibili e l'esito della lettura delle
fonti DWG. Se un errore noto è stato corretto, togli la sua voce da
`KNOWN_ERRORS` e dalla tabella.

## Prova in locale

Da radice, con Python 3 e dopo il download delle fonti:

```sh
python3 tests/verifica/libredwg/leggi_test.py -v
python3 tests/verifica/libredwg/leggi.py build/verifica-sorgenti /path/to/dwgread
```
