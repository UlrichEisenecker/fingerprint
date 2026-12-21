#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.
#
# Print the MODEL component of the commit trailer (AGENTS.md, hard constraint 4) by reading
# the Bionic session store at RUN TIME — the identifier must never be carried over from an
# earlier commit, session or document, so this script is the only honest way to get it.
#
#   ./scripts/model-id.sh              # MODEL + age + the trailer reminder
#   ./scripts/model-id.sh --trailer high   # full trailer line, level given by the owner
#
# What it does and does not know (the rules are the owner's, 2026-12-20 amendments):
#   - MODEL comes from the newest row of ~/.lmstudio/apps/bionic/projects/*/.internal/
#     ng-sessions.sqlite; a long hexadecimal hash component is stripped (owner ruling: it
#     identifies nothing a reader can use).
#   - The row's timestamp vouches for the row being THIS session; if it is older than
#     FINGERPRINT_MODEL_MAX_AGE seconds (default 300) the script says so loudly — the
#     owner must confirm in Bionic's interface which model the session runs.
#   - LEVEL never comes from the store (measured untrustworthy: reported "low" for a
#     session the interface shows as "high"). It comes from what Bionic's interface
#     displays, i.e. from the owner — so --trailer takes it as an argument and refuses to
#     invent one. Without the flag the script prints the reminder instead.

set -euo pipefail

LEVEL=""
SHOW_TRAILER=0
while [ "$#" -gt 0 ]; do
  case "$1" in
    --trailer)
      SHOW_TRAILER=1
      shift
      LEVEL="${1:-}"
      [ -n "$LEVEL" ] || { echo "model-id: --trailer needs the level the Bionic interface shows" >&2; exit 64; }
      shift
      ;;
    -h | --help)
      sed -n '3,25p' "$0" | sed 's/^# \{0,1\}//'
      exit 0
      ;;
    *)
      echo "model-id: unknown argument '$1'" >&2
      exit 64
      ;;
  esac
done

MAX_AGE="${FINGERPRINT_MODEL_MAX_AGE:-300}"

BEST_TS=0
BEST_MODEL=""
for db in "$HOME"/.lmstudio/apps/bionic/projects/*/.internal/ng-sessions.sqlite; do
  [ -f "$db" ] || continue
  row="$(sqlite3 "file:$db?mode=ro" \
    "SELECT updated_timestamp || '|' || json_extract(session_json, '$.modelSpecifier.indexedModelIdentifier')
     FROM sessions ORDER BY updated_timestamp DESC LIMIT 1;" 2>/dev/null || true)"
  [ -n "$row" ] || continue
  ts="${row%%|*}"
  model="${row#*|}"
  if [ "$ts" -gt "$BEST_TS" ] 2>/dev/null; then
    BEST_TS="$ts"
    BEST_MODEL="$model"
  fi
done

if [ -z "$BEST_MODEL" ]; then
  echo "model-id: no session store found under ~/.lmstudio/apps/bionic/projects" >&2
  exit 69
fi

# Strip the store's spelling down to the readable identifier (owner ruling, 2026-12-20):
# drop a "local-lmstudio:" prefix and any long hexadecimal hash component after it.
model="$BEST_MODEL"
case "$model" in
  local-lmstudio:*)
    model="${model#local-lmstudio:}"
    # If the next component is a long hex hash, it is the redundant one.
    first="${model%%:*}"
    case "$first" in
      *[!0-9a-fA-F]*) ;;                        # not hexadecimal: keep it
      *) [ "${#first}" -ge 12 ] && model="${model#*:}" ;;
    esac
    ;;
esac

now="$(date +%s)"
age=$(( now - BEST_TS / 1000 ))
[ "$age" -lt 0 ] && age=0

echo "MODEL=$model"
echo "store row age: ${age}s"
if [ "$age" -gt "$MAX_AGE" ]; then
  echo "WARNING: the newest store row is older than ${MAX_AGE}s — it may belong to a"
  echo "         DIFFERENT session. Confirm the model in Bionic's interface before use."
fi

if [ "$SHOW_TRAILER" -eq 1 ]; then
  echo "Assisted-by: locally executed LLM ($model, reasoning=$LEVEL), orchestrated by Ulrich Eisenecker"
else
  echo "LEVEL is NOT printed: per the owner's ruling it comes from what Bionic's interface"
  echo "displays, never from the store. Re-run with: $0 --trailer <level-from-the-interface>"
fi