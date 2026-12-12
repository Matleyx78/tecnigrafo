# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Tecnigrafo authors
#
# Tests of scripts/sottomodulo.py, without network: which merge closed a
# package of solid-space (#1197, pista 10).
#
#     python3 -m unittest discover -s scripts -p '*_test.py'

from __future__ import annotations

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import sottomodulo  # noqa: E402

REPO = "Matleyx78/solid-space"


def ref(number, merged=True, repo=REPO):
    return {"event": "cross-referenced",
            "source": {"issue": {"number": number, "repository": {"full_name": repo},
                                 "pull_request": {"merged_at": "2026-12-04T12:39:26Z" if merged
                                                  else None}}}}


PULLS = {449: {"body": "Closes #385", "merge_commit_sha": "abc1234"},
         434: {"body": "Avvia dopo il merge: #385", "merge_commit_sha": "def5678"},
         450: {"body": "Closes #3850", "merge_commit_sha": "0000000"}}


class MergeDiChiusura(unittest.TestCase):
    def test_the_pull_request_that_closes_it(self):
        timeline = [ref(434), ref(449), ref(450), {"event": "closed"}]
        self.assertEqual(sottomodulo.merge_di_chiusura(385, REPO, timeline, PULLS.get), "abc1234")

    def test_not_merged_or_other_repository(self):
        timeline = [ref(449, merged=False), ref(449, repo="Matleyx78/tecnigrafo")]
        self.assertIsNone(sottomodulo.merge_di_chiusura(385, REPO, timeline, PULLS.get))

    def test_closed_without_a_pull_request(self):
        self.assertIsNone(sottomodulo.merge_di_chiusura(385, REPO, [{"event": "closed"}],
                                                        PULLS.get))


if __name__ == "__main__":
    unittest.main()
