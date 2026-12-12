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
# The merge is the one of a merged pull request of solid-space that closes the
# issue (Closes #N), found among the cross-references of the issue. An issue
# closed without such a pull request (a request, a decision) prints nothing:
# it moves no submodule.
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


def merge_di_chiusura(issue: int, repo: str, timeline: list[dict], pull) -> str | None:
    """The merge commit of the last merged pull request of `repo` that closes
    `issue`, among the cross-references of the timeline; `pull(n)` gives a
    pull request."""
    found = None
    for e in timeline:
        src = (e.get("source") or {}).get("issue") or {}
        if (e.get("event") != "cross-referenced" or not (src.get("pull_request") or {}).get("merged_at")
                or (src.get("repository") or {}).get("full_name", repo).lower() != repo.lower()):
            continue
        pr = pull(src["number"])
        if issue in catena.chiude(pr.get("body") or "") and pr.get("merge_commit_sha"):
            found = pr["merge_commit_sha"]
    return found


def call(path: str, token: str):
    req = urllib.request.Request(f"{API}/{path}", headers={
        "Authorization": f"Bearer {token}", "Accept": "application/vnd.github+json"})
    with urllib.request.urlopen(req) as resp:
        return json.loads(resp.read() or "null")


def main(argv: list[str]) -> int:
    if len(argv) != 3 or not argv[2].isdigit():
        print(f"usage: {argv[0]} <owner/solid-space> <issue>", file=sys.stderr)
        return 2
    other, issue = argv[1], int(argv[2])
    token = os.environ["GH_TOKEN"]
    timeline: list[dict] = []
    for page in range(1, 11):
        batch = call(f"repos/{other}/issues/{issue}/timeline?per_page=100&page={page}", token)
        timeline += batch
        if len(batch) < 100:
            break
    merge = merge_di_chiusura(issue, other, timeline,
                              lambda n: call(f"repos/{other}/pulls/{n}", token))
    if merge:
        print(merge)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
