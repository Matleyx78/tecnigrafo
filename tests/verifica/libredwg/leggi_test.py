# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Tecnigrafo authors

"""Exercise the LibreDWG CI check with fake manifests and a fake dwgread."""

import io
import json
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import patch

import leggi


class ReadDwgTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.sources = self.root / "downloaded files"
        self.sources.mkdir()
        self.dwgread = self.root / "dwgread"
        self.dwgread.write_text(
            f"#!{sys.executable}\n"
            "import sys\n"
            "import time\n"
            "from pathlib import Path\n"
            "if len(sys.argv) != 4 or sys.argv[1:3] != ['-O', 'JSON']:\n"
            "    sys.exit('unexpected dwgread arguments')\n"
            "mode = Path(sys.argv[3]).read_text(encoding='utf-8')\n"
            "print('{\"output\": \"discarded\"}')\n"
            "if mode == 'warning':\n"
            "    print('Warning: harmless message', file=sys.stderr)\n"
            "if mode == 'exit':\n"
            "    sys.exit('failed to open drawing')\n"
            "if mode == 'error':\n"
            "    print('warning\\n' * 8 + 'ERROR: broken drawing', file=sys.stderr)\n"
            "if mode == 'repeated error':\n"
            "    print('ERROR: broken drawing\\n' * 9, file=sys.stderr)\n"
            "if mode == 'two errors':\n"
            "    print('ERROR: broken drawing\\nERROR: another one', file=sys.stderr)\n"
            "if mode == 'error and exit':\n"
            "    sys.exit('ERROR: broken drawing')\n"
            "if mode == 'timeout':\n"
            "    time.sleep(60)\n",
            encoding="utf-8",
        )
        self.dwgread.chmod(0o755)

    def manifest(self, path, *entries):
        manifest = self.root / path
        manifest.parent.mkdir(parents=True, exist_ok=True)
        manifest.write_text(json.dumps({"format": 1, "sources": entries}), encoding="utf-8")

    def source(self, name, mode):
        (self.sources / name).write_text(mode, encoding="utf-8")
        return {"name": name, "format": "dwg"}

    def run_check(self):
        output = io.StringIO()
        with redirect_stdout(output):
            status = leggi.main([str(self.sources), str(self.dwgread)], root=self.root)
        return status, output.getvalue()

    def test_reads_dwg_sources_from_both_manifest_locations(self):
        self.manifest("sorgenti.json", self.source("plain", "ok"), {"name": "untyped"})
        self.manifest("sorgenti/0.8.3-RT10.json", self.source("with space", "warning"))
        status, output = self.run_check()
        self.assertEqual(status, 0, output)
        self.assertEqual(output.splitlines(), [
            "plain: ok", "with space: ok", "LibreDWG: 2 ok, 0 known, 0 errors (2 DWG sources).",
        ])

    def test_reports_failed_exit_and_stderr_error_and_continues(self):
        self.manifest("sorgenti.json", self.source("bad-exit", "exit"),
                      self.source("bad-stderr", "error"), self.source("last", "ok"))
        status, output = self.run_check()
        self.assertEqual(status, 1, output)
        self.assertIn("bad-exit: error (dwgread exited with 1)\n  failed to open drawing", output)
        self.assertIn("bad-stderr: error (dwgread reported errors on stderr)\n  ERROR: broken drawing", output)
        self.assertIn("last: ok\nLibreDWG: 1 ok, 0 known, 2 errors (3 DWG sources).", output)

    def test_reports_timeout(self):
        self.manifest("sorgenti.json", self.source("slow", "timeout"))
        with patch.object(leggi, "TIMEOUT_SECONDS", 0.1):
            status, output = self.run_check()
        self.assertEqual(status, 1, output)
        self.assertIn("slow: error (timed out after 0.1 s)", output)

    def test_accepts_only_the_exact_known_error_of_a_source(self):
        known = {"known": b"ERROR: broken drawing"}
        with patch.object(leggi, "KNOWN_ERRORS", known):
            self.manifest("sorgenti.json", self.source("known", "error"), self.source("last", "ok"))
            for mode in ("error", "repeated error"):
                with self.subTest(mode=mode):
                    self.source("known", mode)
                    status, output = self.run_check()
                    self.assertEqual(status, 0, output)
                    self.assertEqual(output.splitlines(), [
                        "known: known LibreDWG error", "last: ok",
                        "LibreDWG: 1 ok, 1 known, 0 errors (2 DWG sources).",
                    ])

            for mode in ("two errors", "error and exit", "exit"):
                with self.subTest(mode=mode):
                    self.source("known", mode)
                    status, output = self.run_check()
                    self.assertEqual(status, 1, output)
                    self.assertIn("known: error (dwgread ", output)
                    self.assertIn("LibreDWG: 1 ok, 0 known, 1 errors (2 DWG sources).", output)

    def test_known_error_does_not_cover_another_source(self):
        self.manifest("sorgenti.json", self.source("other", "error"))
        with patch.object(leggi, "KNOWN_ERRORS", {"known": b"ERROR: broken drawing"}):
            status, output = self.run_check()
        self.assertEqual(status, 1, output)
        self.assertIn("other: error (dwgread reported errors on stderr)", output)

    def test_known_error_that_is_gone_fails(self):
        self.manifest("sorgenti.json", self.source("known", "ok"))
        with patch.object(leggi, "KNOWN_ERRORS", {"known": b"ERROR: broken drawing"}):
            status, output = self.run_check()
        self.assertEqual(status, 1, output)
        self.assertIn("known: error (read without its known error: remove it from KNOWN_ERRORS)", output)

    def test_no_dwg_registers_success_without_running_dwgread(self):
        self.manifest("sorgenti.json", {"name": "legacy"}, {"name": "explicit", "format": "dxf"})
        self.dwgread.unlink()
        status, output = self.run_check()
        self.assertEqual(status, 0, output)
        self.assertEqual(output, "LibreDWG: no DWG sources to read.\n")


if __name__ == "__main__":
    unittest.main()
