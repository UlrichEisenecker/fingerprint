#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.
#
# Reproduce the Linux CI's GCC/libstdc++ test run on a machine that cannot LINK Catch2 with
# libstdc++ objects (macOS + Homebrew: Catch2 is built against libc++, so `make test CXX=g++`
# fails at link time there — a fact the Makefile's DoD already encodes by compiling, not
# linking, the test objects with the second toolchain).
#
#   ./scripts/gcc-mirror-test.sh            # g++-16 if present, else g++
#   ./scripts/gcc-mirror-test.sh g++-15     # a specific compiler
#
# How it works — the "mirror" experiment, validated 2026-12-21 by reproducing the T091 CI
# failure deterministically:
#   1. Build ALL product binaries (fp, fdf-dupes, fdf-shared, fdf-diff) with the GCC
#      toolchain and stash them in a temporary directory.
#   2. Rebuild everything else with the default compiler (clang++ here) — `make clean`
#      between the two builds is NOT optional: make does not track $(CXX), and mixing
#      objects from two standard libraries produces std::__1 link errors that look like
#      Catch2 breakage but are not.
#   3. Run the (clang-built) test binaries against the (GCC-built) products via the
#      FINGERPRINT_BIN / FDF_*_BIN overrides the fixtures already provide.
# The test binaries themselves run under the local standard library; what is under test is
# the GCC-built product code, which is where the CI's behaviour differences live (the CLI
# matrix drives `fp` as a subprocess; the guards compare paths inside the product).
#
# Exit status: 0 only if both suites pass. Known limitation: defects INSIDE the test
# binaries' own process (unit-level differences of the standard library as seen by test
# code) are not exercised — those only appear in a true Linux CI run.

set -euo pipefail

GCC="${1:-}"
if [ -z "$GCC" ]; then
  if command -v g++-16 >/dev/null 2>&1; then
    GCC=g++-16
  elif command -v g++ >/dev/null 2>&1; then
    GCC=g++
  else
    echo "gcc-mirror-test: no GCC found (tried g++-16, g++); pass one as \$1" >&2
    exit 64
  fi
fi

command -v make >/dev/null 2>&1 || { echo "gcc-mirror-test: make not found" >&2; exit 69; }

JOBS="$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)"

STASH="$(mktemp -d "${TMPDIR:-/tmp}/fp-gcc-mirror.XXXXXX")"
trap 'rm -rf "$STASH"' EXIT

cd "$(dirname "$0")/.."

echo "== mirror: building products with $GCC =="
make clean >/dev/null
make -j"$JOBS" CXX="$GCC" all >/dev/null
for binary in fp fdf-dupes fdf-shared fdf-diff; do
  cp "build/$binary" "$STASH/$binary"
done

echo "== mirror: rebuilding test binaries with the default compiler =="
# The point of the clean: see the header note. Skipping it mixes object libraries.
make clean >/dev/null
make -j"$JOBS" all build/fp_tests build/fdf_tests >/dev/null

echo "== mirror: running fp_tests against the $GCC-built fp =="
FINGERPRINT_BIN="$STASH/fp" ./build/fp_tests

echo "== mirror: running fdf_tests against the $GCC-built suite tools =="
FDF_DUPES_BIN="$STASH/fdf-dupes" \
  FDF_SHARED_BIN="$STASH/fdf-shared" \
  FDF_DIFF_BIN="$STASH/fdf-diff" \
  ./build/fdf_tests

echo "== mirror: both suites passed against $GCC-built products =="