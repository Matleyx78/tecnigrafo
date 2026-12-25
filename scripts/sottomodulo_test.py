# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Tecnigrafo authors
#
# Tests of scripts/sottomodulo.py, without network: which merge closed a
# package of solid-space (#1197, pista 10).
#
#     python3 -m unittest discover -s scripts -p '*_test.py'

from __future__ import annotations

import io
import os
import sys
import unittest
import urllib.error
from contextlib import redirect_stdout
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))

import sottomodulo  # noqa: E402

REPO = "Matleyx78/solid-space"


def pull(number, body, sha, merged_at="2026-12-04T12:39:26Z", base="main"):
    return {"number": number, "body": body, "merge_commit_sha": sha, "merged_at": merged_at,
            "base": {"ref": base}}


PULLS = [pull(450, "Closes #3850", "0000000"),
         pull(449, "Closes #385", "abc1234"),
         pull(434, "Avvia dopo il merge: #385", "def5678")]


class MergeDiChiusura(unittest.TestCase):
    def test_the_pull_request_that_closes_it(self):
        self.assertEqual(sottomodulo.merge_di_chiusura(385, PULLS), "abc1234")

    def test_the_latest_merge_whatever_the_order(self):
        later = pull(440, "Closes #385", "1a7e500", merged_at="2026-12-05T08:00:00Z")
        for pulls in ([later] + PULLS, PULLS + [later]):
            with self.subTest(first=pulls[0]["number"]):
                self.assertEqual(sottomodulo.merge_di_chiusura(385, pulls), "1a7e500")

    def test_not_merged_or_not_into_main(self):
        for other in (pull(449, "Closes #385", "abc1234", merged_at=None),
                      pull(449, "Closes #385", "abc1234", base="feature")):
            with self.subTest(pull=other):
                self.assertIsNone(sottomodulo.merge_di_chiusura(385, [other]))

    def test_closed_without_a_pull_request(self):
        self.assertIsNone(sottomodulo.merge_di_chiusura(386, PULLS))


class Main(unittest.TestCase):
    def run_main(self, answer):
        """main() with call() replaced by `answer`: the exit status, what it
        prints and the paths it reads."""
        read = []

        def call(path, token):
            read.append(path)
            return answer(path)
        out = io.StringIO()
        with mock.patch.object(sottomodulo, "call", call), redirect_stdout(out), \
                mock.patch.dict(os.environ, {"GH_TOKEN": "x"}):
            code = sottomodulo.main(["sottomodulo.py", REPO, "385"])
        return code, out.getvalue(), read

    def test_reads_every_page_and_never_the_timeline(self):
        # G19, 2026-12-24 (#1165): with a token not granted solid-space the
        # timeline has no references to the pull requests, and no error.
        full = [pull(n, "", "0000000") for n in range(1000, 1100)]

        def answer(path):
            return PULLS if path.endswith("&page=3") else full
        code, out, read = self.run_main(answer)
        self.assertEqual((code, out), (0, "abc1234\n"))
        self.assertEqual(len(read), 3)
        self.assertFalse([p for p in read if "timeline" in p])

    def test_a_failed_read_is_not_an_empty_answer(self):
        # avvia.sh turns the error into "unknown", and the issue waits.
        def answer(path):
            raise urllib.error.HTTPError(path, 403, "Forbidden", None, None)
        with self.assertRaises(urllib.error.HTTPError):
            self.run_main(answer)


if __name__ == "__main__":
    unittest.main()
