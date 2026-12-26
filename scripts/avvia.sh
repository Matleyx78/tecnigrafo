#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Tecnigrafo authors
#
# Start (or resume) the work on an issue of the chain, writing the mention as
# the owner (docs/agenti/catena.md, "Dopo il merge"; docs/adr/0053). The agent
# is the one of the issue's "agente:" label; for Claude the effort is the one
# of the "**Impegno:**" line of the issue (medio when missing).
#
#     scripts/avvia.sh <issue> [reason]
#
# The issue is not started, and the script says why, when it is closed, when
# an agent holds it (AA-Presa in carico) or when an issue of its
# "**Dipende da:**" or "**Riferimenti:**" lines is still open (also in another
# repository, written owner/repo#N). After a package of solid-space closed by
# a merge, the issue waits for its line "**Sottomodulo di solid-space:**"
# (scripts/sottomodulo.py; docs/DECISIONI.md, 2026-12-12; #1197, pista 10).
#
# With DRY_RUN=1 it only prints the comment it would write.
#
# With the repository variable MOTORE_CATENA on "locale" the checks are the
# same, but the start goes to the machine of the chain (scripts/macchina.py;
# docs/adr/0063) and no mention is written: an execution, or a resumption when
# the issue has `decisione`. An issue with `ferma` is not started. RIAVVIO=1
# asks for a new attempt of a job already done; DOPO_PR=<n> says which merged
# pull request had the line "Avvia dopo il merge". In an agent started by the
# machine (CATENA_LAVORO=1) the script does nothing.
#
# Token: GH_TOKEN_UTENTE if set (the RELAY_PAT secret), otherwise GH_TOKEN,
# otherwise the one of `gh auth login` (the owner in a terminal).
# The agents answer only to the owner, so the comment must use the owner's
# token; the reads use the same one.
set -euo pipefail

repo="${GITHUB_REPOSITORY:-Matleyx78/tecnigrafo}"
issue="${1:-}" reason="${2:-}"
case "$issue" in ''|*[!0-9]*) echo "usage: $0 <issue> [reason]" >&2; exit 2 ;; esac

if [ "${CATENA_LAVORO:-}" = 1 ]; then
  echo "started by the machine of the chain, which makes the starts: nothing to do" >&2
  exit 0
fi

token="${GH_TOKEN_UTENTE:-${GH_TOKEN:-$(gh auth token 2>/dev/null || true)}}"
[ -n "$token" ] || { echo "no token: set GH_TOKEN_UTENTE or GH_TOKEN, or run gh auth login" >&2; exit 1; }
export GH_TOKEN="$token"

data="$(gh api "repos/$repo/issues/$issue")"
state="$(jq -r '.state' <<<"$data")"
labels="$(jq -r '.labels[].name' <<<"$data")"
body="$(jq -r '.body // ""' <<<"$data")"

if [ "$state" != open ]; then
  echo "issue #$issue is $state: not started"
  exit 0
fi
if grep -Fxq "AA-Presa in carico" <<<"$labels"; then
  echo "issue #$issue is held by an agent (AA-Presa in carico): not started"
  exit 0
fi

agent="$(grep -m1 '^agente:' <<<"$labels" | sed 's/^agente://' || true)"

# Dependencies: every #N or owner/repo#N of the two lines must be closed.
waiting=()
deps="$(grep -E '^\*\*(Dipende da|Riferimenti):\*\*' <<<"$body" \
  | grep -oE '([A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+)?#[0-9]+' || true)"
for ref in $deps; do
  dep_repo="${ref%%#*}"
  dep_repo="${dep_repo:-$repo}"
  dep_state="$(gh api "repos/$dep_repo/issues/${ref##*#}" --jq '.state' 2>/dev/null || echo unknown)"
  if [ "$dep_state" != closed ]; then
    waiting+=("$ref ($dep_state)")
  elif [ "${dep_repo##*/}" = solid-space ] && [ "${repo##*/}" != solid-space ]; then
    # A package of solid-space, closed by a merge: the package here needs its
    # submodule line first (.github/workflows/sottomodulo.yml).
    merge="$(python3 "$(dirname "$0")/sottomodulo.py" "$dep_repo" "${ref##*#}" || echo unknown)"
    if [ -n "$merge" ] && ! grep -q '^\*\*Sottomodulo di solid-space:\*\*' <<<"$body"; then
      waiting+=("$ref (closed by ${merge:0:7}, but the line «Sottomodulo di solid-space» is missing)")
    fi
  fi
done
if [ ${#waiting[@]} -gt 0 ]; then
  echo "issue #$issue waits for: ${waiting[*]}: not started"
  exit 0
fi

case "$agent" in
  claude)
    effort="$(grep -m1 -oE '\*\*Impegno:\*\*[[:space:]]*(basso|medio|alto|molto alto|massimo)' <<<"$body" \
      | sed -E 's/.*\*\*[[:space:]]*//' || true)"
    prefix="@claude [modello: opus] [impegno: ${effort:-medio}]" ;;
  codex)
    prefix="@codex Prima di tutto esegui git fetch origin." ;;
  *)
    echo "issue #$issue has no agente:claude or agente:codex label" >&2
    exit 1 ;;
esac

if [ "$(GITHUB_REPOSITORY="$repo" python3 "$(dirname "$0")/macchina.py" motore)" = locale ]; then
  if grep -Fxq ferma <<<"$labels"; then
    echo "issue #$issue is stopped (ferma): not started. Write /riavvia in the issue," \
      "or remove the label and run this command again"
    exit 0
  fi
  role=esecuzione options='{}'
  if grep -Fxq decisione <<<"$labels"; then
    # A resumption has no number of its own: the id keeps two of them apart.
    role=ripresa
    options="$(jq -nc --arg id "$issue-ripresa-${DOPO_PR:+dopo-}${DOPO_PR:-$(date -u +%s)}" '{id: $id}')"
  elif [ -n "${DOPO_PR:-}" ]; then
    # A package that stopped for a correction of the specs starts again, once
    # for each merged pull request.
    options="$(jq -nc --argjson pr "$DOPO_PR" '{dopo: $pr}')"
  fi
  if [ "${RIAVVIO:-}" = 1 ]; then
    options="$(jq -c '. + {riavvio: 1}' <<<"$options")"
  fi
  export GITHUB_REPOSITORY="$repo"
  exec python3 "$(dirname "$0")/macchina.py" lavoro "$issue" - "$role" 0 "$agent" "$reason" "$options"
fi

text="$prefix Leggi AGENTS.md e seguilo alla lettera. ${reason:+$reason }Realizza questa issue, o riprendila da dove si era fermata, come dice docs/agenti/catena.md. Il lavoro esiste solo su GitHub: pubblica il ramo con git push e apri tu la pull request con gh pr create."
if [ "${DRY_RUN:-0}" = 1 ]; then
  echo "issue #$issue, would write: $text"
  exit 0
fi

# The label decisione stays: the agent removes it when it takes the issue in
# charge (docs/agenti/catena.md, "Ripresa dopo una decisione"), so a start
# that fails or is never picked up leaves the issue marked.
gh api "repos/$repo/issues/$issue/comments" -f body="$text" --jq '.html_url'
