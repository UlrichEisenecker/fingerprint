#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.
#
# Install or verify the dependencies of `fingerprint`.
#
#   ./scripts/setup-dev.sh install [-y]   # install what is missing (idempotent)
#   ./scripts/setup-dev.sh check          # only report what is present / missing
#
# Supports macOS (Homebrew) and Debian/Ubuntu (apt). GitHub Actions calls this same
# script, so the dependency list exists in exactly one place.
#
# CONSENT GATE: `install` changes machine state outside this repository (package manager),
# so it refuses to run without -y / --yes. A human operator can pass that flag freely; an AI
# agent must first obtain the user's explicit permission (see AGENTS.md, "Hard constraints").
# CI runners are ephemeral and therefore pre-approve it with -y. Exit code 77 = consent needed.

set -euo pipefail

ASSUME_YES="${FINGERPRINT_SETUP_ASSUME_YES:-0}"
MODE=""
for argument in "$@"; do
  case "$argument" in
    -y | --yes) ASSUME_YES=1 ;;
    install | check) MODE="$argument" ;;
    *)
      echo "usage: $0 [install|check] [-y]" >&2
      exit 64
      ;;
  esac
done
MODE="${MODE:-install}"

if [ "$MODE" = install ] && [ "$ASSUME_YES" != 1 ]; then
  cat >&2 <<'CONSENT'
This installs system packages (Homebrew formulae or apt packages), which changes state outside
this repository.

  - Human operator: re-run with -y (or --yes) to proceed.
  - AI agent: do NOT add the flag on your own initiative. Ask the user for explicit permission,
    and only re-run with -y after they agree.
CONSENT
  exit 77
fi

SUDO=""
if [ "$(id -u)" -ne 0 ] && command -v sudo >/dev/null 2>&1; then
  SUDO="sudo"
fi

failures=0
note_missing() {
  echo "  MISSING: $*" >&2
  failures=$((failures + 1))
}

install_macos() {
  if ! command -v brew >/dev/null 2>&1; then
    echo "Homebrew is required on macOS: https://brew.sh" >&2
    exit 1
  fi
  # openssl and catch2 are keg-only; pkg-config still finds their .pc files under
  # $(brew --prefix)/{lib,share}/pkgconfig.
  brew install openssl catch2 pkg-config doxygen
}

install_linux() {
  $SUDO apt-get update -qq
  # `catch2` and `libcatch2-dev` are the same upstream project split differently across
  # releases, so install whichever the release provides.
  for pkg in libssl-dev pkg-config doxygen catch2 libcatch2-dev; do
    if ! $SUDO apt-get install -y --no-install-recommends "$pkg"; then
      echo "  skipping '$pkg' (not available on this release)"
    fi
  done
}

check_dependencies() {
  local cxx="${CXX:-c++}"

  if command -v make >/dev/null 2>&1; then
    echo "  make     $(make --version | head -1)"
  else
    note_missing "make"
  fi

  command -v "$cxx" >/dev/null 2>&1 || note_missing "compiler '$cxx'"

  if command -v pkg-config >/dev/null 2>&1; then
    echo "  pkgconf  $(pkg-config --version)"
  else
    note_missing "pkg-config"
  fi

  if pkg-config --exists openssl; then
    echo "  openssl  $(pkg-config --modversion openssl)"
  else
    note_missing "OpenSSL development files (pkg-config name: openssl)"
  fi

  # Catch2 v3: either pkg-config metadata or the headers on the default include path.
  if pkg-config --exists catch2-with-main; then
    echo "  catch2   $(pkg-config --modversion catch2-with-main) (via pkg-config)"
  elif [ -f /usr/include/catch2/catch_test_macros.hpp ] ||
    [ -f "$(brew --prefix 2>/dev/null || echo /opt/homebrew)/include/catch2/catch_test_macros.hpp" ]; then
    echo "  catch2   headers found on the default include path (Makefile fallback)"
  else
    note_missing "Catch2 v3 (needs catch2/catch_test_macros.hpp and libCatch2Main)"
  fi

  if command -v doxygen >/dev/null 2>&1; then
    echo "  doxygen  $(doxygen --version)"
  else
    note_missing "doxygen (only needed for 'make docs')"
  fi

  # Prove the compiler really is in C++23 mode: this mirrors the project-wide language
  # gate in include/fingerprint/errors.hpp.
  local probe
  probe="$(mktemp -d)/cxx23.cpp"
  cat >"$probe" <<'CPP'
#include <cstdio>
int main() { std::printf("%ld\n", static_cast<long>(__cplusplus)); }
CPP
  if "$cxx" -std=c++23 "$probe" -o "${probe}.bin" 2>/dev/null; then
    echo "  $cxx     reports __cplusplus=$("${probe}.bin") for -std=c++23"
  else
    note_missing "'$cxx' cannot compile -std=c++23 (needs Apple clang 16+, LLVM clang 18+ or GCC 13+)"
  fi

  if command -v git >/dev/null 2>&1; then
    echo "  git      $(git --version | cut -d' ' -f3)"
  else
    note_missing "git"
  fi
}

case "$(uname -s)" in
  Darwin) [ "$MODE" = install ] && install_macos ;;
  Linux)
    if [ "$MODE" = install ]; then
      if command -v apt-get >/dev/null 2>&1; then
        install_linux
      else
        echo "This script only automates apt-based distributions; install libssl-dev," >&2
        echo "Catch2 v3, pkg-config and doxygen with your package manager." >&2
        exit 1
      fi
    fi
    ;;
  *)
    echo "Unsupported platform: $(uname -s)" >&2
    exit 1
    ;;
esac

echo "== dependency check =="
check_dependencies

if [ "$failures" -ne 0 ]; then
  echo "$failures required dependency/dependencies missing." >&2
  exit 1
fi
echo "all dependencies present"
