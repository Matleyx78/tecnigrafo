# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Tecnigrafo authors
#
# Tests of scripts/sentinella.py, without network: the choice of the stuck
# chains (docs/agenti/catena.md, "Sentinella"), with GitHub replaced by
# answers written here.
#
#     python3 -m unittest discover -s scripts -p '*_test.py'

from __future__ import annotations

import contextlib
import datetime as dt
import io
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import sentinella  # noqa: E402

OWNER = "Matleyx78"


def stuck(it, soglia):
    return sentinella.stuck(it, soglia, OWNER)


def find(raw, now, soglia, gh):
    return sentinella.find(raw, now, soglia, gh, OWNER)


def comment(body: str, login: str = OWNER) -> dict:
    return {"login": login, "body": body, "created_at": "2026-11-14T18:30:00Z"}


def item(**kw) -> sentinella.Item:
    base = dict(number=7, is_pr=False, labels={"agente:codex"}, idle=90.0,
                comments=[comment("Presa in carico da Codex")])
    base.update(kw)
    return sentinella.Item(**base)


class Stuck(unittest.TestCase):
    def test_started_issue_without_movement_is_stuck(self):
        text = stuck(item(), 60)
        self.assertIsNotNone(text)
        self.assertIn("Catena ferma", text)
        self.assertIn("90 minuti", text)

    def test_threshold_and_upper_bound(self):
        self.assertIsNone(stuck(item(idle=59.0), 60))
        self.assertIsNotNone(stuck(item(idle=60.0), 60))
        self.assertIsNone(stuck(item(idle=24 * 60 + 1.0), 60))

    def test_not_started_is_left_alone(self):
        self.assertIsNone(stuck(item(comments=[comment("Una nota")]), 60))

    def test_issue_without_agent_label_is_left_alone(self):
        self.assertIsNone(stuck(item(labels={"idea"}), 60))

    def test_stop_labels(self):
        for label in ("pronta", "ferma", "proposta"):
            with self.subTest(label=label):
                self.assertIsNone(stuck(item(labels={"agente:claude", label}), 60))

    def test_issue_handled_by_open_pull_request(self):
        self.assertIsNone(stuck(item(handled_by_pr=True), 60))

    def test_pull_request_with_running_ci(self):
        pr = item(is_pr=True, labels={"AA-Presa in carico"})
        self.assertIsNotNone(stuck(pr, 60))
        pr.ci_running = True
        self.assertIsNone(stuck(pr, 60))

    def test_held_label_is_reported(self):
        text = stuck(item(labels={"agente:claude", "AA-Presa in carico"}), 60)
        self.assertIn("AA-Presa in carico", text)

    def test_decision_waiting_for_the_owner(self):
        it = item(labels={"agente:codex", "decisione"},
                  comments=[comment("Presa in carico da Codex"),
                            comment("Serve una decisione del responsabile: …")])
        self.assertIsNone(stuck(it, 60))

    def test_decision_written_and_not_picked_up(self):
        it = item(labels={"agente:codex", "decisione"},
                  comments=[comment("Presa in carico da Codex"),
                            comment("@codex Decisione del responsabile: A"),
                            comment("You have reached your usage limit", "chatgpt-codex-connector[bot]")])
        text = stuck(it, 60)
        self.assertIsNotNone(text)
        self.assertIn("Decisione non ripresa", text)

    def test_decision_with_another_stop_label(self):
        it = item(labels={"agente:codex", "decisione", "ferma"},
                  comments=[comment("@codex Decisione del responsabile: A")])
        self.assertIsNone(stuck(it, 60))

    def test_contributor_comment_is_not_a_decision(self):
        # A contributor writes a line that looks like a decision: only the
        # owner's comments count, so nothing is "not picked up".
        it = item(labels={"agente:codex", "decisione"},
                  comments=[comment("Presa in carico da Codex"),
                            comment("Serve una decisione del responsabile: …"),
                            comment("@codex Decisione del responsabile: A", "contributore")])
        self.assertIsNone(stuck(it, 60))

    def test_contributor_comment_does_not_hide_the_owner_decision(self):
        it = item(labels={"agente:codex", "decisione"},
                  comments=[comment("Presa in carico da Codex"),
                            comment("@codex Decisione del responsabile: A"),
                            comment("Grazie!", "contributore")])
        self.assertIn("Decisione non ripresa", stuck(it, 60))

    def test_contributor_mention_is_not_a_start(self):
        it = item(comments=[comment("@claude prova", "contributore")])
        self.assertIsNone(stuck(it, 60))

    def test_resume_written_by_avvia_and_not_picked_up(self):
        it = item(labels={"agente:claude", "decisione"},
                  comments=[comment("Presa in carico da Claude"),
                            comment("@claude [modello: opus] [impegno: medio] Leggi AGENTS.md …")])
        self.assertIn("Decisione non ripresa", stuck(it, 60))

    def test_agent_name_without_mention_is_not_a_start(self):
        it = item(labels={"agente:codex", "decisione"},
                  comments=[comment("Presa in carico da Codex"),
                            comment("codex Decisione del responsabile: A")])
        self.assertIsNone(stuck(it, 60))


