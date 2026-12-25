#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.
#
# Report the CI status of a commit WITHOUT a GitHub token — the repository deliberately
# publishes nothing that needs one (docs/CI_AND_PAGES.md), and the check-runs API of a
# PUBLIC repository answers unauthenticated requests. Since 57390c5 the "Unit tests" step
# lifts failing assertions into public ::error:: annotations, so a red job can finally be
# READ, not just counted: this script prints every annotation of every failing check run.
#
#   ./scripts/ci-status.sh              # status of HEAD, from the origin remote's repo
#   ./scripts/ci-status.sh <sha-or-ref> # status of another commit
#
# The repository is derived from `git remote get-url origin` — never hard-coded (a second
# source of truth that would outlive a rename).
#
# Exit status: 0 when no check run has failed (including still-running: read the listing),
# 1 when at least one failed, 69 when the API cannot be reached, python3 is missing, or
# the repo is private (an unauthenticated 404 is indistinguishable from "no such repo" —
# reported, not guessed at).
#
# DEPENDENCY: python3, for JSON parsing only. Deliberate, owner-visible decision
# (2026-12-22, after the Win-side agent reported the script dying on a machine without
# Python): a curl+grep fallback would parse JSON by pattern and break silently on the
# first shape change — the wrong-assumption laundering docs/TOOLS.md rule 1 exists to
# prevent. This script therefore checks for python3 up front and fails with a clear
# message instead of letting a stub or a parse error masquerade as a CI result.

set -euo pipefail

REF="${1:-$(git rev-parse HEAD)}"

if ! command -v python3 >/dev/null 2>&1; then
  echo "ci-status: python3 is required for JSON parsing and was not found" >&2
  echo "           (docs/TOOLS.md records why there is no grep fallback)" >&2
  exit 69
fi

cd "$(dirname "$0")/.."
URL="$(git remote get-url origin 2>/dev/null || true)"
case "$URL" in
  git@github.com:*.git) REPO="${URL#git@github.com:}"; REPO="${REPO%.git}" ;;
  https://github.com/*.git) REPO="${URL#https://github.com/}"; REPO="${REPO%.git}" ;;
  https://github.com/*) REPO="${URL#https://github.com/}" ;;
  *)
    echo "ci-status: cannot derive the repository from origin URL '$URL'" >&2
    exit 69
    ;;
esac

API="https://api.github.com/repos/$REPO/commits/$REF/check-runs"
BODY="$(curl -sS -f -H "Accept: application/vnd.github+json" "$API" 2>/dev/null || true)"
if [ -z "$BODY" ]; then
  echo "ci-status: no answer from the API for $REPO at $REF — is the commit pushed," >&2
  echo "           and is the repository public? (unauthenticated 404 is ambiguous)" >&2
  exit 69
fi

# The JSON travels in the environment, not through the pipe: the python program itself
# comes from the here-document on stdin, and a redirection would silently win over a pipe
# (shellcheck SC2259 caught exactly that in the first draft).
BODY_JSON="$BODY" python3 - "$REPO" <<'PY'
import json
import os
import sys
import urllib.request

repo = sys.argv[1]
data = json.loads(os.environ["BODY_JSON"])
runs = data.get("check_runs", [])
if not runs:
    print("ci-status: no check runs reported for this commit yet")
    sys.exit(0)

failed = []
for run in runs:
    conclusion = run.get("conclusion") or run.get("status")
    print(f"{run['name']}: {run.get('status')} / {conclusion}")
    if run.get("status") == "completed" and conclusion != "success":
        failed.append(run)

if not failed:
    sys.exit(0)

print()
print("ci-status: FAILURES — annotations (public since 57390c5's unit-test step):")
base = f"https://api.github.com/repos/{repo}/check-runs"
for run in failed:
    request = urllib.request.Request(
        f"{base}/{run['id']}/annotations",
        headers={"Accept": "application/vnd.github+json"},
    )
    try:
        with urllib.request.urlopen(request) as response:
            annotations = json.load(response)
    except Exception as error:  # noqa: BLE001 — report, never crash the listing
        print(f"  ({run['name']}: could not fetch annotations: {error})")
        continue
    for note in annotations:
        path = note.get("path") or "?"
        line = note.get("start_line") or ""
        message = (note.get("message") or "").strip()
        print(f"  [{run['name']}] {path}:{line} {message}")
sys.exit(1)
PY