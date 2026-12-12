# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Tecnigrafo authors
#
# Tests of scripts/perdite_tempo.py, without network: the corrections of the
# analysis of 0.8.2 (#1197) and the new measures.
#
#     python3 -m unittest discover -s scripts -p '*_test.py'

from __future__ import annotations

import datetime as dt
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import perdite_tempo as pt  # noqa: E402


def t(day: int, hour: int, minute: int = 0) -> dt.datetime:
    return dt.datetime(2026, 12, day, hour, minute, tzinfo=dt.timezone.utc)


def ev(event: str, label: str, number: int, when: dt.datetime) -> dict:
    return {"event": event, "label": label, "number": number,
            "created_at": when.isoformat().replace("+00:00", "Z")}


class Intervalli(unittest.TestCase):
    def test_label_left_on_a_closed_issue(self):
        # #1107: closed at 20:02 with `decisione`, never taken away.
        events = [ev("labeled", "decisione", 1107, t(7, 15))]
        out = pt.intervalli(events, "decisione", t(12, 5), {1107: t(7, 20)})
        self.assertEqual(out, [(1107, t(7, 15), t(7, 20))])

    def test_issue_and_pull_request_are_one_episode(self):
        events = [ev("labeled", "decisione", 10, t(5, 8)), ev("labeled", "decisione", 20, t(5, 8, 5)),
                  ev("unlabeled", "decisione", 10, t(5, 12)), ev("unlabeled", "decisione", 20, t(5, 12)),
                  ev("labeled", "decisione", 30, t(5, 9)), ev("unlabeled", "decisione", 30, t(5, 10))]
        iv = pt.intervalli(events, "decisione", t(6, 0), {})
        chain = pt.catene([{"number": 20, "body": "Closes #10"}])
        self.assertEqual(pt.episodi(iv, chain), [(t(5, 8), t(5, 12)), (t(5, 9), t(5, 10))])


class StatoDellaTappa(unittest.TestCase):
    def setUp(self):
        self.issues = [
            {"number": 1, "created_at": "2026-12-01T00:00:00Z", "body": ""},
            {"number": 2, "created_at": "2026-12-01T00:00:00Z",
             "body": "**Dipende da:** #1 e Matleyx78/solid-space#400"},
        ]
        self.closed = {1: t(2, 10), 2: t(4, 10)}
        self.started = {1: t(2, 8), 2: t(3, 9)}
        self.ss = {400: t(3, 8)}

    def test_startable_and_twin(self):
        state = pt.Stato(self.issues, self.started, self.closed, self.ss)
        self.assertEqual(state.a(t(2, 9)), (False, False))   # 2 waits for #1
        self.assertEqual(state.a(t(2, 12)), (False, True))   # 2 waits for solid-space only
        self.assertEqual(state.a(t(3, 8, 30)), (True, False))  # free, not started
        self.assertEqual(state.a(t(3, 10)), (False, False))  # started

    def test_critical_path(self):
        # Back from the issue closed last, to the dependency closed last: here
        # the package of solid-space, which ends the path.
        path = pt.percorso_critico(self.issues, self.started, self.closed, self.ss)
        self.assertEqual([s["issue"] for s in path], [2])
        self.assertEqual(path[0]["after"], "solid-space#400")
        self.assertEqual(path[0]["ready"], t(3, 8))
        # With #1 closed after the package, the path goes through #1.
        closed = {1: t(3, 9), 2: t(4, 10)}
        path = pt.percorso_critico(self.issues, self.started, closed, self.ss)
        self.assertEqual([s["issue"] for s in path], [1, 2])
        self.assertEqual(path[1]["after"], "#1")


class Quota(unittest.TestCase):
    def test_readings(self):
        comments = [{"created_at": "2026-12-16T06:30:00Z",
                     "body": "Claude Max: 62%\nChatGPT Pro (Codex): 48,5 %"}]
        self.assertEqual(pt.letture_quota(comments),
                         [("2026-12-16", "Claude", "62"), ("2026-12-16", "ChatGPT (Codex)", "48.5")])


class Rapporto(unittest.TestCase):
    def test_section(self):
        issues = [{"number": 1, "created_at": "2026-12-01T00:00:00Z", "body": "",
                   "closed_at": "2026-12-02T10:00:00Z"}]
        events = [ev("labeled", "AA-Presa in carico", 1, t(2, 8)),
                  ev("unlabeled", "AA-Presa in carico", 1, t(2, 9))]
        text = pt.rapporto(t(2, 0), t(2, 12), events, [], issues, [], {}, [])
        self.assertIn("## Perdite di tempo", text)
        self.assertIn("1. ore con un pacchetto avviabile non partito: 8 h", text)
        self.assertIn("nessuna lettura", text)


if __name__ == "__main__":
    unittest.main()
