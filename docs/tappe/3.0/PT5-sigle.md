# [3.0-PT5] `schematic`: le sigle

- **Tappa:** 3.0 — [piano](../3.0-modello-degli-schemi.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno medio
- **Riferimenti:** issue `[3.0-RT5]` (#…), agente claude
- **Dipende da:** PT4, RT5
- **Modulo:** `schematic`
- **Da leggere:** [ADR 0066](../../adr/0066-modello-degli-schemi.md), punto 5; [PT4](PT4-scheletro-e-domande.md), tipi e domande;
  `core/include/tg/core/layer.hpp` (`sameTableName`)

## File

- `schematic/include/tg/schematic/designation.hpp`, `schematic/src/designation.cpp`
- `schematic/questions/designation_questions.cpp`
- `tests/schematic/designation_test.cpp`

## Cosa fare

1. **Leggere** un testo, con il dominio del simbolo se c'è:

   ```cpp
   enum class DesignationForm : std::uint8_t { Iec, Iso1995, Iso2012, Plain };
   struct WrittenDesignation {
       DesignationForm form;
       std::optional<std::string> plant, location;  ///< std::nullopt: not written
       std::string product;
       std::optional<std::string> fluid;            ///< written in the code
   };
   /// std::nullopt for an empty text, or one with blanks inside.
   [[nodiscard]] std::optional<WrittenDesignation> readDesignation(
       std::string_view text, const Domain* domain, std::span<const Domain> domains);
   ```

   - **IEC**, se comincia con `=`, `+` o `-`: ogni segno apre la sua parte, fino al
     prossimo segno diverso. Più livelli dello stesso segno restano insieme
     (`-A1-K1` ha prodotto `A1-K1`). Un segno senza testo dopo non vale: `std::nullopt`.
   - **ISO 1219-2:1995**, solo con un dominio che ha `fluidLetter`: `[numero-]`, numero
     del circuito, una lettera, numero facoltativo.
   - **ISO 1219-2:2012**, con lo stesso vincolo: `[impianto-]`, lettera del fluido
     facoltativa, numero, `.`, numero. L'impianto è fatto di lettere e cifre.
   - **Altro testo:** il prodotto, tutto intero.
2. **Completare:** `complete(written, plant, location, domain)` mette ciò che manca. Per
   un codice ISO il `fluid` è quello scritto, altrimenti il dominio.
3. **Confrontare:** `sameDesignation` guarda le quattro parti, senza distinguere le
   maiuscole ASCII. Il `fluid` conta solo se c'è in tutte e due.
4. **Scrivere:** `toString` dà `=A1+Q1-K1`, senza le parti vuote.
5. `=A1` e `A1` in `TG_PLANT` sono lo stesso impianto: `withoutSign(text, '=')`.

## Regole della tappa che valgono qui

- Nessuna conversione fra edizioni: `1V1` e `P1.1` sono diversi.
- L'avviso `fluid-mismatch` lo dà PT9: qui si restituisce solo ciò che c'è scritto.

## Test richiesti

- Le forme dell'ADR, più `=A1`, `+Q1-X1`, `-A1-K1`, `1A`, `H1.2` su un simbolo pneumatico,
  `QM1` su un simbolo pneumatico (altro testo), `1M1` nel dominio elettrico (altro testo).
- Testi da rifiutare: vuoto, `-`, `=A1+`, `-K 1`.
- Confronto con maiuscole diverse, con e senza `fluid`.

## Fatto quando

- I casi di RT5 passano; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/schemi/sigle/domande.tgq
? sch-designation "=A1+Q1-K1" -> …
? sch-designation "4-2A1" domain=pneumatic -> …
? sch-designation "4-2A1" domain=electrical -> …
? sch-same "1.1" "P1.1" domain=pneumatic -> …
? sch-same "1V1" "-1V1" domain=pneumatic,electrical -> …
```

- **Strumenti:** le domande annunciate da PT4.
- **Dipendenze:** nessuna oltre a PT4.
- **In più, RT5 registra le quattro fonti dei disegni d'esempio** in
  `tests/verifica/sorgenti/3.0-RT5.json`, per tutti gli altri RT, con i nomi e gli hash del
  [piano](../3.0-modello-degli-schemi.md), sezione 5. Le sigle non le usano.
- **Risposte condivise:** nessuna: le domande sono nuove, e gli avvisi si chiedono con `kinds=`.
- **Regole già scritte:** i nomi si confrontano come quelli delle tabelle (ADR 0045, punto 6).
