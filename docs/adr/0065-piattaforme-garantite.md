# ADR 0065: Piattaforme garantite: Windows e Linux

- **Stato:** Accettato
- **Data:** 2026-12-30
- **Sostituisce in parte:** [ADR 0002](0002-linguaggio-e-strumenti.md)
  (piattaforme e riga "CI"); [ADR 0011](0011-modalita-di-controllo.md), punto 8;
  [ADR 0028](0028-versione-minima-di-qt.md), punto 2;
  [ADR 0038](0038-ci-dei-due-progetti.md), punti 1, 3, 4 e 5;
  [ADR 0043](0043-qt-6-12.md), punti 2 e 6

## Contesto

L'ADR 0002 vuole Tecnigrafo su Windows, Linux e macOS, e gli ADR sulla CI
chiedono le stesse prove sui tre sistemi. In pratica macOS lo provava solo la CI:
il responsabile non ha un Mac, e la prova a mano non era obbligatoria
([DECISIONI.md](../DECISIONI.md), 2026-10-16).

Il job macOS è diventato un freno: i runner di GitHub sono lenti, a volte non
vengono assegnati («not acquired»,
[#1143](https://github.com/Matleyx78/tecnigrafo/issues/1143)) e fermano le
catene degli agenti. Il 2026-12-27 il responsabile ha deciso che macOS non è più
una piattaforma garantita, né nella CI né altrove, e la
[#1323](https://github.com/Matleyx78/tecnigrafo/pull/1323) ha tolto il job.

## Decisione

1. **Le piattaforme garantite sono Windows e Linux.** Garantita vuol dire: la CI
   la compila senza avvisi e ne esegue i test e la verifica, la prova manuale di
   chiusura la copre, e la 0.9 ne produce gli installatori.
2. **La CI non usa macOS.** Le configurazioni Release, il confronto dei risultati
   e la versione di Qt dell'ADR 0038 e dell'ADR 0043 valgono per Linux e Windows.
   Dove un altro ADR accettato dice «i tre sistemi» o nomina macOS fra quelli da
   provare, si leggono questi due.
3. **Niente installatore per macOS** nella 0.9: né il DMG, né la firma, né
   l'icona `.icns`.
4. **Il codice per macOS che c'è resta**, senza impegno: non si toglie, ma gli
   agenti non ne scrivono di nuovo.
5. **Un difetto che si vede solo su macOS** non blocca pull request, tappe né
   versioni. Le piccole correzioni di chi contribuisce si accettano.

## Alternative considerate

- **macOS solo su `main`, fuori dalle pull request:** un errore si scoprirebbe
  dopo il merge, e qualcuno dovrebbe comunque correggerlo senza un Mac.
- **Tenere il job con il rilancio automatico** (DECISIONI.md, 2026-12-12): non
  toglie le attese.
- **Togliere anche il codice per macOS:** costa lavoro, non fa guadagnare tempo
  alla CI e chiude la porta a chi ha un Mac.
- **Un installatore macOS facoltativo:** nessuno lo proverebbe, e un file
  pubblicato sembra una garanzia.

## Conseguenze

- Le pull request non aspettano più i runner macOS.
- Il codice per macOS può smettere di compilare senza che nessuno se ne accorga.
- Il confronto dei risultati perde Apple Clang e la sua libreria standard:
  restano GCC su Linux e MSVC su Windows.
- Per rimettere macOS fra le piattaforme garantite servono un nuovo ADR, il job
  nella CI e nel ruleset, e qualcuno che lo provi a mano.
