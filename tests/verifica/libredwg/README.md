<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 The Tecnigrafo authors -->

# LibreDWG nella CI Linux

Il job `verifica` costruisce e conserva in cache gli eseguibili separati
`dwgread` e `dwg2dxf` di **LibreDWG 0.15** (`a8f182c`). Dopo il download delle
fonti, il passo `LibreDWG reads the DWG sources` esegue `dwgread -O JSON`
su ogni fonte dichiarata con `"format": "dwg"`, con un massimo di 60 secondi
per file. Il controllo passa se il comando esce con 0 e non scrive righe
`ERROR` su standard error. Se mancano fonti DWG, il passo lo segnala e passa.

LibreDWG è solo un controllo di leggibilità. Il DXF gemello di AutoCAD resta
il riferimento e l'output JSON di LibreDWG viene scartato. Gli eseguibili
sono separati da Tecnigrafo e dai suoi test C++ (ADR 0062, punto 16).

Per aggiornare LibreDWG, segui la revisione delle fonti alla pausa fra tappe
([ADR 0062, punto 18](../../../docs/adr/0062-dwg-lettura-e-scrittura.md#18-come-si-seguono-le-fonti)).
Nel job `verifica` aggiorna insieme `LIBREDWG_VERSION`, `LIBREDWG_COMMIT` e
`LIBREDWG_SHA256`. Calcola lo SHA-256 dell'archivio GitHub del nuovo commit e
aggiorna la release indicata qui. L'archivio non include il sottomodulo
`jsmn` usato dalla build di LibreDWG. Prendi `LIBREDWG_JSMN_COMMIT` dal
sottomodulo della nuova release e calcola `LIBREDWG_JSMN_SHA256` sul suo
`jsmn.h`. La chiave della cache comprende release e commit di LibreDWG.
Verifica nella CI le versioni dei due eseguibili e l'esito della lettura delle
fonti DWG.

Da radice, con Python 3 e dopo il download delle fonti:

```sh
python3 tests/verifica/libredwg/leggi_test.py -v
python3 tests/verifica/libredwg/leggi.py build/verifica-sorgenti /path/to/dwgread
```
