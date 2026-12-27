# [0.8.3-PT34] `io`: `ELLIPSE` con normale −Z nel sistema globale

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** facile
- **Agente:** codex
- **Modello e impegno:** leggero; impegno medio
- **Riferimenti:** issue `[0.8.3-RT34]` (#…), agente claude, fascia leggera
- **Dipende da:** RT34
- **Modulo:** `io` (il codec DXF, non il DWG)
- **Da leggere:** [ADR 0052](../../adr/0052-ellisse.md), punto 1;
  [ADR 0018](../../adr/0018-conservazione-dati-non-gestiti.md), punto 5; la
  scheda [PT48 della 0.8](../0.8/PT48-ellisse.md), punto 7;
  `io/src/dxf_ellipse.cpp` e `tests/io/dxf_ellipse_test.cpp`

## File

- `io/src/dxf_ellipse.cpp`
- `tests/io/dxf_ellipse_test.cpp`

## Cosa fare

È la correzione decisa dal responsabile il 2026-12-27 nella #1239
([DECISIONI.md](../../DECISIONI.md), «`ELLIPSE` con normale −Z: centro e asse
sono globali»). Nel DXF il centro (10/20) e l'asse maggiore (11/21) di una
`ELLIPSE` sono già nel sistema globale; il codec di oggi li specchia in X, e
un'ellisse specchiata con `MIRROR` di AutoCAD si vede dall'altra parte
dell'asse Y.

1. **Lettura** con estrusione `(0,0,-1)`: centro e asse maggiore restano i
   valori dei gruppi 10/20 e 11/21. L'asse minore di AutoCAD è normale × asse
   maggiore, cioè gira al contrario di quello del modello: il punto di
   parametro `t` del file ha parametro `−t` nel modello. Quindi inizio = −fine
   e fine = −inizio, poi le regole di oggi (`settleParameters`: il giro intero
   è 0 e 2π, un arco ha i parametri in [0, 2π)).
2. **Scrittura** con la conversione inversa: centro e asse come nel modello,
   41 = −fine riportato in [0, 2π) e 42 = 41 + l'ampiezza; il giro intero 0 e
   2π.
3. Quota Z, 31, estrusione e gli altri gruppi si conservano come oggi.
   `flippedExtrusion` continua a dire che l'estrusione è `(0,0,-1)`.
4. Non cambia nient'altro: i lati d'ellisse di un `HATCH` sono nel sistema
   dell'oggetto e si specchiano ancora, come cerchi, archi, polilinee, testi,
   `SOLID` e inserimenti (ADR 0018, punto 5).

## Regole della tappa che valgono qui

- File comuni: nessuno.
- Non dipende dalla lettura del DWG e non la tocca: un DWG passa dallo stesso
  codec (ADR 0062, punto 4), quindi la correzione vale anche per lui.

## Test richiesti

Con centro `(10,20)`, asse maggiore `(4,0)`, rapporto 0,5 ed estrusione
`(0,0,-1)` (al posto di `ExtrusionDownMirrorsCentreAxisAndParameters`):

- ellisse intera (41 = 0, 42 = 2π): centro `(10,20)`, asse `(4,0)`, parametri
  0 e 2π; andata e ritorno;
- arco 41 = 0, 42 = π/2: inizio 270°, fine 0°, dal punto `(10,18)` al punto
  `(14,20)`; riscritto con 10 = 10, 11 = 4, 41 = 0, 42 = π/2;
- arco 41 = π/6, 42 = 2π/3: inizio 240°, fine 330°; riscritto con π/6 e 2π/3;
- arco che nel file attraversa lo 0 (41 = 6,060323388325995,
  42 = 7,068583470577033): nel modello inizio e fine scambiati, cambiati di
  segno e in [0, 2π); riscritto con gli stessi 41 e 42 entro 1e-12;
- ellisse quasi intera (41 = 0,1370039199315505, 42 = 6,420189227111136): 0 e
  2π, come con la normale +Z;
- lo stesso arco con normale +Z: niente cambia.

## Fatto quando

- I casi di RT34 passano e il loro file è tolto da `in-attesa/`; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/ellipse/modello-dxf/domande.tgq, già unito: cambiano le righe da 103 in poi
; cambia con #<issue di PT34>
? entity D 103
? entity D 104
? bbox D:101
? bbox D:103
? snaps D:104 modes=endpoint
? roundtrip D
? roundtrip D as=cadx
# casi/ellipse/normale-negativa-autocad/domande.tgq
D = DXF source=dwg-ellissi-2018-dxf
; cambia con #<issue di PT34>
? entity D 9E
? entity D <handle di un arco con normale −Z>
? bbox D:9E
? snaps D:<handle dello stesso arco> modes=endpoint
```

Righe da controllare: `103` e `104` hanno il centro `(10,20)` e l'asse
`(4,0)` del file, `104` va da 270° a 0° e i suoi estremi sono `(10,18)` e
`(14,20)`, l'ingombro di `103` è quello di `101`; in `dwg-ellissi` il centro di
`9E` è `(180.4, 58.3)`, quello di `A2` `(156.6, 71.55)`, quello di `B1`
`(136.8, 139.3)`, come nel file.

- **Strumenti:** le domande di `main`. Il secondo caso legge il gemello DXF, non
  il DWG: non aspetta `readDwg`. Non si dichiara `; oracle: ezdxf`: l'oracolo
  scrive 41 e 42 come sono nel file, senza invertirli con la normale −Z.
- **Dipendenze:** nessuna oltre a RT34; la fonte `dwg-ellissi-2018-dxf` è già in
  `0.8.3-RT10.json`.
- **Fonte:** i gruppi del gemello e la ricetta `dwg-ellissi.scr` (`9E` è
  l'ellisse di centro 134.1,58.3 specchiata intorno a x = 157.25); per gli
  archi il calcolo con l'asse minore normale × asse maggiore.
- **Risposte condivise:** `ellipse/modello-dxf` **cambia**: RT34 ne corregge le
  righe, aggiunge `; cambia con #<issue di PT34>` prima di `? entity D 103` e lo
  mette in `in-attesa/0.8.3-RT34.txt`. È il solo caso già unito con una
  `ELLIPSE` di normale −Z in un DXF scritto a mano; RT34 lo ricontrolla anche
  nei DXF delle fonti (`source=`) che hanno `ELLIPSE`.
- **Regole già scritte:** ADR 0052, punto 1; ADR 0018, punti 5 e 6;
  rapporto.md, «quota, spessore, estrusione e larghezze».