NOW = dt.datetime(2026, 11, 14, 20, 0, tzinfo=dt.timezone.utc)


def raw(number: int, minutes_ago: int, labels=(), body: str = "", pr: bool = False) -> dict:
    updated = (NOW - dt.timedelta(minutes=minutes_ago)).strftime("%Y-%m-%dT%H:%M:%SZ")
    r = {"number": number, "updated_at": updated, "body": body,
         "labels": [{"name": n} for n in labels]}
    if pr:
        r["pull_request"] = {}
    return r


class FakeGitHub:
    def __init__(self, comments: dict[int, list[dict]], running=()):
        self._comments, self._running = comments, set(running)

    def ci_running(self, number: int) -> bool:
        return number in self._running

    def comments(self, number: int) -> list[dict]:
        return list(self._comments.get(number, []))


def handover(number: int, at: str) -> dict:
    c = comment(f"@codex Prima di tutto esegui git fetch origin. Sei il revisore della pull request #{number} …")
    c["created_at"] = at
    return c


class Find(unittest.TestCase):
    def test_handover_in_the_issue_without_answer(self):
        # Claude opened PR 20, the CI passed, the hand-over to Codex went to
        # issue 10, and Codex never took it (quota).
        items = [raw(10, 90, {"agente:claude"}),
                 raw(20, 95, {}, "Closes #10", pr=True)]
        gh = FakeGitHub({10: [comment("Presa in carico da Claude"),
                              handover(20, "2026-11-14T18:30:00Z")]})
        found = find(items, NOW, 60, gh)
        self.assertEqual([it.number for it, _ in found], [20])
        self.assertIn("90 minuti", found[0][1])

    def test_handover_linked_by_the_start_line(self):
        items = [raw(10, 90, {"agente:codex"}),
                 raw(20, 95, {}, "Revisione della correzione: da fare\n\nAvvia dopo il merge: #10", pr=True)]
        gh = FakeGitHub({10: [handover(20, "2026-11-14T18:30:00Z")]})
        self.assertEqual([it.number for it, _ in find(items, NOW, 60, gh)], [20])

    def test_recent_movement_in_the_issue_keeps_the_chain_alive(self):
        items = [raw(10, 10, {"agente:claude"}),
                 raw(20, 95, {}, "Closes #10", pr=True)]
        gh = FakeGitHub({10: [handover(20, "2026-11-14T19:50:00Z")]})
        self.assertEqual(find(items, NOW, 60, gh), [])

    def test_running_ci_keeps_the_chain_alive(self):
        items = [raw(10, 90, {"agente:claude"}),
                 raw(20, 95, {}, "Closes #10", pr=True)]
        gh = FakeGitHub({10: [handover(20, "2026-11-14T18:30:00Z")]}, running={20})
        self.assertEqual(find(items, NOW, 60, gh), [])

    def test_quoted_start_line_does_not_link(self):
        items = [raw(10, 90, {"agente:claude"}),
                 raw(20, 95, {}, "Abbiamo tolto la riga Avvia dopo il merge: #10", pr=True)]
        gh = FakeGitHub({10: [comment("Presa in carico da Claude")]})
        self.assertEqual([it.number for it, _ in find(items, NOW, 60, gh)], [10])


def pr_item(title: str = "[0.8.2-PT3] Spline", body: str = "Closes #10", **kw) -> sentinella.Item:
    base = dict(number=20, is_pr=True, labels=set(), idle=90.0, linked=[10],
                comments=[comment("Presa in carico da Codex")], title=title, body=body)
    base.update(kw)
    return sentinella.Item(**base)


