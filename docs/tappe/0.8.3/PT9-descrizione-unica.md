# [0.8.3-PT9] `io`: la descrizione unica e i dati comuni

- **Tappa:** 0.8.3 — [piano](../0.8.3-dwg-lettura.md)
- **Issue:** #…
- **Difficoltà:** impegnativa
- **Agente:** claude
- **Modello e impegno:** forte; impegno alto
- **Riferimenti:** non servono: interfaccia interna, che i RT dei tipi
  verificano tipo per tipo con `twin` e `recode`; test di unità sui tre
  adattatori
- **Dipende da:** PT1 (revisione delle interfacce), PT6 (flusso di bit)
- **Modulo:** `io` (`io/src/dwg/`)
- **Da leggere:** [ADR 0062](../../adr/0062-dwg-lettura-e-scrittura.md), punti
  2–5, 8 e 17; [ADR 0018](../../adr/0018-conservazione-dati-non-gestiti.md),
  punto 4 (i gruppi comuni delle entità); l'analisi di dwg-analisi
  ([§§ 5.3 e 6.2](https://github.com/Matleyx78/dwg-analisi/blob/e8a419e/docs/analisi.md));
  in ACadSharp `4ef6c6a`: `DwgObjectReader.cs` (`readCommonData`,
  `readCommonEntityData`, `readCommonNonEntityData`, `readExtendedData`,
  `readEntityMode`, i colori); in LibreDWG 0.15: `src/dwg.spec`
  (`COMMON_ENTITY_DATA`, `COMMON_TABLE_FLAGS`, `EED`) e `src/common_entity_data.spec`,
  `src/common_object_handle_data.spec`, che mostrano la forma di una
  descrizione unica fatta con le macro; la scheda [PT6](PT6-flusso-di-bit.md)

## File

- `io/src/dwg/dwg_describe.hpp` (nuovo): l'interfaccia della descrizione
- `io/src/dwg/dwg_io.hpp`, `io/src/dwg/dwg_io.cpp` (nuovi): i tre
  adattatori
- `io/src/dwg/dwg_common.hpp`, `io/src/dwg/dwg_common.cpp` (nuovi): i dati
  comuni di oggetti ed entità
- `io/CMakeLists.txt` (file comune)
- `tests/io/dwg_describe_test.cpp` (nuovo), `tests/CMakeLists.txt` (file
  comune)

## Cosa fare

1. **Una descrizione per tipo** (ADR 0062, punto 3): ogni tipo è una
   struttura con i suoi campi e **una sola** funzione modello

   ```cpp
   template <class Io> void describe(Io& io, LineObject& line);
   ```

   istanziata con tre adattatori, tutti in `tg::io::dwg`:
   - `BitIn`: legge i campi dai tre flussi dell'oggetto (`BitReader` di PT6);
   - `BitOut`: scrive i campi nei tre flussi (`BitWriter`);
   - `GroupsOut`: elenca i gruppi DXF dei campi, con i valori già scritti nei
     campi. Per PT10, punto 1.4, l'esito può portare anche una
     `std::optional<core::Spline>` con l'adattamento completo, separata dai
     gruppi. La valorizza solo la descrizione di PT24 in uscita verso DXF.

   Ogni adattatore ha, per ogni codifica del DWG, un membro con la stessa
   firma, per esempio `void bd(double& value, Dxf group)`,
   `void bl(std::int32_t& value, Dxf group)`,
   `void text(std::string& value, Dxf group)` (dal flusso delle stringhe),
   `void handle(Handle& value, Dxf group)` (dal flusso degli handle),
   `void color(Color& value, ColorGroups groups)`; `Dxf` è il codice di gruppo
   o `kNoDxf` per un campo solo-DWG. In più:
   - `bool since(Version v) const` e `bool before(Version v) const` per le
     condizioni di versione (AC1024, AC1027, AC1032);
   - `void subclass(std::string_view marker)` per i gruppi 100, che nel DWG non
     ci sono;
   - `void dxfOnly(...)` per i gruppi che il DXF ha e il DWG no, con il
     valore calcolato dai campi già letti (ADR 0062, punto 4): `BitIn` e
     `BitOut` non fanno niente, `GroupsOut` li scrive;
   - l'**ordine dei gruppi**: `GroupsOut` li dà nell'ordine della descrizione;
     dove AutoCAD li scrive in un altro ordine (per esempio X e Y alternati
     nei bit e `10`/`20`/`30` nel DXF), la descrizione lo dichiara con un
     ordine esplicito del tipo, che `GroupsOut` applica. Nessun tipo scrive i
     gruppi in un'altra funzione.

   Niente macro (ADR 0062, punto 3). Un campo che dipende da un altro (un
   numero di elementi, un segnale) si legge prima e si usa nella stessa
   funzione, uguale nei tre versi. Un numero di elementi letto non riserva
   memoria oltre i bit che restano nel flusso (ADR 0017, punto 7).
2. **I nomi per i gruppi:** `GroupsOut` riceve un risolutore
   `std::optional<std::string> nameOf(Handle)` da `readDwg`, dopo la lettura
   di tutti gli oggetti. Vale per ogni gruppo che chiede il nome di un record
   di tabella (layer, tipo di linea, stile di testo, stile di quota, applicazione
   XDATA, blocco…): il valore presente, anche `""`, è il nome. Per un record
   rimasto grezzo dà `std::nullopt` anche se si era letto il solo nome.
   Per un oggetto, in tal caso `GroupsOut` restituisce a PT10 il primo
   handle fallito nell'ordine della descrizione e nessun gruppo
   dell'oggetto, nemmeno quelli già preparati (punto 1.3 di
   [PT10](PT10-read-dwg.md)). In `HEADER` l'unità è la singola variabile:
   si omettono il nome e tutti i gruppi di valore della sola variabile
   che chiede il nome illeggibile. Si prosegue con le altre, nell'ordine
   del DXF, e si dà l'avviso di [PT11](PT11-intestazione-1.md), punto 3.
   Un gruppo che porta direttamente l'handle non chiede il nome.
3. **Dati comuni** (`dwg_common.hpp`), descritti come i tipi:
   - di ogni oggetto: handle, XDATA (EED, gruppi 1001–1071 con le
     applicazioni per nome), reattori (`102 {ACAD_REACTORS` … `}`),
     dizionario d'estensione (`102 {ACAD_XDICTIONARY` … `}`), proprietario
     (330), `has_ds_data` dal 2013;
   - di ogni entità, in più: spazio carta (67), layer (8), tipo di linea
     (6), materiale (347), stile di stampa (390), colore (62, 420, 430),
     trasparenza (440), scala del tipo di linea (48), spessore di linea
     (370), visibilità (60), ombre (284), stile di visualizzazione, la grafica
     proxy (92 e 310, quando l'entità la porta: `MULTILEADER`,
     `ARC_DIMENSION`…), i segnali del DWG che il DXF non ha (`nolinks`, il modo
     dell'entità, che dice anche lo spazio: PT10, punto 1.5);
   - di ogni record di tabella: nome (2), segnali (70), riferimento esterno.

   Per ogni entità, anche di tipo sconosciuto o con il corpo illeggibile,
   rendere disponibili a PT10 il proprietario, il modo e l'handle del layer
   dai dati comuni, ciascuno se letto, anche senza gruppi DXF.

   L'ordine dei gruppi comuni è quello dei gemelli di AutoCAD (per esempio
   `dwg-entita-base-2018-dxf`: handle, `102`, `330`, `100 AcDbEntity`, `8`,
   colore…).
4. **`recodeObject`**: dato un oggetto decodificato, lo riscrive con `BitOut`
   e confronta i tre flussi con quelli letti, bit per bit, e dà il primo bit
   diverso; lo usa `recodeDwg` di PT10.
5. **Provenienza** (ADR 0062, punto 17): i file portano la riga di
   provenienza dei campi (ACadSharp `4ef6c6a`, LibreDWG 0.15) e gli avvisi
   dei due progetti, come in PT6.

## Regole della tappa che valgono qui

- Lettore e scrittore sono la stessa funzione; lo scrittore di ACadSharp non si
  porta (2026-12-02). Le letture sbagliate di LibreDWG non si copiano.
- File comuni: `io/CMakeLists.txt`, `tests/CMakeLists.txt`.

## Test richiesti

- Un tipo di prova descritto nel test (con campi di ogni codifica, un campo
  solo-DWG, uno solo-DXF calcolato, una condizione di versione, un ordine dei
  gruppi diverso da quello dei bit): `BitOut` poi `BitIn` dà gli stessi campi,
  nelle tre versioni; `GroupsOut` dà i gruppi nell'ordine dichiarato;
  `recodeObject` dà nessuna differenza, e il bit giusto con un campo cambiato.
- I dati comuni di un'entità con XDATA, reattori, dizionario d'estensione,
  colore vero con nome, trasparenza: andata e ritorno e gruppi.
- Un numero di elementi più grande dei bit rimasti: errore, nessuna riserva.
- `nameOf` con nome presente vuoto e con record grezzo: nel primo caso
  il gruppo col valore vuoto, nel secondo nessun gruppo. Per `LINE 20` con
  `LAYER 12` grezzo il fallimento indica `12`; ripetere con tipo di linea,
  stile di testo, stile di quota e applicazione. Con due nomi illeggibili
  vale il primo. Un riferimento per handle passa intatto.
- Dati comuni leggibili e corpo rotto: proprietario e layer restano disponibili.
- Nel tipo di prova, una spline consegnata da `GroupsOut` insieme ai gruppi:
  l'adattamento non aggiunge gruppi e non cambia i bit di `recodeObject`.

## Fatto quando

- L'interfaccia è quella sopra, i test passano, la CI è verde.
