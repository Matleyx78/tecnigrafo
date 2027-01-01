#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Tecnigrafo authors
#
# The issues that a merge frees (docs/agenti/catena.md, "Dopo il merge";
# docs/adr/0053, point 6; docs/DECISIONI.md, 2026-11-28, Catena 7). Run by
# .github/workflows/dopo-il-merge.yml after the lines "Avvia dopo il merge".
#
# An open issue is freed by the merge of a pull request when:
# - it has an agente:claude or agente:codex label;
# - one of the issues of its "**Dipende da:**" or "**Riferimenti:**" lines is
#   one the pull request closes (Closes #N);
# - all the issues of those lines in this repository are now closed (the ones
#   of another repository, owner/repo#N, are checked by scripts/avvia.sh);
# - it is not held (AA-Presa in carico), it has no start or "Presa in carico"
#   comment of the owner's account and no open pull request names it.
#
# At most LIMITE (default 8) chains are open at once: open pull requests of a
# chain not yet `pronta`, plus held issues without a pull request. A pull
# request is of a chain when it names (Closes #N, or a line "Avvia dopo il
# merge: #N") at least one open issue of its repository with an agent's label;
# the others, as the ones the owner carries on in a chat, take no place
# (docs/DECISIONI.md, 2027-01-01). The freed issues beyond the limit are
# printed as "oltre", to start by hand with scripts/avvia.sh.
#
#     python3 scripts/liberati.py <pr> [already started...]
#
# The issues already started are the ones of the lines "Avvia dopo il merge".
# They take a place each, except the ones that still wait for another issue:
# scripts/avvia.sh did not start them.
#
# With --tutte (the hourly run of .github/workflows/liberati.yml, and the
# merge of the opening of a stage; docs/DECISIONI.md, 2026-12-12; #1197,
# pistes 4 and 10) it takes every open issue of an open milestone that is
# free, not only the ones a merge freed: also an issue whose last dependency
# was a package of solid-space, closed in the other repository. There the
# dependencies of other repositories must be closed too, and the issue must
# not wait for the owner (`decisione`, `ferma`, `avvia-da-chat`).
# scripts/avvia.sh checks them again, with the submodule.
#
#     python3 scripts/liberati.py --tutte
#
# With the machine of the chain (MOTORE_CATENA=locale; docs/adr/0063) no start
# is a mention: an issue has started also when a job was sent to the machine or
# the machine wrote about it (scripts/macchina.py). Such an issue is an open
# chain even before the agent holds it: the job may wait for the quota. An issue
# that stopped to wait for another issue is not: the end of its job is in its
# pull request, already merged, and the issue still says "avviato".
#
# With the lines of work (scripts/linee.py; docs/DECISIONI.md, 2026-12-29) the
# places go to the free issues of the first line on, then of the second, and so
# on; in a line, by number. The issues of a line off do not start: they are
# printed as "spente". The issues a merge frees do not pass before the free
# ones of a line with precedence: they get only the places those leave, and
# the run of --tutte that follows starts the others. Without the issue of the
# lines, nothing changes.
#
#     python3 scripts/liberati.py --ammesse [N...]
#
# prints, of the issues of the lines "Avvia dopo il merge", the ones to start:
# all but the ones of a line off that have never started. A package that
# stopped and waits for a correction is a chain already open: it goes on.
#
# The machine is one for more repositories, and so are its places
# (docs/DECISIONI.md, 2026-12-30). LIBERATI_ANCHE names the other ones
# (owner/repo, separated by spaces), and counts only with the machine: their
# open chains take a place here, and their free issues of an open milestone
# compete for the places left, in the order of the lines. --tutte says which of
# them to start under "altri"; the run for a merge only leaves them their
# places, and the run of --tutte that follows starts them. The other
# repositories make no first start by themselves. When one of them cannot be
# read nothing starts: its chains would not be counted.
#
# Prints JSON: {"avvia": [N, ...], "oltre": [N, ...]}, and with the lines also
# "spente"; with LIBERATI_ANCHE also "altri", {"owner/repo": {the same keys}}.
# --ammesse prints the numbers. Environment: GH_TOKEN (or GITHUB_TOKEN),
# GITHUB_REPOSITORY, LIMITE, MOTORE_CATENA, LIBERATI_ANCHE.

from __future__ import annotations

import json
import os
import re
import sys
import urllib.request
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import catena  # noqa: E402
import linee  # noqa: E402
import macchina  # noqa: E402

