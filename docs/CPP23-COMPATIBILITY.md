# C++23 compatibility record

`fingerprint` is **written against C++23**: the build uses `-std=c++23`, `include/fingerprint/errors.hpp`
fails any older language mode with a project-wide `#error`, and the code deliberately restricts itself
to C++23 features that are available on both libc++ and libstdc++. This file records **which specific
feature is supported by which compiler version, as measured on which date**, so that support questions
are answered from evidence rather than memory.

## How this table is produced and refreshed

```console
./scripts/probe-cxx23.sh --all              # human-readable report for every toolchain found
./scripts/probe-cxx23.sh --markdown         # markdown rows (what CI records)
CXX=g++-16 ./scripts/probe-cxx23.sh         # probe one specific compiler
```

Each probe is a real compile (`-std=c++23 -fsyntax-only`) of a minimal snippet, so the result reflects
the *combination* of compiler and standard library. The script exits non-zero if anything marked
`required` is missing — that is the regression gate in CI.

Automation: `.github/workflows/ci.yml` runs the probe on every push/PR for both matrix entries and
appends it to the job summary; `.github/workflows/cxx23-health-check.yml` runs it weekly (and on
demand) so toolchain drift is detected without anyone remembering. Findings below are dated; add a new
dated entry whenever a feature's status changes, and keep the table in sync with `FEATURES` inside the
probe script. Review the record after any compiler, Catch2 or OpenSSL upgrade and **at least quarterly**;
an unreviewed dated table quietly becomes folklore.

## Baseline requirement

| Compiler | Minimum version | Standard library | Notes |
|---|---|---|---|
| Apple clang | 16 (Xcode 16) | libc++ | Verified on 21.0.0 (clang-2100.4.1.1), 2026-12-05 |
| LLVM clang | 18 | libc++ | Verified on Homebrew 23.1.5, 2026-12-05 |
| GCC | 13 | libstdc++ 13 | Measured on the ubuntu-24.04 CI runner, GCC 13.3.0 (libstdc++ 13), 2026-12-06 — all `required` features present. Note that this minimum was **not** buildable until finding F6 fixed the gate |

The language gate accepts `__cplusplus >= 202100L` and additionally requires `__cpp_lib_to_underlying`;
see findings **F1**, **F4** and **F6**.

## Feature matrix

Local toolchains measured 2026-12-05; the two CI runners were measured by GitHub Actions on 2026-12-06
(verbatim reports: `docs/probes/2026-12-06-actions-run1-linux.md` and `…-macos.md`).

| Feature | Level | Apple clang 21.0.0 / libc++ | Homebrew clang 23.1.5 / libc++ | GCC 16.2.0 / libstdc++ 16 | GCC 13.3.0 / libstdc++ 13 *(CI)* | Apple clang 17.0.0 / libc++ *(CI)* |
|---|---|---|---|---|---|---|
| `std::to_underlying` | **required** (used in `cli.cpp`, `main.cpp`) | supported | supported | supported | supported | supported |
| `std::ranges::all_of` | **required** (C++20 facility still used, `io.cpp`) | supported | supported | supported | supported | supported |
| `std::ranges::contains` | optional candidate | supported | supported | supported | supported | supported |
| `std::optional` monadic ops (`and_then`, …) | optional candidate | supported | supported | supported | supported | supported |
| `std::expected` | not adopted — decision D8 (see F3, F5) | supported | supported | supported | **supported** | supported |
| `std::print` / `std::println` | not adopted — absent at the CI floor (F5) | supported | supported | supported | **MISSING** | supported |
| `std::flat_map` | optional candidate | supported | supported | supported | **MISSING** | **MISSING** |
| `if consteval` | optional candidate | supported | supported | supported | supported | supported |
| `[[assume]]` | optional, placement differs (F2) | supported | supported | supported | supported | supported |
| Deducing `this` | optional candidate | supported | supported | supported | **MISSING** | supported |

