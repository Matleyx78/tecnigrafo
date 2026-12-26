# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Tecnigrafo authors

"""Check that LibreDWG can read each DWG source used for verification."""

import argparse
import re
import subprocess
import sys
from pathlib import Path

VERIFICATION_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(VERIFICATION_ROOT.parents[1] / "scripts"))
import sorgenti  # noqa: E402

TIMEOUT_SECONDS = 60
DIAGNOSTIC_LINES = 5
ERROR_LINE = re.compile(rb"\s*ERROR\b")
ERRORS_ON_STDERR = "dwgread reported errors on stderr"

# Errors of LibreDWG itself on a sound file, by source name: the only ERROR
# line that dwgread writes, once or more (README.md, «Errori noti di
# LibreDWG»). Any other outcome fails, a clean read included: the entry is then
# to be removed.
KNOWN_ERRORS = {
    "dwg-blocchi-2018": b"ERROR: bit_read_RC buffer overflow at 54.3 >= 0",
}


def read_dwg(dwgread: str, source: Path) -> tuple[str | None, list[bytes]]:
    try:
        result = subprocess.run(
            [dwgread, "-O", "JSON", str(source.resolve())],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE,
            timeout=TIMEOUT_SECONDS,
            check=False,
        )
    except subprocess.TimeoutExpired as error:
        return f"timed out after {TIMEOUT_SECONDS:g} s", (error.stderr or b"").splitlines()
    except OSError as error:
        return str(error), []

    lines = result.stderr.splitlines()
    errors = [line for line in lines if ERROR_LINE.match(line)]
    if result.returncode:
        return f"dwgread exited with {result.returncode}", errors or lines
    if errors:
        return ERRORS_ON_STDERR, errors
    return None, []


def is_known_error(name: str, reason: str | None, details: list[bytes]) -> bool:
    return (name in KNOWN_ERRORS and reason == ERRORS_ON_STDERR
            and all(line.strip() == KNOWN_ERRORS[name] for line in details))


def main(argv: list[str] | None = None, root: Path = VERIFICATION_ROOT) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sources", type=Path, help="directory of downloaded verification sources")
    parser.add_argument("dwgread", help="path to the LibreDWG dwgread program")
    args = parser.parse_args(argv)

    try:
        names = [entry["name"] for entry in sorgenti.leggi(root) if entry.get("format") == "dwg"]
    except (OSError, ValueError, KeyError) as error:
        print(f"Cannot load verification sources: {error}", file=sys.stderr)
        return 1
    if not names:
        print("LibreDWG: no DWG sources to read.")
        return 0

    failures = 0
    known = 0
    for name in names:
        reason, details = read_dwg(args.dwgread, args.sources / name)
        if is_known_error(name, reason, details):
            known += 1
            print(f"{name}: known LibreDWG error")
        elif reason is None and name not in KNOWN_ERRORS:
            print(f"{name}: ok")
        else:
            failures += 1
            if reason is None:
                reason = "read without its known error: remove it from KNOWN_ERRORS"
            print(f"{name}: error ({reason})")
            for line in details[:DIAGNOSTIC_LINES]:
                print(f"  {line.decode('utf-8', errors='replace')}")

    print(f"LibreDWG: {len(names) - known - failures} ok, {known} known, {failures} errors "
          f"({len(names)} DWG sources).")
    return int(failures > 0)


if __name__ == "__main__":
    sys.exit(main())
