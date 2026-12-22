#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.
#
# Compare the RUNTIME behaviour of std::filesystem calls between two toolchains, from one
# probe program compiled by each. This is the sibling of probe-cxx23.sh: that script proves
# whether a feature COMPILES, this one proves whether it BEHAVES the same. The class of
# defect it exists for is measured in this repository: weakly_canonical() of a missing
# directory-less relative path returns it unchanged under libstdc++ but absolutises it
# under libc++ (2026-12-21, the T091 CI failure; D25). A compile probe cannot see that —
# the code builds green on both — so the probe must RUN and the outputs must be diffed.
#
#   ./scripts/probe-stdlib.sh                  # clang++ vs g++-16 (first found)
#   ./scripts/probe-stdlib.sh g++-15 clang++   # any two compilers, in this order
#   ./scripts/probe-stdlib.sh --strict         # exit non-zero when behaviour differs
#
# Exit status: 0 by default (differences are information — the point is to READ them, and
# a difference is not necessarily a defect for this project); with --strict, non-zero when
# any probe line differs. A toolchain that is not installed is reported and skipped, not
# failed, unless it is needed to have two to compare.

set -uo pipefail

STRICT=0
COMPILERS=()
for argument in "$@"; do
  case "$argument" in
    --strict) STRICT=1 ;;
    -h | --help)
      sed -n '3,20p' "$0" | sed 's/^# \{0,1\}//'
      exit 0
      ;;
    -*)
      echo "probe-stdlib: unknown option '$argument'" >&2
      exit 64
      ;;
    *) COMPILERS+=("$argument") ;;
  esac
done

if [ "${#COMPILERS[@]}" -eq 0 ]; then
  for candidate in clang++ g++-16 g++; do
    command -v "$candidate" >/dev/null 2>&1 && COMPILERS+=("$candidate")
    [ "${#COMPILERS[@]}" -eq 2 ] && break
  done
fi
if [ "${#COMPILERS[@]}" -lt 2 ]; then
  echo "probe-stdlib: need two compilers to compare; found: ${COMPILERS[*]:-none}" >&2
  exit 69
fi

WORK="$(mktemp -d "${TMPDIR:-/tmp}/fp-stdlib-probe.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT

# The probe. Every case prints one stable "key=value" line; paths are printed RELATIVE
# to the working directory so the diff compares behaviour, not the temp directory name.
# Deliberately no project headers: this measures the standard library, nothing else.
cat > "$WORK/probe.cpp" <<'CPP'
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>


namespace fs = std::filesystem;

static void report(const std::string &key, const fs::path &value,
                   const fs::path &cwd)
{
    std::string text { value.string() };
    const std::string prefix { cwd.string() + "/" };
    if (text.rfind(prefix, 0) == 0)
    {
        text = "<cwd>/" + text.substr(prefix.size());
    }
    std::cout << key << "=" << text << "\n";
}

int main()
{
    // Unbuffered, so an unexpected abort cannot swallow the cases already
    // printed (the 2026-12-22 bug made exactly that failure invisible).
    std::cout.setf(std::ios::unitbuf);

    const fs::path cwd { fs::current_path() };

    // An existing file, for the cases that need one.
    {
        std::ofstream out { cwd / "exists.txt" };
        out << "x\n";
    }

    // The measured divergence (D25): a MISSING path with no directory component.
    const fs::path missing_plain { "missing.txt" };
    const fs::path missing_dotted { "./missing.txt" };
    report("weakly_canonical(missing)", fs::weakly_canonical(missing_plain), cwd);
    report("weakly_canonical(./missing)", fs::weakly_canonical(missing_dotted), cwd);
    std::cout << "weakly_equal(missing,./missing)="
              << (fs::weakly_canonical(missing_plain) ==
                          fs::weakly_canonical(missing_dotted) ?
                      "yes" :
                      "no")
              << "\n";
    // The repository's own rule (D25): absolute() first, then weakly_canonical().
    std::cout << "resolved_equal(missing,./missing)="
              << (fs::weakly_canonical(fs::absolute(missing_plain)) ==
                          fs::weakly_canonical(fs::absolute(missing_dotted)) ?
                      "yes" :
                      "no")
              << "\n";

    // An EXISTING file: the same pair of spellings, for contrast.
    report("weakly_canonical(exists)", fs::weakly_canonical("exists.txt"), cwd);
    report("weakly_canonical(./exists)", fs::weakly_canonical("./exists.txt"), cwd);
    std::cout << "weakly_equal(exists,./exists)="
              << (fs::weakly_canonical("exists.txt") ==
                          fs::weakly_canonical("./exists.txt") ?
                      "yes" :
                      "no")
              << "\n";

    // absolute() keeps ".." segments (D11: that is why it alone never fired); record it.
    report("absolute(./up/../exists)", fs::absolute("./up/../exists.txt"), cwd);

    // canonical() on a missing path: throws on every conforming library; confirm.
    try
    {
        (void)fs::canonical("missing.txt");
        std::cout << "canonical(missing)=no-throw\n";
    }
    catch (const fs::filesystem_error &)
    {
        std::cout << "canonical(missing)=throws\n";
    }

    // Symlink resolution of the EXISTING prefix — the property D11 depends
    // on. The link may already exist (both toolchains' probes share one
    // working directory), and on platforms that refuse link creation the
    // case must SKIP, not die. Bug fixed 2026-12-22 (found by the Win-side
    // agent on MinGW): the old test `fs::exists(...) || !ignored` was true
    // even when the link could not be created, because the exists() check
    // CLEARED the error code — canonical() then threw on a missing path,
    // terminate() discarded the buffered stdout, and the script compared
    // zero rows and called it "identical".
    std::error_code ignored;
    fs::create_symlink("exists.txt", cwd / "link.txt", ignored);
    if (fs::exists(cwd / "link.txt"))
    {
        report("canonical(link)", fs::canonical("link.txt"), cwd);
    }
    else
    {
        std::cout << "canonical(link)=skipped\n";
    }

    return 0;
}
CPP

declare -a OUTPUTS=()
for compiler in "${COMPILERS[@]}"; do
  name="$(basename "$compiler")"
  binary="$WORK/probe-$name"
  if ! "$compiler" -std=c++23 -O0 "$WORK/probe.cpp" -o "$binary" 2>"$WORK/build-$name.log"; then
    echo "== $compiler: BUILD FAILED (see below) =="
    cat "$WORK/build-$name.log"
    continue
  fi
  version="$("$compiler" --version 2>/dev/null | head -1)"
  echo "== $compiler ($version) =="
  # Both probes run in the SAME working directory so outputs are comparable.
  (cd "$WORK" && "./probe-$name") | tee "$WORK/out-$name.txt"
  OUTPUTS+=("$WORK/out-$name.txt")
  echo
done

if [ "${#OUTPUTS[@]}" -lt 2 ]; then
  echo "probe-stdlib: fewer than two probes produced output; nothing to compare" >&2
  exit 70
fi

if diff -u "${OUTPUTS[0]}" "${OUTPUTS[1]}" > "$WORK/diff.txt"; then
  echo "probe-stdlib: identical behaviour for every case above"
  exit 0
fi

echo "probe-stdlib: BEHAVIOUR DIFFERS between the two toolchains:"
cat "$WORK/diff.txt"
if [ "$STRICT" -eq 1 ]; then
  exit 1
fi
echo "(non-strict mode: a difference is information, not failure — check D25 and"
echo " docs/CPP23-COMPATIBILITY.md before treating one as a defect)"
exit 0