class Passaggio(unittest.TestCase):
    def test_package_goes_to_the_other_agent(self):
        self.assertEqual(sentinella.passaggio(pr_item(), True, "codex"), ("revisione", "claude"))
        self.assertEqual(sentinella.passaggio(pr_item(), True, "claude"), ("revisione", "codex"))

    def test_fuori_tappa_and_correction_of_the_specs(self):
        self.assertEqual(sentinella.passaggio(pr_item(title="[F14] Grafica"), True, "claude"),
                         ("revisione", "codex"))
        correction = pr_item(title="docs(0.8.2): decisioni di PT3",
                             body="Revisione della correzione: da fare\n\nAvvia dopo il merge: #10")
        self.assertEqual(sentinella.passaggio(correction, True, "codex"), ("revisione", "claude"))

    def test_references_get_pronta(self):
        rt = pr_item(title="test(verifica): add spline cases [0.8.2-RT3]")
        self.assertEqual(sentinella.passaggio(rt, True, "claude"), ("pronta", ""))

    def test_no_step_when_not_certain(self):
        cases = {
            "red or unfinished CI": (pr_item(), False, "codex"),
            "label still held": (pr_item(labels={"AA-Presa in carico"}), True, "codex"),
            "decision": (pr_item(labels={"decisione"}), True, "codex"),
            "report already written": (pr_item(comments=[comment("Revisione di Claude\n\nGiro di revisione: 1")]),
                                       True, "codex"),
            "analysis": (pr_item(comments=[comment("Analisi di Claude: la causa …")]), True, "codex"),
            "triage": (pr_item(comments=[comment("Smistamento di Codex\n\n[bloccante] …")]), True, "claude"),
            "hand-over already done": (pr_item(comments=[comment(
                "@claude [modello: opus] Rivedi questa pull request come dice docs/agenti/catena.md "
                "in \"Revisione (revisore)\" (giro 1).")]), True, "codex"),
            "earlier step of the sentinel": (pr_item(comments=[comment(
                "**Passaggio fatto dalla sentinella**: …")]), True, "codex"),
            "closing of the stage": (pr_item(title="docs(release): prepare Tecnigrafo 0.8.2"), True, "codex"),
            "no agent on the issue": (pr_item(), True, None),
        }
        for name, (it, green, executor) in cases.items():
            with self.subTest(name):
                self.assertIsNone(sentinella.passaggio(it, green, executor))

    def test_issue_is_never_handed_over(self):
        self.assertIsNone(sentinella.passaggio(item(), True, "codex"))


class CiGreen(unittest.TestCase):
    def gh(self, runs):
        gh = sentinella.GitHub.__new__(sentinella.GitHub)
        gh.call = lambda method, path, body=None: (
            {"head": {"sha": "abc"}} if path.startswith("/pulls/") else {"check_runs": runs})
        return gh

    def test_cancelled_duplicate_does_not_count(self):
        runs = [{"id": 1, "name": "Submodule pointer", "status": "completed", "conclusion": "cancelled"},
                {"id": 2, "name": "Submodule pointer", "status": "completed", "conclusion": "success"},
                {"id": 3, "name": "Linux", "status": "completed", "conclusion": "skipped"}]
        self.assertTrue(self.gh(runs).ci_green(20))

    def test_merge_label_job_does_not_count(self):
        runs = [{"id": 2, "name": "Linux", "status": "completed", "conclusion": "success"},
                {"id": 5, "name": "unisci", "status": "completed", "conclusion": "failure"}]
        self.assertTrue(self.gh(runs).ci_green(20))

    def test_newest_red_counts(self):
        runs = [{"id": 2, "name": "Linux", "status": "completed", "conclusion": "success"},
                {"id": 5, "name": "Linux", "status": "completed", "conclusion": "failure"}]
        self.assertFalse(self.gh(runs).ci_green(20))


class DaChat(unittest.TestCase):
    # #1143, strada B: after «Lavoro non completato» the owner starts the
    # executor from the chat, with the model and effort he chooses.

    def c(self, body, when="2026-12-12T10:00:00Z"):
        return {"login": "Matleyx78", "body": body, "created_at": when}

    def test_last_comment_decides(self):
        self.assertTrue(sentinella.incompleto([self.c("Giro di revisione: 2"),
                                               self.c("**Lavoro non completato**: restano 2")]))
        self.assertTrue(sentinella.incompleto([self.c("Lavoro non completato. Resta B3.")]))
        self.assertFalse(sentinella.incompleto([self.c("Lavoro non completato"),
                                                self.c("Revisione di Claude")]))
        self.assertFalse(sentinella.incompleto([]))

    def test_round(self):
        comments = [self.c("Revisione di Claude\n\nGiro di revisione: 1"),
                    self.c("Revisione di Claude\n\nGiro di revisione: 2")]
        self.assertEqual(sentinella.giro(comments), 2)
        self.assertEqual(sentinella.giro([]), 0)

    def test_message_without_mentions(self):
        text = sentinella.messaggio_chat("Matleyx78/tecnigrafo", 1200, "feat/pt16", "claude", 2)
        self.assertNotIn("@", text)
        self.assertIn("scripts/passa.sh claude 1200 revisione 3", text)
        self.assertIn("avvia-da-chat", text)
        first = sentinella.messaggio_chat("Matleyx78/tecnigrafo", 1200, "feat/pt16", "codex", 0)
        self.assertIn("scripts/passa.sh codex 1200 revisione 1", first)

    def test_waits_for_the_owner(self):
        self.assertIn("avvia-da-chat", sentinella.STOP_LABELS)


