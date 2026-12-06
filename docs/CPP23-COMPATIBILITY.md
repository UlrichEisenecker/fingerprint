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
probe script.

## Baseline requirement

| Compiler | Minimum version | Standard library | Notes |
|---|---|---|---|
| Apple clang | 16 (Xcode 16) | libc++ | Verified on 21.0.0 (clang-2100.4.1.1), 2026-12-05 |
| LLVM clang | 18 | libc++ | Verified on Homebrew 23.1.5, 2026-12-05 |
| GCC | 13 | libstdc++ 13 | Verified on Homebrew 16.2.0 (libstdc++ 16), 2026-12-05; GCC 13 is the ubuntu-24.04 CI default and is covered by the scheduled probe, not yet measured locally |

The language gate accepts `__cplusplus >= 202110L` rather than `202302L`; see finding **F1**.

## Feature matrix (measured 2026-12-05)

| Feature | Level | Apple clang 21.0.0 / libc++ | Homebrew clang 23.1.5 / libc++ | GCC 16.2.0 / libstdc++ 16 |
|---|---|---|---|---|
| `std::to_underlying` | **required** (used in `cli.cpp`, `main.cpp`) | supported | supported | supported |
| `std::ranges::all_of` | **required** (C++20 facility still used, `io.cpp`) | supported | supported | supported |
| `std::ranges::contains` | optional candidate | supported | supported | supported |
| `std::optional` monadic ops (`and_then`, …) | optional candidate | supported | supported | supported |
| `std::expected<T, E>` | not adopted — decision D8 (see F3) | supported | supported | supported |
| `std::print` / `std::println` | not adopted — needs libstdc++ ≥ 15 (F3) | supported | supported | supported |
| `std::flat_map` | optional candidate | supported | supported | supported |
| `if consteval` | optional candidate | supported | supported | supported |
| `[[assume]]` | optional, placement differs (F2) | supported | supported | supported |
| Deducing `this` | optional candidate | supported | supported | supported |

"Level" describes this project's dependency: **required** means the build breaks without it; optional
entries are tracked so adoption decisions are evidence-based.

## Findings log (append-only, newest first)

### F4 — 2026-12-05 — all three local toolchains report `__cplusplus = 202302` for `-std=c++23`

Measured with a compiled probe: Apple clang 21.0.0, Homebrew clang 23.1.5 and GCC 16.2.0 each print
`202302`. Older GCC releases differ — see F1 — so the gate threshold stays at `202110L`.

### F3 — 2026-12-05 — `<expected>` and `<print>` are present in libc++ here, but not in older libstdc++

Both headers compile on all three local toolchains. The blockers for adopting them are on the **CI**
side: Ubuntu 24.04 ships GCC 13 / libstdc++ 13, where `<expected>` needs libstdc++ ≥ 14 and `<print>`
needs ≥ 15. Decision (owner, 2026-12-06, recorded as D8 in `AGENTS.md`): the CI floor stays at GCC 13,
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
