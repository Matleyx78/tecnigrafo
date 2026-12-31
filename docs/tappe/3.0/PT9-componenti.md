# [3.0-PT9] `schematic`: componenti, contatti, sigle ripetute e parti

- **Tappa:** 3.0 — [piano](../3.0-modello-degli-schemi.md)
- **Issue:** #…
- **Difficoltà:** media
- **Agente:** codex
- **Modello e impegno:** medio; impegno alto
- **Riferimenti:** issue `[3.0-RT9]` (#…), agente claude, fascia forte
- **Dipende da:** PT5, PT7, PT8, RT9
- **Modulo:** `schematic`
- **Da leggere:** [ADR 0066](../../adr/0066-modello-degli-schemi.md), punti 5 e 8 e la prova a tavolino dell'elettrovalvola;
  [PT4](PT4-scheletro-e-domande.md); [PT5](PT5-sigle.md); [PT7](PT7-fogli.md)

## File

- `schematic/include/tg/schematic/component.hpp`, `schematic/src/component.cpp`,
  `schematic/src/part.cpp`
- `schematic/questions/component_questions.cpp`
- `tests/schematic/component_test.cpp`

## Cosa fare

1. **La sigla completa** di ogni simbolo con `TG_REF` non vuoto: `readDesignation` con il
   suo dominio, poi ciò che manca da `TG_PLANT` e `TG_LOCATION`, poi da `positionOf` del
   punto base. Un fluido scritto diverso dal dominio: `fluid-mismatch`, e vale quello
   scritto.
2. **Le parti:** `TG_SOL_A`, `TG_SOL_B` e `TG_PART<n>`, non vuoti. La sigla di un solenoide
   si legge nel dominio che ha `quantity` potenziale; quella di `TG_PART<n>` senza dominio.
   Si completa come quella del simbolo che la dichiara.
3. **Il raggruppamento**, nell'ordine:
   1. un simbolo la cui sigla è una parte la rappresenta, e non fa un componente;
   2. gli `slave` vanno al `master` con la stessa sigla; senza, `orphan-slave`, e restano un
      componente da soli;
   3. fra i `master` e i semplici con la stessa sigla e lo stesso `TG_CLASS`: se i nomi
      delle porte sono tutti diversi, un componente; se il tipo è ripetibile, un componente;
   4. gli altri sono componenti distinti, con `duplicate-designation`;
   5. se così i `master` della sigla di uno `slave` stanno in più componenti, lo `slave` non
      va a nessuno: resta un componente da solo, con `ambiguous-slave` e non
      `orphan-slave`.
4. **Il caso misto:** un `master` e un semplice con la stessa sigla sono il caso 4, anche
   con lo stesso tipo.
5. **Morsettiera:** i morsetti con la stessa sigla sono un componente. Due morsetti con lo
   stesso numero sono il caso 4, solo per il secondo.
6. **`same-label`:** due componenti con le stesse `=`, `+` e `-` e fluidi diversi.
7. **`shared-part`:** la stessa parte in due componenti. Vale per il primo.
8. **`joinRepeated`:** in un componente il cui tipo è in `repeatableClasses` del dominio dei
   suoi simboli, le porte con lo stesso nome, o senza
   nome e con lo stesso numero, uniscono i loro collegamenti.
9. **I simboli senza sigla** non fanno componenti, salvo gli `slave`, che danno
   `orphan-slave` con soggetto vuoto.
10. **L'ordine:** per il primo simbolo; il `master` davanti, poi per disegno e handle.

## Regole della tappa che valgono qui

- Il file delle domande di questo passo dichiara realizzati i suoi tipi di avviso
  ([PT4](PT4-scheletro-e-domande.md), sezione 4): prima `sch-warnings` non li sa chiedere.
- `orphan-slave` ha come soggetto la sigla cercata. Se nell'insieme c'è **un solo**
  `master` con lo stesso prodotto, il soggetto continua con ` -> ` e la sua sigla
  completa.
- **`unmatched-part`:** una parte che nessun simbolo disegna, quando nell'insieme c'è un
  solo componente semplice con lo stesso prodotto e `=` o `+` diversi. È la bobina
  disegnata nel foglio del quadro senza cornice. Il soggetto è la sigla della parte, ` -> `
  e quella del componente. Senza candidati nessun avviso.
- Nessun nome di dominio nel codice.

## Test richiesti

- Le righe della tabella dell'ADR, punto 8, una per una.
- L'elettrovalvola in tre modi: stesso `+`, `+` diverso (`unmatched-part`),
  cornice; la bistabile con una sola bobina disegnata.
- Due bobine `-K1` con gli stessi morsetti e un contatto `-K1`: `duplicate-designation` una
  volta, `ambiguous-slave` una volta, con le due bobine in `places`. Due `master` che fanno
  un componente solo (morsetti diversi): il contatto ci va, senza avvisi.
- Il dominio di prova di PT6 con un tipo ripetibile suo: due simboli con la stessa sigla,
  un componente e i collegamenti uniti.
- `1V1` in aria e in olio; `H1.1` su una valvola pneumatica.
- Una parte che è anche la sigla del suo componente: `duplicate-designation`, senza cicli.

## Fatto quando

- I casi di RT9 passano, compresa l'elettrovalvola fra due disegni; la CI è verde.

## Prova a secco dei riferimenti

```text
# casi/schemi/elettrovalvola/domande.tgq
E = DXF source=schemi-elettrico
P = DXF source=schemi-pneumatico
S = SCHEMATIC E P
? sch-components S -> …
? sch-component S "=A1+M1-1V1" -> …
? sch-warnings S kinds=orphan-slave,ambiguous-slave,duplicate-designation,shared-part,unmatched-part -> …
# casi/schemi/serbatoio/domande.tgq
D = DXF source=schemi-centralina
S = SCHEMATIC D
; cambia con #<issue di PT9>
? sch-nets S -> …
```

- **Strumenti:** le domande annunciate da PT4.
- **Dipendenze:** i disegni della sezione 5 del piano; PT8 per `sch-nets`.
- **Risposte condivise:** `sch-nets` arriva con PT8, che dà i 7 collegamenti prima di `joinRepeated`; PT9 li porta a 5. Il caso `schemi/serbatoio` ha quindi il confine `; cambia con #<issue di PT9>` subito prima di `sch-nets`, e in `in-attesa/3.0-RT9.txt` la riga `schemi/serbatoio #<issue di PT9>`: con PT8 unito resta in attesa.
- **Regole già scritte:** le sigle scritte come le dà `toString` (PT5).