API = "https://api.github.com"
HELD = "AA-Presa in carico"
AGENTS = {"agente:claude", "agente:codex"}
DEP_LINE = re.compile(r"^\*\*(?:Dipende da|Riferimenti):\*\*(.*)$", re.MULTILINE)
SAME_REPO = re.compile(r"(?<![\w./-])#(\d+)")
OTHER_REPO = re.compile(r"([A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+)#(\d+)")
REPO = re.compile(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+")
WAITING = {"decisione", "ferma", "avvia-da-chat"}
STARTED = re.compile(r"^\s*@(?:claude|codex)\b|Presa in carico", re.IGNORECASE | re.MULTILINE)


def dipendenze(body: str) -> list[int]:
    """The issues of this repository named in the dependency lines."""
    out: list[int] = []
    for line in DEP_LINE.findall(catena.fuori_dal_codice(body or "")):
        for n in SAME_REPO.findall(line):
            if int(n) not in out:
                out.append(int(n))
    return out


def esterne(body: str) -> list[tuple[str, int]]:
    """The issues of other repositories named in the dependency lines."""
    out: list[tuple[str, int]] = []
    for line in DEP_LINE.findall(catena.fuori_dal_codice(body or "")):
        for repo, n in OTHER_REPO.findall(line):
            if (repo, int(n)) not in out:
                out.append((repo, int(n)))
    return out


def tutte_libere(aperte: list[dict]) -> list[int]:
    """--tutte: the open issues of an open milestone with an agent, not held
    nor waiting for the owner, whose dependencies in this repository are all
    closed (or that have none), sorted."""
    numeri_aperti = {r["number"] for r in aperte}
    out = []
    for r in aperte:
        if "pull_request" in r or (r.get("milestone") or {}).get("state") != "open":
            continue
        labels = {lab["name"] for lab in r["labels"]}
        if not labels & AGENTS or HELD in labels or labels & WAITING:
            continue
        if any(n in numeri_aperti for n in dipendenze(r.get("body") or "")):
            continue
        out.append(r["number"])
    return sorted(out)


def candidati(aperte: list[dict], chiuse: set[int]) -> list[int]:
    """The open issues (as the REST API lists them, pull requests included)
    freed by closing `chiuse`, sorted. Starts and linked pull requests are
    checked afterwards, with the comments."""
    numeri_aperti = {r["number"] for r in aperte}
    out = []
    for r in aperte:
        if "pull_request" in r:
            continue
        labels = {lab["name"] for lab in r["labels"]}
        if not labels & AGENTS or HELD in labels:
            continue
        deps = dipendenze(r.get("body") or "")
        if not set(deps) & chiuse:
            continue
        if any(n in numeri_aperti for n in deps):
            continue
        out.append(r["number"])
    return sorted(out)


def in_attesa(aperte: list[dict], numeri: list[int], pronta=lambda n: True) -> set[int]:
    """The issues of `numeri` that scripts/avvia.sh does not start, because
    they wait for another issue: an open one of this repository, or one of
    another repository (`pronta(n)` False)."""
    corpi = {r["number"]: r.get("body") or "" for r in aperte}
    return {n for n in numeri
            if any(d in corpi for d in dipendenze(corpi.get(n, ""))) or not pronta(n)}


def catene_aperte(aperte: list[dict]) -> int:
    """Open pull requests of a chain not yet `pronta`, plus held issues that no
    open pull request names. `aperte` are the open issues and pull requests of
    one repository: a pull request is of a chain when it names at least one of
    those issues with an agent (docs/DECISIONI.md, 2027-01-01)."""
    con_agente = {r["number"] for r in aperte if "pull_request" not in r
                  and AGENTS & {lab["name"] for lab in r["labels"]}}
    nominate = set()
    count = 0
    for r in aperte:
        if "pull_request" in r:
            sue = catena.collegate(r.get("body") or "")
            nominate.update(sue)
            if con_agente.intersection(sue) \
                    and "pronta" not in {lab["name"] for lab in r["labels"]}:
                count += 1
    for r in aperte:
        if "pull_request" not in r and r["number"] not in nominate \
                and HELD in {lab["name"] for lab in r["labels"]}:
            count += 1
    return count


def alla_macchina(aperte: list[dict], gia: list[int], stato, pronta=lambda n: True) -> int:
    """The chains of the machine that catene_aperte does not see: the issues
    with an agent, not held nor waiting for the owner, that no open pull
    request names, whose job is on its way or not over (`stato(n)`,
    scripts/macchina.py). The ones of `gia` are counted by scegli.

    An issue left at "avviato" that waits for another issue (in_attesa) is not
    counted: its job is over. A job that runs has its issue held, and one still
    to start ("mandato", "in-coda") counts even if the issue waits."""
    nominate = set()
    for r in aperte:
        if "pull_request" in r:
            nominate.update(catena.collegate(r.get("body") or ""))
    count = 0
    for r in aperte:
        labels = {lab["name"] for lab in r["labels"]}
        if ("pull_request" in r or not labels & AGENTS or r["number"] in nominate
                or r["number"] in gia or labels & (WAITING | {HELD, "pronta"})):
            continue
        adesso = stato(r["number"])
        if adesso == "avviato" and in_attesa(aperte, [r["number"]], pronta):
            continue
        count += adesso in ("mandato", *macchina.ATTIVI)
    return count


def libere(aperte: list[dict], base: list[int], gia: list[int], avviata, pronta) -> list[int]:
    """The issues of `base` that nobody has started yet: not of `gia`, not
    named by an open pull request, without a start (`avviata(n)`) and with
    the dependencies in other repositories closed (`pronta(n)`)."""
    nominate = set()
    for r in aperte:
        if "pull_request" in r:
            nominate.update(catena.collegate(r.get("body") or ""))
    return [n for n in base
            if n not in gia and n not in nominate and not avviata(n) and pronta(n)]


def scegli(aperte: list[dict], chiuse: set[int] | None, gia: list[int], avviata, limite: int,
           pronta=lambda n: True, altre: int = 0, posto=None,
           fuori: dict[str, list[tuple[int, int | None]]] | None = None) -> dict:
    """The freed issues to start now and the ones beyond the limit. `gia` are
    the issues of the lines "Avvia dopo il merge", already started if they do
    not wait for another issue (in_attesa); `avviata(n)` is True when issue n
    has a start or "Presa in carico" comment. With `chiuse` None (--tutte)
    every free issue counts, if `pronta(n)` (its dependencies in other
    repositories closed). `altre` are more open chains
    (alla_macchina, and the ones of the other repositories). `posto(n)` is the
    precedence of issue n among the lines of work, None when its line is off;
    without `posto` there are no lines. `fuori` are the free issues of the
    other repositories, each with its precedence: they compete for the same
    places, and at the same precedence come after the ones of this one."""
    base = tutte_libere(aperte) if chiuse is None else candidati(aperte, chiuse)
    liberate = set(base)
    if chiuse is not None and (posto is not None or fuori):
        base = sorted(liberate | set(tutte_libere(aperte)))
    partite = len(gia) - len(in_attesa(aperte, gia, pronta))
    posti = max(0, limite - catene_aperte(aperte) - altre - partite)
    # "" is this repository: it sorts before the others.
    tutte = [("", n, posto(n) if posto else 0)
             for n in libere(aperte, base, gia, avviata, pronta)]
    tutte += [(repo, n, p) for repo, issues in (fuori or {}).items() for n, p in issues]
    accese = sorted((p, repo, n) for repo, n, p in tutte if p is not None)

    def di(repo: str) -> dict:
        out = {"avvia": [n for _, r, n in accese[:posti] if r == repo],
               "oltre": [n for _, r, n in accese[posti:] if r == repo]}
        if posto is not None:
            out["spente"] = sorted(n for r, n, p in tutte if r == repo and p is None)
        return out

    out = {k: [n for n in v if n in liberate] for k, v in di("").items()}
    if fuori is not None:
        out["altri"] = {repo: di(repo) for repo in fuori}
    return out


def ammesse(numeri: list[int], avviata, posto=None) -> list[int]:
    """--ammesse: the issues of `numeri` to start, all but the ones of a line
    off that have never started."""
    return [n for n in numeri if posto is None or posto(n) is not None or avviata(n)]


def call(path: str, token: str):
    req = urllib.request.Request(f"{API}/{path}", headers={
        "Authorization": f"Bearer {token}", "Accept": "application/vnd.github+json"})
    with urllib.request.urlopen(req) as resp:
        return json.loads(resp.read() or "null")


class Repo:
    """The open issues of a repository, as GitHub gives them, and what
    scegli asks about each. `righe` are the lines of work (scripts/linee.py)."""

    def __init__(self, nome: str, token: str, righe: list[linee.Linea] | None):
        self.nome, self.token, self.righe = nome, token, righe
        self.owner = nome.split("/")[0].lower()
        self.aperte: list[dict] = []
        for page in range(1, 6):
            batch = call(f"repos/{nome}/issues?state=open&per_page=100&page={page}", token)
            self.aperte += batch
            if len(batch) < 100:
                break
        self.per_numero = {r["number"]: r for r in self.aperte}
        self.letti: dict[int, list[dict]] = {}

    def commenti(self, n: int) -> list[dict]:
        if n not in self.letti:
            self.letti[n] = macchina.semplici(
                call(f"repos/{self.nome}/issues/{n}/comments?per_page=100", self.token))
        return self.letti[n]

    def stato(self, n: int) -> str | None:
        return macchina.stato(self.commenti(n), self.owner)

    def avviata(self, n: int) -> bool:
        return self.stato(n) is not None or any(
            c["login"].lower() == self.owner and STARTED.search(c["body"])
            for c in self.commenti(n))

    def pronta(self, n: int) -> bool:
        body = self.per_numero.get(n, {}).get("body") or ""
        return all(call(f"repos/{other}/issues/{m}", self.token)["state"] == "closed"
                   for other, m in esterne(body))

    def posto(self, n: int) -> int | None:
        if not self.righe:  # the lines cannot be read: all off
            return None
        labels = {lab["name"] for lab in self.per_numero.get(n, {}).get("labels", [])}
        return linee.posto(labels, self.righe, self.nome.split("/")[1].lower())

    def alla_macchina(self, gia: list[int]) -> int:
        return alla_macchina(self.aperte, gia, self.stato, self.pronta)

    def da_avviare(self) -> list[tuple[int, int | None]]:
        """The free issues of the open milestones, each with its precedence."""
        return [(n, 0 if self.righe is None else self.posto(n))
                for n in libere(self.aperte, tutte_libere(self.aperte), [], self.avviata,
                                self.pronta)]


def altri_repository(testo: str, repo: str) -> list[str]:
    """The repositories of LIBERATI_ANCHE, without this one."""
    out: list[str] = []
    for nome in testo.split():
        if not REPO.fullmatch(nome):
            raise ValueError(f"LIBERATI_ANCHE: {nome!r} is not owner/repo")
        if nome.lower() != repo.lower() and nome not in out:
            out.append(nome)
    return out


def main(argv: list[str]) -> int:
    tutte = argv[1:] == ["--tutte"]
    solo_ammesse = argv[1:2] == ["--ammesse"]
    numeri = argv[2:] if solo_ammesse else argv[1:]
    if not tutte and (not all(n.isdigit() for n in numeri) or not (numeri or solo_ammesse)):
        print(f"usage: {argv[0]} <pr> [already started...] | --tutte | --ammesse [N...]",
              file=sys.stderr)
        return 2
    if solo_ammesse and not numeri:
        return 0
    repo = os.environ.get("GITHUB_REPOSITORY", "Matleyx78/tecnigrafo")
    token = os.environ.get("GH_TOKEN") or os.environ["GITHUB_TOKEN"]
    limite = int(os.environ.get("LIMITE") or "8")
    locale = (os.environ.get("MOTORE_CATENA") or "").lower() == "locale"
    try:
        altri = altri_repository(os.environ.get("LIBERATI_ANCHE") or "", repo) if locale else []
    except ValueError as error:
        print(error, file=sys.stderr)
        return 1
    try:
        righe = linee.carica(call, token)
    except linee.Errore as error:
        print(f"the lines of work cannot be read, no new chain starts: {error}", file=sys.stderr)
        if not solo_ammesse:
            return 1
        righe = []  # every line off: the chains already open go on
    chiuse = None
    if not tutte and not solo_ammesse:
        pr = call(f"repos/{repo}/pulls/{argv[1]}", token)
        chiuse = {n for n in catena.chiude(pr.get("body") or "")
                  if call(f"repos/{repo}/issues/{n}", token)["state"] == "closed"}
    qui = Repo(repo, token, righe)
    posto = None if righe is None else qui.posto
    if solo_ammesse:
        print("\n".join(str(n) for n in ammesse([int(n) for n in numeri], qui.avviata, posto)))
        return 0
    gia = [] if tutte else [int(n) for n in argv[2:]]
    altre = qui.alla_macchina(gia) if locale else 0
    fuori = {} if altri else None
    for nome in altri:
        la = Repo(nome, token, righe)
        altre += catene_aperte(la.aperte) + la.alla_macchina([])
        fuori[nome] = la.da_avviare()
    print(json.dumps(scegli(qui.aperte, chiuse, gia, qui.avviata, limite, qui.pronta, altre,
                            posto, fuori)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