def macchina_dice(stato: str, quando: str = "2026-11-14T18:30:00Z") -> dict:
    return {"login": OWNER, "created_at": quando, "body": (
        "**Macchina**: passo\n\n<!-- catena v1: id=7-esecuzione-g0 catena=a/b#7 pr=- "
        f"ruolo=esecuzione giro=0 agente=codex esecutore=codex sha=- stato={stato} tentativo=1 -->")}


class ConLaMacchina(unittest.TestCase):
    """MOTORE_CATENA=locale (docs/adr/0063)."""

    def ferma(self, idle: float, *comments: dict, **kw) -> str | None:
        return sentinella.stuck(item(idle=idle, comments=list(comments), **kw), 60, OWNER, True)

    def test_times_by_state(self):
        for stato, minuti in (("avviato", 180), ("attesa-ci", 120), ("in-coda", 1440),
                              ("concluso", 1440), ("interrotto", 60)):
            with self.subTest(stato=stato):
                self.assertIsNone(self.ferma(minuti - 1, macchina_dice(stato)))
                text = self.ferma(minuti, macchina_dice(stato))
                self.assertIn("Catena ferma", text)
                self.assertIn("/riavvia", text)
        # Older than a day still counts, or 24 hours would never be seen.
        self.assertIsNotNone(self.ferma(48 * 60, macchina_dice("in-coda")))
        self.assertIsNone(self.ferma(48 * 60 + 1, macchina_dice("in-coda")))

    def test_job_sent_and_not_started(self):
        sent = comment(sentinella.macchina.MANDATO)
        self.assertIsNone(self.ferma(600, sent))
        self.assertIsNotNone(self.ferma(1440, sent))

    def test_chain_of_the_chat_keeps_the_threshold(self):
        self.assertIsNotNone(self.ferma(60, comment("Presa in carico da Claude")))
        self.assertIsNone(self.ferma(600, comment("Una nota")))

    def test_mention_that_starts_nobody(self):
        # scripts/passa.sh that could not read MOTORE_CATENA.
        mention = comment("@claude Leggi AGENTS.md")
        self.assertIsNotNone(self.ferma(60, macchina_dice("avviato", "2026-11-14T18:00:00Z"), mention))

    def test_decision(self):
        labels = {"agente:codex", "decisione"}
        decision = comment("@codex Decisione del responsabile: sì")
        sent = {"login": "github-actions[bot]", "body": sentinella.macchina.MANDATO,
                "created_at": "2026-11-14T18:30:09Z"}
        text = self.ferma(60, decision, labels=labels)      # decisione.yml did not run
        self.assertIn("Decisione non ripresa", text)
        self.assertIn("scrivi di nuovo la decisione", text)
        self.assertIsNone(self.ferma(600, decision, sent, labels=labels))
        self.assertIsNotNone(self.ferma(1440, decision, sent, labels=labels))
        self.assertIsNone(self.ferma(1440, macchina_dice("interrotto"), labels=labels))

    def test_the_machine_changes_nothing_on_github(self):
        self.assertIsNone(stuck(item(comments=[macchina_dice("avviato")]), 60))
        self.assertIsNone(stuck(item(idle=1500.0), 60))


class MacchinaFerma(unittest.TestCase):
    def passo(self, accesi, aperte=(), dry_run=False) -> list[tuple[str, str]]:
        calls = []

        class Gh:
            def call(self, method, path, body=None):
                calls.append((method, path))

        raw = [{"number": n, "title": sentinella.FERMA_TITOLO} for n in aperte]
        raw.append({"number": 1, "title": "altro"})
        with contextlib.redirect_stdout(io.StringIO()):
            sentinella.controlla_macchina(Gh(), raw, accesi, dry_run)
        return calls

    def test_opens_and_closes_the_issue(self):
        self.assertEqual(self.passo([]), [("POST", "/issues")])
        self.assertEqual(self.passo([], aperte=[9]), [])
        self.assertEqual(self.passo(["m1"]), [])
        self.assertEqual(self.passo(["m1"], aperte=[9]),
                         [("POST", "/issues/9/comments"), ("PATCH", "/issues/9")])

    def test_unknown_is_not_off(self):
        self.assertEqual(self.passo(None), [])
        self.assertEqual(self.passo([], dry_run=True), [])


if __name__ == "__main__":
    unittest.main()
