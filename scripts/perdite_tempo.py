#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Tecnigrafo authors
#
# Where the time of a stage goes (docs/DECISIONI.md, 2026-12-12; #1197): the
# script of the analysis of 0.8.2, brought into the repository and run by
# scripts/misura_pacchetti.py --perdite at every closing, with the two
# mistakes of that analysis corrected and the measures the decisions asked:
#
# - a stop labelled `decisione` on an issue and on the pull request that
#   closes it is one episode, not two (nine pairs in 0.8.2);
# - a label left on a closed issue ends when the issue closes (#1107 counted
#   106 hours that were 4.7);
# - an hour with nothing moving is attributed to what was pending, now also
#   "attesa della gemella": an issue of the stage whose own dependencies are
#   closed waits for a package of solid-space (98 hours in 0.8.2, that the
#   first script did not see);
# - three measures kept apart: hours with a package that could start and had
#   not started; hours taken from the critical path; the interventions of the
#   owner (manual merges, decisions, starts from the chat, `ferma`), to
#   compare stage with stage;
# - the weekly use of the subscriptions, read from the comments of the issue
#   «Uso settimanale degli abbonamenti» (#1204).
#
# Times are UTC; night is 22:00-5:30 Europe/Rome. The issue-events endpoint
# keeps only the most recent events: download right after the closing.

from __future__ import annotations

import datetime as dt
import re
import statistics as st
from collections import Counter, defaultdict
from zoneinfo import ZoneInfo

ROME = ZoneInfo("Europe/Rome")
STEP = dt.timedelta(minutes=10)
HOUR = STEP.total_seconds() / 3600
SS = "Matleyx78/solid-space"
DEP_LINE = re.compile(r"^\*\*(?:Dipende da|Riferimenti):\*\*(.*)$", re.MULTILINE)
SAME = re.compile(r"(?<![\w./-])#(\d+)")
OTHER = re.compile(r"([A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+)#(\d+)")
CLOSES = re.compile(r"\b(?:closes|fixes|resolves)\s+#(\d+)", re.IGNORECASE)
USE = re.compile(r"(Claude|ChatGPT|Codex)[^\n%]*?(\d+(?:[.,]\d+)?)\s*%", re.IGNORECASE)
WEEK_ISSUE = "Uso settimanale degli abbonamenti"


def ts(s: str) -> dt.datetime:
    return dt.datetime.fromisoformat(s.replace("Z", "+00:00"))


def night(t: dt.datetime) -> bool:
    loc = t.astimezone(ROME)
    h = loc.hour + loc.minute / 60
    return h >= 22 or h < 5.5


def part(t: dt.datetime) -> str:
    if night(t):
        return "notte"
    loc = t.astimezone(ROME)
    return ("weekend" if loc.weekday() >= 5 else "feriale") + (" giorno" if loc.hour < 17 else " sera")


def dipendenze(body: str) -> tuple[list[int], list[tuple[str, int]]]:
    """The issues of the dependency lines: this repository, other ones."""
    same: list[int] = []
    other: list[tuple[str, int]] = []
    for line in DEP_LINE.findall(body or ""):
        other += [(r, int(n)) for r, n in OTHER.findall(line)]
        same += [int(n) for n in SAME.findall(line)]
    return same, other


def intervalli(events: list[dict], label: str, end: dt.datetime,
               closed: dict[int, dt.datetime]) -> list[tuple[int, dt.datetime, dt.datetime]]:
    """(number, from, to) for every time `label` stayed on an issue or pull
    request. A label never taken away ends when the item closes, or at
    `end`."""
    open_: dict[int, dt.datetime] = {}
    out = []
    for e in sorted(events, key=lambda e: e["created_at"]):
        if e.get("label") != label:
            continue
        n, t = e["number"], ts(e["created_at"])
        if e["event"] == "labeled":
            open_.setdefault(n, t)
        elif e["event"] == "unlabeled" and n in open_:
            a = open_.pop(n)
            out.append((n, a, min(t, closed.get(n, t))))
    out += [(n, a, max(a, min(end, closed.get(n, end)))) for n, a in open_.items()]
    return out


def episodi(intervals: list[tuple[int, dt.datetime, dt.datetime]],
            chain_of: dict[int, int]) -> list[tuple[dt.datetime, dt.datetime]]:
    """The intervals of one chain (a pull request and the issues it closes,
    `chain_of[n]` the number that names it) merged where they overlap: one
    stop, one episode."""
    by_chain: dict[int, list[tuple[dt.datetime, dt.datetime]]] = defaultdict(list)
    for n, a, b in intervals:
        by_chain[chain_of.get(n, n)].append((a, b))
    out = []
    for spans in by_chain.values():
        spans.sort()
        cur_a, cur_b = spans[0]
        for a, b in spans[1:]:
            if a <= cur_b:
                cur_b = max(cur_b, b)
            else:
                out.append((cur_a, cur_b))
                cur_a, cur_b = a, b
        out.append((cur_a, cur_b))
    return sorted(out)