"Level" describes this project's dependency: **required** means the build breaks without it; optional
entries are tracked so adoption decisions are evidence-based.

## Findings log (append-only, newest first)

Entries are never rewritten. When a later measurement contradicts one, the older entry gets a superseded
marker pointing forward and keeps its original wording, so it stays clear what was believed when.

### F8 — 2026-12-17 — MinGW-w64 ships `<sys/stat.h>` without the `lstat` symbol

First build outside macOS/Linux (owner's Windows PC, MinGW-w64 GCC 14.2.0, ucrt runtime) failed in
`src/core/identity.cpp`: the availability probe checked only for the *header* (`__has_include`)
and then called `::lstat`. MinGW-w64 ships `<sys/stat.h>` but declares no `lstat` (the compiler
suggested `wstat` instead), so the probe lied and the build broke.

**Resolution:** the probe now also excludes `_WIN32`. There `identity_of` answers `known = false` —
the module's design-honest answer — and `classify` counts every member of a content group as a
distinct file: overstating duplicates, the direction an audit tool is allowed to be wrong in. The
"probe with `__has_include`, not a platform macro" principle is kept for the header itself; the one
exception is documented in the file, because a guard that silently changes behaviour deserves a
written reason.

**Verified:** `fdfcore` + `fdf-dupes` build warning-free under MinGW-w64 GCC 14.2.0 and the tool
produces correct duplicate groups on a real scan; macOS and Linux suites unaffected (354 assertions
green after the change).

**Re-check:** if a future MinGW-w64 starts declaring `lstat`, or an MSVC build path is added, revisit
the exclusion — the Windows identity path is currently unmeasured beyond this.

### F7 — 2026-12-06 — Doxygen's Markdown parser differs sharply between 1.9.8 and 1.18

`make docs` gates on `WARN_AS_ERROR`, so the doc build is only as strict as whichever Doxygen runs it.
Local Homebrew has **1.18.0**; apt on ubuntu-24.04 provides **1.9.8**. The same files, same `Doxyfile`:
macOS green, Linux red — four separate failures before parity was understood:

| Construct | 1.18.0 (local) | 1.9.8 (CI) | Resolution |
|---|---|---|---|
| An angle-bracket placeholder such as \<path\> inside an inline code span | literal text | "Unsupported xml/html tag" | placeholders rewritten (`PATH`, `std::x`) or escaped as \<name\> |
| Relative link to a `.md` outside `INPUT` | resolves | unresolvable `\ref` | transcript linked by absolute GitHub URL |
| Code span wrapping across a newline | renders | unclosed tt element, error reported far away | spans kept on one line (good practice — but this was **not** the cause of the third failure) |
| A Doxygen command such as `\ref` quoted inside an inline code span | literal text | interpreted as a real command; unbalanced markup reported elsewhere in the file | stopped working around it: CI now pins 1.18.0 (below) |

The transcript in `docs/HISTORY.md` is excluded from the doc set rather than edited: its C++ fragments
(an empty template argument list on std::array, two dollar-sign math spans reading \>0\>) are quoted history
and must stay byte-verbatim.

**Resolution — pin the toolchain, not the prose.** After three rounds of guessing what 1.9.8 dislikes,
`scripts/setup-dev.sh` installs Doxygen **1.18.0** from the upstream release on Linux (apt's package is no
longer used), and `.github/workflows/ci.yml` caches it under `doxygen-1.18.0-linux-<arch>` so the ~115 MB
archive is fetched once per key rather than per run. `make docs` prints the version in charge, so every log
says which parser ran. What remains unmeasured — whether 1.9.x rejects angle brackets inside fenced blocks
— no longer matters for CI; it would only bite someone deliberately running an old Doxygen.

**Confirmed 2026-12-07:** with the pin in place, CI is fully green — both matrix jobs build under `-Werror`,
pass the unit tests, cross-check the digest against the platform tool and generate documentation without a
single warning. That closes the sequence that began with runs #1–#21 all red: two distinct causes (the
language gate rejecting GCC 13, F6; and parser skew in the docs gate, F7), never a defect in the code itself.

