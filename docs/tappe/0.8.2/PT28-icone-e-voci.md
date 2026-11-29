# [0.8.2-PT28] Icone e voci di `SPLINE`, `SPLINEDIT`, `BREAK` e `LENGTHEN`

- **Tappa:** 0.8.2 — [piano](../0.8.2-curve.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: azioni sopra comandi verificati; test Qt e
  controllo della geometria delle icone
- **Dipende da:** PT3, PT4, PT10, PT16
- **Modulo:** `app` (più le icone)
- **Da leggere:** [LAVORO-IN-PARALLELO.md](../../LAVORO-IN-PARALLELO.md),
  "Comandi nell'interfaccia"; [ADR 0040](../../adr/0040-icone-a-ruoli.md);
  [ICONE.md](../../ICONE.md); la scheda della 0.8.1
  [PT37](../0.8.1/PT37-icone-e-voci.md) (lo stesso lavoro)

## File

- `app/src/builtin_actions.cpp`, `app/src/ui_builder.cpp`
- `resources/icons/` (a coppie 16/32)
- `tests/app/builtin_actions_test.cpp`, `tests/app/ui_builder_test.cpp`

## Cosa fare

Per `SPLINE`, `SPLINEDIT`, `BREAK` e `LENGTHEN`: l'icona a ruoli, la voce nel
registro delle azioni (menu, ribbon, barre dell'interfaccia classica) dove
AutoCAD li mette (*Draw*: `SPLINE` accanto a `ELLIPSE`; *Modify*: `BREAK` e
`LENGTHEN` accanto a `TRIM` ed `EXTEND`, `SPLINEDIT` accanto a `PEDIT`), e la
scorciatoia se ne ha una. Le varianti della ribbon di AutoCAD (*Spline Fit* e
*Spline CV*, *Break at Point*) sono la stessa azione con l'opzione già scelta
solo se il registro delle azioni lo permette senza codice nuovo nei comandi;
altrimenti una voce per comando.

## Regole della tappa che valgono qui

- Le icone approvate non cambiano più; ogni pacchetto aggiunge le sue
  ([DECISIONI.md](../../DECISIONI.md), 2026-11-08). La disposizione di Home
  resta quella del 2026-11-20.
- Un pacchetto fuori tappa per l'aspetto, se il responsabile lo apre (D10 del
  piano), si riallinea con `main` alla fine e porta il suo aspetto anche su
  queste voci (ROADMAP, «Cosa si può fare fuori dalla tappa aperta»).

## Test richiesti

- Ogni comando dell'elenco ha la sua azione, l'icona nelle due misure e una
  voce di menu e di ribbon.

## Fatto quando

- I test passano; la CI è verde; il criterio di chiusura «Ogni comando nuovo
  ha la sua icona e le sue voci» è verificato.