def catene(pulls: list[dict]) -> dict[int, int]:
    """Every issue closed by a pull request belongs to the chain of that pull
    request."""
    out = {}
    for p in pulls:
        for n in CLOSES.findall(p.get("body") or ""):
            out[int(n)] = p["number"]
    return out


def avvio(events: list[dict]) -> dict[int, dt.datetime]:
    """When work on an issue first started: the first `AA-Presa in carico`."""
    out: dict[int, dt.datetime] = {}
    for e in events:
        if e["event"] == "labeled" and e.get("label") == "AA-Presa in carico":
            t = ts(e["created_at"])
            if e["number"] not in out or t < out[e["number"]]:
                out[e["number"]] = t
    return out


class Stato:
    """The state of the issues of the stage at a time: which could start and
    had not, which wait for solid-space."""

    def __init__(self, issues: list[dict], started: dict[int, dt.datetime],
                 closed: dict[int, dt.datetime], ss_closed: dict[int, dt.datetime | None]):
        self.items = []
        for x in issues:
            same, other = dipendenze(x.get("body") or "")
            ss = [n for r, n in other if r.lower() == SS.lower()]
            self.items.append((x["number"], ts(x["created_at"]), same, ss))
        self.started, self.closed, self.ss_closed = started, closed, ss_closed

    def _done(self, closed_at: dt.datetime | None, t: dt.datetime) -> bool:
        return closed_at is not None and closed_at <= t

    def a(self, t: dt.datetime) -> tuple[bool, bool]:
        """(an issue could start and had not, an issue waits only for
        solid-space)."""
        startable = gemella = False
        for n, created, same, ss in self.items:
            if created > t or self._done(self.closed.get(n), t):
                continue
            if n in self.started and self.started[n] <= t:
                continue
            if not all(self._done(self.closed.get(d), t) for d in same):
                continue
            if all(self._done(self.ss_closed.get(d), t) for d in ss):
                startable = True
            else:
                gemella = True
        return startable, gemella


def percorso_critico(issues: list[dict], started: dict[int, dt.datetime],
                     closed: dict[int, dt.datetime],
                     ss_closed: dict[int, dt.datetime | None]) -> list[dict]:
    """The critical path, back from the issue closed last: each step goes to
    the dependency (of either repository) that closed last. For every issue
    on it: when it could start, when it started, when it closed."""
    info = {x["number"]: dipendenze(x.get("body") or "") for x in issues}
    done = [n for n in info if n in closed]
    if not done:
        return []
    path, n = [], max(done, key=lambda k: closed[k])
    while n is not None:
        same, other = info.get(n, ([], []))
        deps = [(closed[d], f"#{d}", d) for d in same if d in closed]
        deps += [(ss_closed[d], f"solid-space#{d}", None) for r, d in other
                 if r.lower() == SS.lower() and ss_closed.get(d)]
        ready = max((c for c, _, _ in deps), default=None)
        path.append({"issue": n, "ready": ready, "start": started.get(n), "closed": closed[n],
                     "after": max(deps)[1] if deps else None})
        nxt = max(deps)[2] if deps else None
        n = nxt if nxt in info and nxt in closed else None
    return list(reversed(path))


def letture_quota(comments: list[dict]) -> list[tuple[str, str, str]]:
    """(date, subscription, percentage) from the comments of the weekly issue."""
    out = []
    for c in comments:
        for name, value in USE.findall(c.get("body") or ""):
            sub = "Claude" if name.lower() == "claude" else "ChatGPT (Codex)"
            out.append((c["created_at"][:10], sub, value.replace(",", ".")))
    return out


def sintesi(spans: list[tuple[dt.datetime, dt.datetime]]) -> str:
    h = sorted((b - a).total_seconds() / 3600 for a, b in spans)
    if not h:
        return "nessuno"
    nights = sum(HOUR for a, b in spans for k in range(int((b - a) / STEP)) if night(a + k * STEP))
    return (f"{len(h)}; mediana {st.median(h):.1f} h, massimo {h[-1]:.1f} h, "
            f"totale {sum(h):.0f} h, di notte {nights:.0f} h")