**Re-check:** when the pinned version changes, when Homebrew's doxygen moves off 1.18.x (keep
`DOXYGEN_PIN` in `scripts/setup-dev.sh`, `Makefile`'s note and this finding aligned), and whenever a docs
failure appears locally but not in CI — or vice versa: that asymmetry is the whole lesson of F7. Until
parity existed, `make docs` passing locally was not evidence about CI; now it is.

### F6 — 2026-12-06 — the language gate excluded our own stated minimum compiler (GCC 13)

The first CI probe measured `__cplusplus == 202100` for `g++ (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0` in
`-std=c++23` mode — not the `202110` recorded in F1, which had come from release notes rather than a
measurement. The gate required `>= 202110L`, so on that runner **every** translation unit failed at
`errors.hpp`: the Linux CI job could never have built, while the baseline table claimed GCC 13 support.

Fixed by lowering the floor to `202100L` and adding a second check for `__cpp_lib_to_underlying`, the
facility this project actually requires — a date value cannot identify a standard, which is exactly how
this went wrong. Verified locally by substituting each measured value into the real preprocessor
condition: `202002` rejected, `202100` accepted, `202302` accepted; `-std=c++20` still fails with the
gate message. Full build and tests green on Apple clang 21.0.0 after the change.

Evidence: `docs/probes/2026-12-06-actions-run1-linux.md`.

**Confirmed by CI history (2026-12-06):** every workflow run from #1 onward failed — including commits that
touch no code at all (`Create LICENSE`, README-only notes) — which rules out a change-specific cause. The
Linux log shows our own gate firing under `-std=c++23`:

```console
g++ -Iinclude -std=c++23 -Wall -Wextra -Wpedantic -O2 -g -Werror -c src/errors.cpp -o build/errors.o
include/fingerprint/errors.hpp:27:2: error: #error "fingerprint requires C++23: ..."
```

Line 27 is where that `#error` sat **before** this fix; in the fixed file it is a comment. So every one of
those runs failed exactly as predicted, and none of them exercised the fix.

**Confirmed (2026-12-06):** with the floor lowered, the ubuntu-24.04 job compiles every target under
`-Werror` and passes the unit tests — later runs reach `make docs`, the final step, which is a separate
matter (see F7). GCC 13.3.0 builds this project.

### F5 — 2026-12-06 — first CI probe: `std::expected` works on libstdc++ 13; `std::print`, `flat_map` and deducing `this` do not

Measured on GitHub Actions run 1 (ubuntu-24.04 / GCC 13.3.0, macos-15 / Apple clang 17.0.0), reports in
`docs/probes/`. Three results contradict earlier entries:

- **`std::expected` is available on libstdc++ 13.** F3's "needs libstdc++ ≥ 14" was wrong, so the reason
  recorded for decision D8 does not hold. **Revisited and confirmed by the owner on 2026-12-07: exceptions
  stay.** Availability was never the argument that mattered — API churn and blueprint §3 are — so this
  finding changes nothing about what gets built, and no entry here should be read as scheduling a migration.
- **`std::print` and `std::println` are absent on libstdc++ 13** and present on libc++ (Apple clang 17) —
  so "needs a newer libstdc++" is confirmed as "> 13", while the specific floor of 15 remains unmeasured.
- **`std::flat_map` is missing on both CI runners** although all three local toolchains have it, and
  deducing `this` is missing on GCC 13 but present on Apple clang 17. Neither is used, so nothing breaks;
  they are tracked as optional candidates only.

All `required` features were present on both runners, which is why the probe exited zero even though the
build itself was broken (F6) — the probe compiles its own snippets and never includes project headers.
That blind spot is worth remembering when reading a green probe next to a red build.

### F4 — 2026-12-05 — all three local toolchains report `__cplusplus = 202302` for `-std=c++23`

