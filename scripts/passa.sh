#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Tecnigrafo authors
#
# Hand a pull request over to the other agent of the chain
# (docs/agenti/catena.md; docs/adr/0053). The mention is written as the owner,
# because the agents answer only to the owner: never write it by hand.
#
#     scripts/passa.sh <claude|codex> <pr> revisione <round>
#     scripts/passa.sh <claude|codex> <pr> correzioni <round>
#     scripts/passa.sh <claude|codex> <pr> analisi
#     scripts/passa.sh <claude|codex> <pr or issue> smistamento
#
# "revisione" is refused (exit 4) while the CI of the last commit of the pull
# request is not finished and green: a review of a commit whose CI then turns
# red is a round wasted (#1143; docs/DECISIONI.md, 2026-12-12). Wait with
# scripts/ci-attendi.sh, then hand over again.
#
# "smistamento" hands the [decisione] points of the last report to the other
# agent, who checks them against the existing rules before they reach the
# owner (docs/agenti/catena.md, "Smistamento"). It also takes an issue
# number, for a stop without a pull request (an executor on a gap of the
# spec, a review of the interfaces).
#
# Token: GH_TOKEN_UTENTE if set (Claude in GitHub Actions, the RELAY_PAT
# secret), otherwise GH_TOKEN (Codex, whose token already belongs to the
# owner), otherwise the one of `gh auth login` (the owner in a terminal).
#
# On a pull request, any review-like request to Codex starts its built-in code
# review instead of a task. Review and analysis requests for Codex therefore go
# to an issue: the one the pull request closes or, for a pull request that
# closes none (a correction of the specs, of references), the one of its line
# "Avvia dopo il merge: #N" (scripts/catena.py).
set -euo pipefail

repo="${GITHUB_REPOSITORY:-Matleyx78/tecnigrafo}"

usage() {
  echo "usage: $0 <claude|codex> <pr> <revisione|correzioni|analisi|smistamento> [round]" >&2
  exit 2
}

[ $# -ge 3 ] || usage
agent="$1" pr="$2" kind="$3" round="${4:-}"
case "$pr" in ''|*[!0-9]*) usage ;; esac

case "$agent" in
  claude) prefix="@claude [modello: opus] [impegno: alto]" ;;
  codex) prefix="@codex Prima di tutto esegui git fetch origin." ;;
  *) usage ;;
esac

case "$kind" in
  revisione|correzioni)
    case "$round" in ''|*[!0-9]*) usage ;; esac ;;
  analisi|smistamento) ;;
  *) usage ;;
esac

case "$kind" in
  revisione)
    task="Rivedi questa pull request come dice docs/agenti/catena.md in \"Revisione (revisore)\" (giro $round)." ;;
  correzioni)
    task="Correggi le segnalazioni [bloccante] del giro di revisione $round (e della ripresa dopo la decisione, se c'è) come dice docs/agenti/catena.md in \"Correzioni (esecutore)\", e pubblica i commit con git push sullo stesso ramo." ;;
  analisi)
    task="La CI di questa pull request non passa dopo tre tentativi: analizzala come dice docs/agenti/catena.md in \"Analisi di una CI rossa (revisore)\"." ;;
  smistamento)
    task="Smista le segnalazioni [decisione] che l'ultimo verbale o commento di arresto ha scritto per questa pull request, come dice docs/agenti/catena.md in \"Smistamento\": quelle che una regola esistente decide diventano [bloccante], solo le altre vanno al responsabile." ;;
esac

token="${GH_TOKEN_UTENTE:-${GH_TOKEN:-$(gh auth token 2>/dev/null || true)}}"
if [ -z "$token" ]; then
  echo "no token: set GH_TOKEN_UTENTE or GH_TOKEN, or run gh auth login" >&2
  exit 1
fi

if [ "$kind" = revisione ]; then
  if ! missing="$(GH_TOKEN="$token" GITHUB_REPOSITORY="$repo" \
      python3 "$(dirname "$0")/unisci.py" --controlli "$pr")"; then
    echo "pull request #$pr: the CI of the last commit is not finished and green" \
      "(${missing:-unknown}): not handed over. Wait with scripts/ci-attendi.sh $pr," \
      "then run this command again." >&2
    exit 4
  fi
fi

target="$pr"
if [ "$kind" = smistamento ] && ! GH_TOKEN="$token" gh api "repos/$repo/pulls/$pr" --jq .number > /dev/null 2>&1; then
  # A stop without a pull request: the issue itself.
  task="${task//questa pull request/questa issue}"
elif [ "$agent" = codex ] && [ "$kind" != correzioni ]; then
  target="$(GH_TOKEN="$token" gh api "repos/$repo/pulls/$pr" --jq '.body // ""' \
    | python3 "$(dirname "$0")/catena.py" collegata)"
  if [ -z "$target" ]; then
    echo "pull request #$pr names no issue (Closes #N or Avvia dopo il merge: #N):" \
      "cannot hand it to Codex" >&2
    exit 1
  fi
  if [ "$kind" = smistamento ]; then
    task="Lavora sulla pull request #$pr, non su questa issue. $task"
  else
    task="Sei il revisore della pull request #$pr: lavora sulla pull request #$pr, non su questa issue. $task"
  fi
  task="${task//questa pull request/la pull request #$pr}"
fi

text="$prefix Leggi AGENTS.md e seguilo alla lettera. $task"
GH_TOKEN="$token" gh api "repos/$repo/issues/$target/comments" -f body="$text" --jq '.html_url'
