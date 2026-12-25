#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Tecnigrafo authors
#
# The merge that closed a package of solid-space (docs/DECISIONI.md,
# 2026-12-12; #1197, pista 10). scripts/avvia.sh does not start an issue that
# depends on a package of solid-space until its line "**Sottomodulo di
# solid-space:**" is written (.github/workflows/sottomodulo.yml,
# scripts/dipendenze.py --sottomodulo): PT19 of 0.8.2 started without it and
# stopped at once.
#
# The merge is the one of a pull request merged into main of solid-space that
# closes the issue (Closes #N), found in the list of the pull requests. Not in
# the timeline of the issue: a token that is not granted that repository gets
# the timeline without the references to the pull requests, and no error, so
# the issue would start without its line (test G19 of 2026-12-24, #1165). An
# issue closed without such a pull request (a request, a decision) prints
# nothing: it moves no submodule. A failed read is an error, never "nothing".
#
#     python3 scripts/sottomodulo.py <owner/solid-space> <issue>
#
# Prints the merge commit, or nothing. Environment: GH_TOKEN.

from __future__ import annotations

import json
import os
import sys
import urllib.request
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import catena  # noqa: E402

API = "https://api.github.com"
MAIN = "main"


def merge_di_chiusura(issue: int, pulls: list[dict]) -> str | None:
    """The merge commit of the latest of `pulls` (as the REST API lists them)
    merged into main that closes `issue`."""
    found = [pr for pr in pulls
             if pr.get("merged_at") and pr.get("merge_commit_sha")
             and (pr.get("base") or {}).get("ref") == MAIN
             and issue in catena.chiude(pr.get("body") or "")]
    return max(found, key=lambda pr: (pr["merged_at"], pr["number"]))["merge_commit_sha"] if found else None


def call(path: str, token: str):
    req = urllib.request.Request(f"{API}/{path}", headers={
        "Authorization": f"Bearer {token}", "Accept": "application/vnd.github+json"})
    with urllib.request.urlopen(req) as resp:
        return json.loads(resp.read() or "null")


def pull_chiuse(repo: str, token: str) -> list[dict]:
    """Every closed pull request of `repo` towards main."""
    out: list[dict] = []
    page = 1
    while True:
        batch = call(f"repos/{repo}/pulls?state=closed&base={MAIN}&per_page=100&page={page}", token)
        out += batch
        if len(batch) < 100:
            return out
        page += 1


def main(argv: list[str]) -> int:
    if len(argv) != 3 or not argv[2].isdigit():
        print(f"usage: {argv[0]} <owner/solid-space> <issue>", file=sys.stderr)
        return 2
    other, issue = argv[1], int(argv[2])
    token = os.environ["GH_TOKEN"]
    merge = merge_di_chiusura(issue, pull_chiuse(other, token))
    if merge:
        print(merge)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
