# [0.8.4-PT23] `mcp`: salvare in DWG, senza perdite accettate di nascosto

- **Tappa:** 0.8.4 — [piano](../0.8.4-dwg-scrittura.md)
- **Issue:** #…
- **Difficoltà:** facile
- **Agente:** codex
- **Modello e impegno:** leggero; impegno medio
- **Riferimenti:** non servono: lo strumento passa dai comandi già verificati; test di `mcp`
- **Dipende da:** PT20
- **Modulo:** `mcp`
- **Da leggere:** `mcp/src/session.cpp` (`fileCommand`), `mcp/src/session_tools.cpp`; [ADR 0027](../../adr/0027-server-mcp-di-sviluppo.md); le schede [PT7](PT7-avviso-di-perdita.md) e [PT20](PT20-comandi-di-salvataggio.md)

## File

- `mcp/src/session.cpp`, `mcp/src/session_tools.cpp` e le loro intestazioni
- `tests/mcp/session_test.cpp`

## Cosa fare

1. Lo strumento che salva accetta un nome `.dwg` e due argomenti facoltativi: `version`
   (`2010`, `2013`, `2018`; per difetto quella che propone il comando) e
   `accept_losses` (per difetto `false`).
2. **Le domande si riconoscono, non si indovinano.** Oggi, con `replace: true`,
   `fileCommand` risponde `Y` a qualunque domanda con `Yes`. Ora risponde solo a quella
   della sostituzione, a quella della versione e a quella della perdita, ciascuna con il
   suo argomento; a ogni altra domanda si ferma e la riporta.
3. Senza `accept_losses` la perdita ferma il salvataggio con `Cancel`. La
   risposta dello strumento riporta tutti i messaggi di perdita del comando,
   compresi quelli per i testi in forma semplice che aggiunge
   [PT24](PT24-da-dxf-a-dwg.md), così chi lo usa può chiedere all'utente se
   accettare le perdite.
4. Le descrizioni degli strumenti dicono i formati nuovi.

## Regole della tappa che valgono qui

- Nessun file `.cpp` nuovo in `mcp`.

## Test richiesti

- `.dwg` con e senza versione; perdita non accettata (il file non c'è), accettata;
  `replace: true` con una perdita: non basta.
- Una domanda sconosciuta: lo strumento la riporta e il comando è annullato.

## Fatto quando

- I test passano; gli altri strumenti sono invariati.