**Superseded in part by F6 (2026-12-06): the conclusion "the gate threshold stays at 202110L" was
wrong.** The measurements below are correct as far as they go.

Measured with a compiled probe: Apple clang 21.0.0, Homebrew clang 23.1.5 and GCC 16.2.0 each print
`202302`. Older GCC releases differ — see F1 — so the gate threshold stays at `202110L`.

### F3 — 2026-12-05 — the `expected` and `print` headers are present in libc++ here, but not in older libstdc++

**Superseded by F5 (2026-12-06): the version floors below were release notes, not measurements.**
The `expected` header turned out to be available on libstdc++ 13; `print` is indeed absent there. The open
item is closed — reports are in `docs/probes/`.

Both headers compile on all three local toolchains. The blockers for adopting them are on the **CI**
side: Ubuntu 24.04 ships GCC 13 / libstdc++ 13, where the `expected` header was believed to need
libstdc++ ≥ 14 and `print` ≥ 15. Decision (owner, 2026-12-06, recorded as D8 in `docs/DECISIONS.md`):
the CI floor stays at GCC 13,
so exceptions stay — `std::expected` is parked rather than scheduled, and `std::print` remains unused for
diagnostics. **Open:** confirm those two version floors with the weekly CI probe on ubuntu-24.04 (first
run due 2026-12-07) and record the measured result here with its date.

### F2 — 2026-12-05 — `[[assume]]` placement is stricter in clang than in GCC

```console
$ clang++ -std=c++23 -fsyntax-only probe.cpp     # [[assume(p != nullptr)]] return *p;
error: 'assume' attribute only applies to empty statements
```

GCC 16.2.0 accepts the attribute attached to a following statement; Apple clang 21.0.0 and Homebrew
clang 23.1.5 require it on an empty statement (`[[assume(expr)]];`). Portable spelling for this
project is therefore the standalone-statement form, which all three accept — verified by the probe on
the date above.

### F1 — 2026-12-05 — `__cplusplus` value in C++23 mode is not uniform across GCC releases

**Superseded by F6 (2026-12-06): the values attributed to GCC here were wrong.** GCC 13.3.0 reports
`202100L`, not `202110L`; the gate floor is now `202100L` plus a feature-test check.

Clang (both local toolchains) and GCC ≥ 15 define `__cplusplus` as `202302L` for `-std=c++23`, while
GCC 12–14 still report `202110L`. Every C++20 mode reports `202002L`, so the project-wide gate in
`include/fingerprint/errors.hpp` uses `__cplusplus >= 202110L`: it accepts all C++23 modes and rejects
C++20. Using `202302L` would break the ubuntu-24.04 CI runner. Re-check when the CI floor changes.

### F0 — 2026-12-05 — Catch2 headers must be included as system headers in C++23 mode

Apple clang 21.0.0 diagnoses Catch2 v3.16's internal `__COUNTER__` use as
`'__COUNTER__' is a C2y extension [-Wc2y-extensions]`, which `-Werror` turns into a build failure when
Catch2 arrives via a plain `-I`. The Makefile therefore rewrites pkg-config's `-I…` to `-isystem …`.
Re-check after Catch2 or Apple clang upgrades.

## Adding a feature here

1. Add the probe snippet and `FEATURES` entry in `scripts/probe-cxx23.sh` (mark it `required` only if
   the build genuinely cannot work without it).
2. Run `./scripts/probe-cxx23.sh --all` locally **and** let CI record the matrix entries.
3. Add a dated findings entry for anything surprising, naming compiler *and* standard library versions.
4. When a feature is **not** adopted, record why, and keep the two possible reasons apart: `std::expected`
   *is* available at the current CI floor and is excluded purely by decision D8 (owner reaffirmed
   2026-12-07), whereas `std::print`/`println` additionally need a libstdc++ newer than that floor. The
   feature matrix distinguishes them; conflating them would reopen an availability debate that is not open.
