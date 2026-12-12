# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Tecnigrafo authors
#
# Tests of scripts/forma_atteso.py: the form of the entity lines of atteso.txt
# against docs/verifica/rapporto.md (#1143, «Riferimenti che contraddicono il
# catalogo»).
#
#     python3 -m unittest discover -s scripts -p '*_test.py'

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import forma_atteso  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent


class Catalogo(unittest.TestCase):
    def test_every_key_is_in_the_format(self):
        # The keys are copied from rapporto.md: a key that is not written
        # there is a mistake of this script.
        text = (ROOT / "docs/verifica/rapporto.md").read_text(encoding="utf-8")
        for kind, keys in forma_atteso.KEYS.items():
            self.assertIn(f"`{kind}`", text)
            for key in keys + forma_atteso.COMMON:
                self.assertIn(f"`{key}", text, f"{kind}: {key}")

    def test_the_cases_of_main_are_well_formed(self):
        self.assertEqual(forma_atteso.controlla(ROOT / "tests/verifica/casi"), [])


class Errori(unittest.TestCase):
    def test_the_mistakes_of_0_8_2(self):
        # RT21: LINE with z= instead of start-z/end-z; RT19: the whole
        # ellipse written with start=0 end=360.
        self.assertIn("unknown property `z`",
                      forma_atteso.errori_entita("LINE", "start=0,0 end=10,0 z=1")[0])
        self.assertIn("start=0 end=360", forma_atteso.errori_entita(
            "ELLIPSE", "center=0,0 major-axis=10,0 ratio=0.5 start=0 end=360")[0])
        self.assertIn("together", forma_atteso.errori_entita(
            "ELLIPSE", "center=0,0 major-axis=10,0 ratio=0.5 start=90")[0])

    def test_good_lines(self):
        self.assertEqual(forma_atteso.errori_entita("LINE", "start=0,0 end=10,5 start-z=1"), [])
        self.assertEqual(forma_atteso.errori_entita(
            "TEXT", 'position=0,0 value="a b=c \\"d\\"" layer="Muri esterni" ~box=0,0;1,1'), [])
        self.assertEqual(forma_atteso.errori_entita(
            "ELLIPSE", "center=0,0 major-axis=10,0 ratio=0.5 start=90 end=484.7"), [])
        self.assertEqual(forma_atteso.errori_entita("POINT", "anything=1"), [])

    def test_quotes_not_closed(self):
        self.assertTrue(forma_atteso.errori_entita("TEXT", 'value="open'))

    def test_a_case_folder(self):
        with tempfile.TemporaryDirectory() as tmp:
            case = Path(tmp) / "line" / "z"
            case.mkdir(parents=True)
            (case / "atteso.txt").write_text(
                "tecnigrafo-report 1\n\n[final]\nentities:\n"
                "  257 LINE start=0,0 end=10,0 z=2\nmessages:\n  Command: LINE z=1\n"
                "preview:\n  ELLIPSE center=0,0 major-axis=1,0 ratio=1 start=0 end=360\n",
                encoding="utf-8")
            errors = forma_atteso.controlla(Path(tmp))
        self.assertEqual(len(errors), 2)
        self.assertTrue(errors[0].endswith("atteso.txt:5: LINE: unknown property `z` "
                                           "(docs/verifica/rapporto.md)"))
        self.assertIn("atteso.txt:9: ELLIPSE", errors[1])


if __name__ == "__main__":
    unittest.main()
