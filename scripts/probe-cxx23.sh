#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.
#
# Probe a C++23 toolchain for the language and library features this project uses or
# plans to use, and print results that can be pasted into docs/CPP23-COMPATIBILITY.md.
#
#   ./scripts/probe-cxx23.sh                 # human-readable table for $CXX (default: c++)
#   ./scripts/probe-cxx23.sh --markdown      # markdown rows (used by CI job summaries)
#   ./scripts/probe-cxx23.sh --all           # probe every compiler found on PATH candidates
#
# Exit status is non-zero only if a feature marked REQUIRED is missing, so CI can fail on a
# real regression while still reporting deferred ("optional") features as information.

set -uo pipefail

FORMAT="text"
SCAN_ALL=0
for argument in "$@"; do
  case "$argument" in
    --markdown) FORMAT="markdown" ;;
    --all) SCAN_ALL=1 ;;
    -h | --help)
      sed -n '2,12p' "$0"
      exit 0
      ;;
    *)
      echo "unknown argument: $argument" >&2
      exit 64
      ;;
  esac
done

PROBE_DIR="$(mktemp -d)"
trap 'rm -rf "$PROBE_DIR"' EXIT

# feature id | required|optional | C++ standard bucket | probe source
probe_source() {
  case "$1" in
    to_underlying) printf '#include <utility>\nenum class E { A };\nstatic_assert(std::to_underlying(E::A) == 0);\n' ;;
    ranges_all_of) printf '#include <algorithm>\n#include <vector>\nint main(){ return std::ranges::all_of(std::vector<int>{1}, [](int v){return v>0;}) ? 0 : 1; }\n' ;;
    ranges_contains) printf '#include <algorithm>\n#include <vector>\nint main(){ return std::ranges::contains(std::vector<int>{1}, 1) ? 0 : 1; }\n' ;;
    monadic_optional) printf '#include <optional>\nint main(){ return std::optional<int>{1}.and_then([](int v){return std::optional<int>{v};}).value_or(0); }\n' ;;
    expected) printf '#include <expected>\nint main(){ std::expected<int,int> e{1}; return *e; }\n' ;;
    print) printf '#include <print>\nint main(){ std::println("{}", 1); }\n' ;;
    flat_map) printf '#include <flat_map>\nint main(){ std::flat_map<int,int> m{{1,2}}; return m.size() == 1 ? 0 : 1; }\n' ;;
    if_consteval) printf 'constexpr int f() { if consteval { return 1; } return 2; }\nstatic_assert(f() == 1);\n' ;;
    # Clang only accepts [[assume]] on an empty statement, GCC also attaches it to a
    # non-empty one; the trailing ';' form is accepted by both (see docs matrix notes).
    assume_attribute) printf 'int f(int* p){ [[assume(p != nullptr)]]; return *p; }\n' ;;
    deducing_this) printf 'struct S { int value; auto get(this auto& self) { return self.value; } };\nint main(){ S s{1}; return s.get(); }\n' ;;
    *) return 1 ;;
  esac
}

# id | level | bucket (C++20 / C++23 language / C++23 library)
# Parenthetical notes record *measured* results and name the toolchain they were measured on; never put
# a release-note claim here. Findings with dates: docs/CPP23-COMPATIBILITY.md.
FEATURES=(
  "to_underlying|required|C++23 library"
  "ranges_all_of|required|C++20 library (used)"
  "ranges_contains|optional|C++23 library"
  "monadic_optional|optional|C++23 library"
  "expected|optional|C++23 library (present on GCC 13.3 CI runner; not adopted - decision D8)"
  "print|optional|C++23 library (absent on GCC 13.3 CI runner)"
  "flat_map|optional|C++23 library (absent on both CI runners, 2026-12-06)"
  "if_consteval|optional|C++23 language"
  "assume_attribute|optional|C++23 language (placement differs)"
  "deducing_this|optional|C++23 language (absent on GCC 13.3 CI runner)"
)

missing_required=0

probe_compiler() {
  local compiler="$1"
  local version cplusplus date_stamp feature level bucket source file status

  version="$("$compiler" --version 2>/dev/null | head -1)"
  date_stamp="$(date +%Y-%m-%d)"

  cat >"$PROBE_DIR/std.cpp" <<'CPP'
#include <cstdio>
int main() { std::printf("%ld\n", static_cast<long>(__cplusplus)); }
CPP
  if "$compiler" -std=c++23 "$PROBE_DIR/std.cpp" -o "$PROBE_DIR/std.bin" 2>/dev/null; then
    cplusplus="$("$PROBE_DIR/std.bin")"
  else
    cplusplus="unsupported"
  fi

  echo "### $compiler"
  echo "version: $version"
  echo "__cplusplus with -std=c++23: $cplusplus | probed: $date_stamp"

  if [ "$FORMAT" = markdown ]; then
    echo "| feature | level | standard | result |"
    echo "|---|---|---|---|"
  fi

  for entry in "${FEATURES[@]}"; do
    IFS='|' read -r feature level bucket <<<"$entry"
    source="$(probe_source "$feature")"
    file="$PROBE_DIR/$feature.cpp"
    printf '%s' "$source" >"$file"

    if "$compiler" -std=c++23 -fsyntax-only "$file" >/dev/null 2>&1; then
      status="supported"
    else
      status="MISSING"
      [ "$level" = required ] && missing_required=$((missing_required + 1))
    fi

    if [ "$FORMAT" = markdown ]; then
      echo "| \`$feature\` | $level | $bucket | $status |"
    else
      printf '  %-18s %-9s %-34s %s\n' "$feature" "$level" "$bucket" "$status"
    fi
  done
  echo
}

if [ "$SCAN_ALL" -eq 1 ]; then
  candidates=()
  for name in "${CXX:-c++}" clang++ g++ gcc g++-16 clang++-19 /usr/bin/c++ /opt/homebrew/opt/llvm/bin/clang++; do
    if command -v "$name" >/dev/null 2>&1; then candidates+=("$name"); fi
  done
else
  candidates=("${CXX:-c++}")
fi

# De-duplicate by reported version string: macOS ships Apple clang under the names gcc/g++/cc/c++,
# so probing each path would pad the report with identical toolchains.
declare -a unique=()
declare -a seen_versions=()
for candidate in "${candidates[@]}"; do
  candidate_version="$("$candidate" --version 2>/dev/null | head -1)"
  duplicate=0
  for seen in ${seen_versions[@]+"${seen_versions[@]}"}; do
    [ "$seen" = "$candidate_version" ] && duplicate=1
  done
  if [ "$duplicate" -eq 1 ]; then
    echo "(skipping '$candidate': same toolchain as an already-probed entry)" >&2
    continue
  fi
  seen_versions+=("$candidate_version")
  unique+=("$candidate")
done

for candidate in "${unique[@]}"; do
  probe_compiler "$candidate"
done

if [ "$missing_required" -ne 0 ]; then
  echo "ERROR: $missing_required REQUIRED feature(s) missing." >&2
  exit 1
fi
echo "all REQUIRED features present"