def rapporto(start: dt.datetime, end: dt.datetime, events: list[dict], runs: list[dict],
             issues: list[dict], pulls: list[dict], ss_closed: dict[int, dt.datetime | None],
             quota: list[dict]) -> str:
    """The section «Perdite di tempo» of the measure, in Markdown."""
    events = sorted(events, key=lambda e: e["created_at"])
    closed = {x["number"]: ts(x["closed_at"]) for x in issues + pulls if x.get("closed_at")}
    chain_of = catene(pulls)
    inside = lambda iv: [(a, b) for n, a, b in iv if start <= a < end]  # noqa: E731
    dec = episodi([iv for iv in intervalli(events, "decisione", end, closed) if start <= iv[1] < end],
                  chain_of)
    stop = inside(intervalli(events, "ferma", end, closed))
    chat = inside(intervalli(events, "avvia-da-chat", end, closed))
    busy = [(a, b) for n, a, b in intervalli(events, "AA-Presa in carico", end, closed)]
    ready = [(a, b) for n, a, b in intervalli(events, "pronta", end, closed) if start <= a < end]
    moving_runs = [(ts(r["run_started_at"]), ts(r["updated_at"])) for r in runs
                   if r.get("run_started_at") and (r.get("name") == "Claude"
                                                   or (r.get("name") == "CI"
                                                       and r.get("event") == "pull_request"))
                   and r.get("conclusion") != "skipped"]
    started = avvio(events)
    state = Stato(issues, started, closed, ss_closed)

    on = lambda xs, t: any(a <= t < b for a, b in xs)  # noqa: E731
    parts: dict[str, list[int]] = defaultdict(lambda: [0, 0])
    idle: Counter = Counter()
    startable = 0
    t = start
    while t < end:
        moving = on(busy, t) or on(moving_runs, t)
        can, gemella = state.a(t)
        startable += can
        parts[part(t)][0] += 1
        parts[part(t)][1] += bool(moving)
        if not moving:
            why = [w for w, f in (("decisione aperta", on(dec, t)), ("PR pronta da unire", on(ready, t)),
                                  ("avvio dalla chat", on(chat, t)), ("attesa della gemella", gemella),
                                  ("pacchetto avviabile non partito", can)) if f]
            idle[" + ".join(why) or ("ferma" if on(stop, t) else "niente in attesa")] += 1
        t += STEP

    merges = [p for p in pulls if p.get("merged_at") and start <= ts(p["merged_at"]) < end]
    labelled = {e["number"] for e in events if e["event"] == "labeled" and e.get("label") == "AAA-UNISCI"}
    total = sum(v[0] for v in parts.values()) or 1
    lines = ["## Perdite di tempo", "",
             f"Periodo {start:%d/%m %H:%M} – {end:%d/%m %H:%M} UTC (scripts/perdite_tempo.py; #1197).", "",
             f"- **Qualcosa in moto** (agente, CI o sessione Claude): "
             f"{100 * sum(v[1] for v in parts.values()) / total:.0f}% di {total * HOUR:.0f} h"]
    lines += [f"  - {p}: {100 * m / n:.0f}% di {n * HOUR:.0f} h" for p, (n, m) in sorted(parts.items())]
    lines += [f"- **Ore ferme**: {sum(idle.values()) * HOUR:.0f} h, che cosa era in attesa:"]
    lines += [f"  - {k}: {v * HOUR:.0f} h" for k, v in idle.most_common()]
    lines += ["", "**Le tre misure** (DECISIONI.md, 2026-12-12):", "",
              f"1. ore con un pacchetto avviabile non partito: {startable * HOUR:.0f} h;"]
    path = percorso_critico(issues, started, closed, ss_closed)
    waits = [(s["start"] - s["ready"]).total_seconds() / 3600 for s in path
             if s["start"] and s["ready"] and s["start"] > s["ready"]]
    lines += [f"2. percorso critico: {len(path)} issue, {sum(waits):.0f} h fra «pronta a partire» e "
              f"«partita»; i passi:"]
    for s in path:
        wait = ((s["start"] - s["ready"]).total_seconds() / 3600
                if s["start"] and s["ready"] and s["start"] > s["ready"] else 0)
        lines.append(f"   - #{s['issue']}" + (f", dopo {s['after']}" if s["after"] else "")
                     + f": attesa {wait:.1f} h, chiusa il {s['closed']:%d/%m %H:%M}")
    lines += [f"3. interventi del responsabile: merge {len(merges)} "
              f"({sum(p['number'] in labelled for p in merges)} con `AAA-UNISCI`), "
              f"decisioni {len(dec)} ({sintesi(dec)}), avvii dalla chat {len(chat)}, "
              f"`ferma` {len(stop)}.", ""]
    readings = letture_quota(quota)
    lines += ["**Uso degli abbonamenti** (#1204): " + ("; ".join(f"{d} {s} {v}%" for d, s, v in readings)
                                                      if readings else "nessuna lettura") + "."]
    return "\n".join(lines) + "\n"
