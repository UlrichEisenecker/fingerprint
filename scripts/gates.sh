#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.
#
# Run the repository's Definition of Done (AGENTS.md) as one command: `make gates` or
# directly. Every gate runs in the documented order, including the two traps the sequence
# exists to avoid:
#
#   - `make clean` BETWEEN toolchains. make does not track $(CXX); objects from a clang
#     build relinked with g++ (or vice versa) produce std::__1 link errors that look like
#     Catch2 breakage but are not. Hit repeatedly during 2026-12-21 while diagnosing the
#     T091 CI failure.
#   - The libstdc++ gate COMPILES the test objects but does not LINK the test binaries:
#     on macOS the Homebrew Catch2 is libc++-built and cannot link against libstdc++
#     objects. Compiling every TU is what catches header-visibility defects (D11).
#
# To actually RUN the suites against GCC-built products — the experiment that reproduces
# the Linux CI's behaviour locally — use scripts/gcc-mirror-test.sh; this script is the
# gate sequence, not a behaviour mirror.
#
#   ./scripts/gates.sh                 # full DoD (needs clang++ and g++-16/g++)
#   FINGERPRINT_GATES_GXX=g++-15 ./scripts/gates.sh
#
# Environment overrides: FINGERPRINT_GATES_CXX (default clang++), FINGERPRINT_GATES_GXX
# (default: g++-16, else g++). Exit non-zero at the first failing gate.

set -euo pipefail

CXX_LOCAL="${FINGERPRINT_GATES_CXX:-clang++}"
GXX="${FINGERPRINT_GATES_GXX:-}"
if [ -z "$GXX" ]; then
  if command -v g++-16 >/dev/null 2>&1; then GXX=g++-16; else GXX=g++; fi
fi
JOBS="$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)"

cd "$(dirname "$0")/.."

TMP="$(mktemp -d "${TMPDIR:-/tmp}/fp-gates.XXXXXX")"
trap 'rm -rf "$TMP"' EXIT

step() { echo; echo "== gates: $1 =="; }

step "1/6  $CXX_LOCAL -Werror build + unit tests"
make clean >/dev/null
make -j"$JOBS" CXX="$CXX_LOCAL" EXTRA_CXXFLAGS=-Werror all test >/dev/null
echo "   ok"

step "2/6  $GXX -Werror compile of everything, including the test objects"
make clean >/dev/null
# The object list is expanded HERE, by the shell, before make ever runs: zsh aborts a
# command whose glob matches nothing, and on a clean tree build/tests/*.o matches
# nothing — that mistake cost a silently-skipped gate on 2026-12-21. find, not ls (SC2012);
# the unquoted expansion is the POINT — make needs one argument per object.
TEST_OBJS="$(find tests -name '*.cpp' | sed 's|^tests/|build/tests/|; s|\.cpp$|.o|' | sort)"
# shellcheck disable=SC2086  # word splitting is intended: one make prerequisite per object
make -j"$JOBS" CXX="$GXX" EXTRA_CXXFLAGS=-Werror all $TEST_OBJS >/dev/null
echo "   ok"

step "3/6  docs (Doxygen, warnings are errors; stderr must be empty)"
make docs >"$TMP/docs.out" 2>"$TMP/docs.err"
if [ -s "$TMP/docs.err" ]; then
  echo "   FAIL: doxygen wrote to stderr:" >&2
  cat "$TMP/docs.err" >&2
  exit 1
fi
echo "   ok"

step "4/6  format-check (clang-format, the version it prints in charge)"
make format-check >/dev/null
echo "   ok"

step "5/6  digest cross-check against the platform tool"
printf 'abc' > "$TMP/sample"
MINE="$(./build/fp "$TMP/sample")"
if command -v sha256sum >/dev/null 2>&1; then
  REF="$(sha256sum "$TMP/sample" | cut -d' ' -f1)"
elif command -v shasum >/dev/null 2>&1; then
  REF="$(shasum -a 256 "$TMP/sample" | cut -d' ' -f1)"
else
  echo "   skipped: neither sha256sum nor shasum found"
  REF=""
fi
if [ -n "$REF" ] && [ "$MINE" != "$REF" ]; then
  echo "   FAIL: fp=$MINE reference=$REF" >&2
  exit 1
fi
echo "   ok ($MINE)"

step "6/6  done"
echo "gates: all green (products under test: the $GXX build from step 2)"