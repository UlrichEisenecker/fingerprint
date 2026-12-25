#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.
#
# Given a matrix row id (e.g. T091), print everything needed to work on it: the row as
# specified in docs/TEST-MATRIX.md, the row as encoded in tests/test_cli_matrix.cpp, the
# Catch2 test case that runs it, and the exact commands to reproduce a failure — against
# the local build or against a GCC-built product (see gcc-mirror-test.sh).
#
#   ./scripts/matrix-row.sh T091
#   ./scripts/matrix-row.sh T091 --gcc    # add the mirror-reproduction commands
#
# The documents are the source: this script greps them at run time and never restates a
# row (docs/TOOLS.md rule 2, no second source of truth). Rows live in exactly two files;
# if an id is found in neither, that itself is the finding (the table and its proof were
# written against each other — see the test file's header).

set -euo pipefail

ROW=""
WITH_GCC=0
for argument in "$@"; do
  case "$argument" in
    --gcc) WITH_GCC=1 ;;
    -h | --help)
      sed -n '3,17p' "$0" | sed 's/^# \{0,1\}//'
      exit 0
      ;;
    T[0-9][0-9][0-9]) ROW="$argument" ;;
    *)
      echo "matrix-row: expected a row id like T091 (got '$argument')" >&2
      exit 64
      ;;
  esac
done
if [ -z "$ROW" ]; then
  echo "usage: $0 T<number> [--gcc]" >&2
  exit 64
fi

cd "$(dirname "$0")/.."
TABLE="docs/TEST-MATRIX.md"
TESTS="tests/test_cli_matrix.cpp"

echo "== specification ($TABLE) =="
grep -n "| $ROW " "$TABLE" || echo "(no row with this id — check the table)"

echo
echo "== executable proof ($TESTS) =="
grep -n "\"$ROW\"" "$TESTS" || echo "(no row with this id in the test file)"

echo
echo "== Catch2 test case that runs it =="
# The section letter comes from the make_row call in the test file — which may span two
# lines, so the letter is taken from the line ABOVE the id, not the id's own line; the
# case title from the run_section('X') call inside a TEST_CASE block. Both are read,
# never assumed. The || true guards matter: with `set -e`, a grep that finds nothing
# must not kill the script before the explanation is printed.
SECTION="$(
  { grep -B1 "\"$ROW\"" "$TESTS" || true; } |
    grep -o "'[A-Z]'" | head -1 | tr -d "'" || true
)"
if [ -z "$SECTION" ]; then
  echo "(could not determine the section from the test file — is the id in it at all?)"
else
  # index(), not a dynamic regex, and the single quote arrives via -v q — escaping one
  # through shell AND awk at once is a nesting trap this script already burned two
  # attempts on; both workarounds remove the trap instead of dancing around it.
  TITLE="$(
    awk -v want="$SECTION" -v q="'" '
      /^TEST_CASE\(/ { title = $0; sub(/^TEST_CASE\("/, "", title); sub(/"\).*/, "", title) }
      index($0, "run_section(" q want q ");") { print title; found = 1; exit }
      END { if (!found) print "(no run_section mapping found for section " want ")" }
    ' "$TESTS"
  )"
  echo "  case:     $TITLE"
  echo "  run it:   ./build/fp_tests \"$TITLE\""
  echo "  only row: the case runs its whole section; the row's INFO names it in a failure"
fi

if [ "$WITH_GCC" -eq 1 ]; then
  echo
  echo "== reproducing against a GCC-built product =="
  echo "  ./scripts/gcc-mirror-test.sh        # full mirror run"
  echo "  # or, if a GCC-built fp is already stashed somewhere:"
  echo "  FINGERPRINT_BIN=/path/to/gcc/fp ./build/fp_tests \"$TITLE\""
fi