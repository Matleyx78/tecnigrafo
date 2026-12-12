#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Tecnigrafo authors
#
# Checks the form of the entity lines of the verification cases against the
# format of docs/verifica/rapporto.md, without running the program
# (docs/DECISIONI.md, 2026-12-12; #1143, «Riferimenti che contraddicono il
# catalogo», point 2). A case in tests/verifica/in-attesa/ is never run before
# its package, so an expected line that no program can write (an ellipse
# whole ellipse with start=0 end=360, a LINE with z=) reached the package and
# stopped it (RT19, RT21 in 0.8.2). The check reads the entity lines of the
# lists of every atteso.txt (entities:, preview:, …): "<id> TYPE key=value …"
# or "TYPE key=value …", and for every known type it checks that each
# property is one of the format (KEYS, copied from rapporto.md: a test checks
# that every key is written there) and the rules of the format that a
# reference got wrong:
#
# - ELLIPSE: `start` and `end` together or neither, and never `start=0
#   end=360`: a whole ellipse does not write them.
#
# The definitions of domande.tgq have their own, looser rules (any order,
# other spellings of colours) and the case reader checks them; the answers
# are not all entity lines. What stays semantic (the order of redo:, a point
# off a curve, the end of an arc written 360 instead of 0, since the reports
# also write ends beyond 360) is left to the writer and the reviewer. Lines
# of types the format does not know are left alone.
#
#     python3 scripts/forma_atteso.py [cases folder]   # default tests/verifica/casi
#
# Prints one line per error ("<file>:<line>: <reason>") and exits 1 if there
# is any, 0 otherwise.

from __future__ import annotations

import re
import sys
from pathlib import Path

TEXT = ["position", "alignment-point", "height", "rotation", "width-factor", "oblique", "style",
        "mirror-x", "mirror-y", "horizontal", "vertical", "face", "value", "z", "alignment-z",
        "~box"]
# The properties of every type (rapporto.md, "Entità"), then the ones of
# stage 0.5 (thickness, extrusion) and 0.6 (layer and the others) that every
# entity can have.
KEYS: dict[str, list[str]] = {
    "LWPOLYLINE": ["closed", "linetype-generation", "width", "vertex", "bulge", "start-width",
                   "end-width", "elevation"],
    "LINE": ["start", "end", "start-z", "end-z"],
    "CIRCLE": ["center", "radius", "z"],
    "ARC": ["center", "radius", "start-angle", "end-angle", "z"],
    "TEXT": TEXT,
    "SOLID": ["vertex"],
    "ELLIPSE": ["center", "major-axis", "ratio", "start", "end"],
    "MTEXT": ["insertion", "height", "width", "attachment", "rotation", "style", "line-spacing",
              "line-spacing-style", "direction", "value", "~lines"],
    "ATTDEF": TEXT + ["tag", "prompt", "invisible", "constant", "verify", "preset",
                      "lock-position"],
    "ATTRIB": ["owner"] + TEXT + ["tag", "invisible", "lock-position"],
    "INSERT": ["block", "insertion", "scale", "rotation"],
    "DIMENSION": ["kind", "style", "origin1", "origin2", "line-point", "rotation", "first",
                  "second", "arc-point", "center", "point", "point1", "point2", "type",
                  "text-point", "measurement", "text", "text-rotation", "user-text-position",
                  "overrides", "~text"],
    "HATCH": ["pattern", "solid", "angle", "scale", "double", "islands", "origin", "loop",
              "vertex", "bulge", "line", "arc", "circle", "ellipse", "spline", "seed"],
    "SPLINE": ["degree", "closed", "periodic", "rational", "linear", "method", "knots-from",
               "knots", "control", "weight", "fit", "start-tangent", "end-tangent",
               "knot-tolerance", "control-tolerance", "fit-tolerance", "z"],
}
COMMON = ["thickness", "extrusion", "layer", "color", "linetype", "ltscale", "lineweight"]

ENTITY = re.compile(r"^(?:\d+ )?([A-Z][A-Z0-9_]*) (\S+=.*)$")


def proprieta(text: str) -> list[tuple[str, str]] | None:
    """The `key=value` pairs of an entity line, quotes respected; None if a
    word is not key=value or a quote is not closed."""
    out, word, quoted, escaped = [], "", False, False
    for ch in text + " ":
        if quoted:
            word += ch
            if escaped:
                escaped = False
            elif ch == "\\":
                escaped = True
            elif ch == '"':
                quoted = False
        elif ch == '"':
            quoted = True
            word += ch
        elif ch == " ":
            if word:
                if "=" not in word:
                    return None
                key, value = word.split("=", 1)
                out.append((key, value))
            word = ""
        else:
            word += ch
    return None if quoted else out


def errori_entita(kind: str, text: str) -> list[str]:
    """What is wrong in the properties `text` of an entity of type `kind`;
    nothing for a type the format does not know."""
    if kind not in KEYS:
        return []
    props = proprieta(text)
    if props is None:
        return [f"{kind}: a word is not key=value, or a quote is not closed"]
    allowed = set(KEYS[kind]) | set(COMMON)
    errors = [f"{kind}: unknown property `{key}` (docs/verifica/rapporto.md)"
              for key, _ in props if key not in allowed]
    if kind == "ELLIPSE":
        values = dict(props)
        if ("start" in values) != ("end" in values):
            errors.append("ELLIPSE: `start` and `end` go together (an arc) or neither "
                          "(the whole ellipse)")
        elif values.get("start") == "0" and values.get("end") == "360":
            errors.append("ELLIPSE: a whole ellipse does not write `start=0 end=360` "
                          "(docs/verifica/rapporto.md, ELLIPSE)")
    return errors


def righe_atteso(text: str) -> list[tuple[int, str, str]]:
    """The entity lines of an atteso.txt: (line, type, properties)."""
    out = []
    for number, line in enumerate(text.splitlines(), 1):
        if not line.startswith("  "):
            continue
        m = ENTITY.match(line.strip())
        if m:
            out.append((number, m.group(1), m.group(2)))
    return out


def controlla(folder: Path) -> list[str]:
    """Every error of the cases under `folder` (<area>/<name>/)."""
    errors = []
    for path in sorted(folder.glob("*/*/atteso.txt")):
        text = path.read_text(encoding="utf-8-sig")
        for number, kind, props in righe_atteso(text):
            for error in errori_entita(kind, props):
                errors.append(f"{path.as_posix()}:{number}: {error}")
    return errors


def main(argv: list[str]) -> int:
    folder = Path(argv[1]) if len(argv) > 1 else Path("tests/verifica/casi")
    errors = controlla(folder)
    for error in errors:
        print(error)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
