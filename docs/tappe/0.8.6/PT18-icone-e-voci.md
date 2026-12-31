# [0.8.6-PT18] `app`: icone e voci dei comandi nuovi

- **Tappa:** 0.8.6 — [piano](../0.8.6-comandi-mancanti.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** non servono: azioni sopra comandi verificati; test Qt e controllo della geometria delle icone
- **Dipende da:** PT5, PT6, PT7, PT8, PT9, PT10, PT11, PT12, PT14, PT15, PT17
- **Modulo:** `app` (più le icone)
- **Da leggere:** [LAVORO-IN-PARALLELO.md](../../LAVORO-IN-PARALLELO.md), "Comandi
  nell'interfaccia"; [ICONE.md](../../ICONE.md);
  [ADR 0058](../../adr/0058-icone-in-due-famiglie.md); la scheda
  [0.8.2-PT28](../0.8.2/PT28-icone-e-voci.md) (lo stesso lavoro)

## File

- `app/src/builtin_actions.cpp`, `app/src/ui_builder.cpp`
- `resources/icons/` (a coppie 16/32)
- `tests/app/action_registry_test.cpp`, `tests/app/icons_test.cpp`,
  `tests/app/ribbon_smoke_test.cpp` (ribbon e barre classiche),
  `tests/app/shortcut_map_test.cpp`

## Cosa fare

Per ognuno dei 18 comandi: l'icona a ruoli, la voce nel registro delle azioni
(menu, ribbon, barre classiche) dove la mette AutoCAD, e la scorciatoia se ne ha
una.

| Pannello | Comandi |
|---|---|
| *Draw* | `POINT` (*Multiple Points*, che ripete), `DIVIDE`, `MEASURE`, `XLINE`, `RAY`, `DONUT`, `REVCLOUD` |
| *Modify* | `STRETCH`, `ARRAY` (con le due varianti), `ALIGN` |
| *Properties* | `MATCHPROP` |
| *Utilities* | `DIST`, `AREA`, `ID`, `LIST` |
| Vista | `ZOOM` con *Extents*, *Window*, *Previous*, *All*; `PAN`; `REGEN` nel menu |

Lo snap *Nodo* entra nell'elenco dei modi, con la sua icona. `PDMODE` e `PDSIZE`
restano dalla riga di comando.

## Regole della tappa che valgono qui

- Le regole di [ICONE.md](../../ICONE.md) com'è su `main` quando il pacchetto
  parte.
- La disposizione di Home non si riordina: i comandi nuovi entrano nei pannelli che
  ci sono; un pannello nuovo solo per *Utilities*, se manca.

## Test richiesti

- Ogni comando ha la sua azione, l'icona nelle due misure e una voce in **ognuno** dei
  posti del criterio di chiusura: il menu, il pannello della ribbon e la barra
  dell'interfaccia classica. `REGEN` sta solo nel menu, come nella tabella, e il test lo
  dice.
- La scorciatoia dei comandi che ne hanno una, e nessuna scorciatoia data due volte.
- *Multiple Points* ripete finché Esc.

## Fatto quando

- I test passano; la CI è verde; il criterio «Ogni comando nuovo ha la sua icona e le sue voci» è verificato.
