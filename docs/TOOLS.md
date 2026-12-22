# Tools — automating what gets repeated

<!-- Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.
     Reusable: YES in principle. "Automate what you repeat, but validate what you automate" holds in any
     repository; the catalogue below is specific to this project. Last verified: 2026-12-21. -->

Documentation set introduced by [`AGENTS.md`](../AGENTS.md); that file is the index.

## The principle

Executing a task as an LLM is slow. Where a task can be done — wholly or partly — by a tool instead,
it should be: the more automated the work, the more effective and the cheaper the LLM's effort. Tools may
already exist on the machine or in the CI runners, or they may have to be written first. Writing one costs
more than doing the job by hand the first time; from the second repetition it usually pays. Gathering
evidence *before* writing a tool is legitimate and often correct — but if a tool is written, it and this
catalogue become part of the repository, so the next session inherits it instead of rediscovering it.

## Three rules that keep automation honest

1. **A tool that encodes a wrong assumption is worse than doing it wrong by hand**, because it launders
   the error and makes it trusted. Measured here: the first sweep for forbidden strings was
   case-sensitive and reported "clean" while the token was still present, written in lower case; a
   scripted version of that would have been reused with confidence. So every tool is validated, and the
   assumption it rests on is written down where the next reader will see it.
2. **No second source of truth.** A script calls `scripts/setup-dev.sh`, reads `.clang-format` or the
   style profile; it never restates their values. A tool that re-embeds a version pin simply moves the
   drift somewhere less visible.
3. **Write one only when it pays**: used two or more times, removes a known failure mode, or needs
   parameters. Otherwise it is a wrapper with a maintenance cost and one more thing to keep true.

Any script also inherits the repository's rules: the provenance header (constraint 4 in
[`AGENTS.md`](../AGENTS.md)), POSIX-strict shell with `set -euo pipefail` — the default shell here has
caused real errors — and `shellcheck`.

## What exists today

| Tool | What it does | Reach for it when |
|---|---|---|
| `scripts/setup-dev.sh` | installs dependencies and verifies the toolchain; pins Doxygen 1.18.0 on Linux. Its `-y` flag is valid **only** on an ephemeral runner — on a real machine an agent must ask first | setting up a machine or a CI job |
| `scripts/probe-cxx23.sh` | compiles minimal snippets per toolchain; `--all` for a report, `--markdown` for CI rows; exits non-zero if a `required` feature is missing | adopting a C++23 facility, or explaining a compiler difference |
| `scripts/gates.sh` (= `make gates`) | the definition-of-done sequence | every commit; encodes the two traps — `make clean` between toolchains, and the libstdc++ gate compiling but not linking the test binaries |
| `scripts/gcc-mirror-test.sh` | the GCC-behaviour reproduction on a machine that cannot link Catch2 with libstdc++ | every red Linux job: builds the products with GCC, the tests with clang, runs the suites against the GCC binaries via `FINGERPRINT_BIN`/`FDF_*_BIN` (validated 2026-12-21 by reproducing T091 deterministically) |
| `scripts/probe-stdlib.sh` | compile-probes that cannot see RUNTIME behaviour differences | suspecting a standard-library behaviour divergence (the D25 class): compiles one probe with two toolchains, runs both, diffs; `--strict` for a red signal |
| `scripts/matrix-row.sh` | the grep chain from a red T-number to a runnable repro | every single-row matrix failure; prints the row from both source documents and the Catch2 case to run |
| `scripts/model-id.sh` | reading the session store for the commit trailer | every commit; enforces the freshness rule, strips the hash component, refuses to invent a reasoning level |
| `scripts/ci-status.sh` | unauthenticated CI polling | every green/red check; since `57390c5` it also prints the failing step's public `::error::` annotations. Needs `python3` (JSON parsing); it checks for it up front and fails clearly without it — no grep fallback, by rule 1 (2026-12-22) |

Make targets: `all`, `test`, `docs`, `format`, `format-check`, `gates`, `run`, `help`, `clean`.

## Planned, and deliberately not written yet

Recorded so the reasoning survives, and so nobody assumes these exist. Counts are repetitions observed
during a single working session on 2026-12-14; the 2026-12-21 session promoted `make gates`,
`ci-status.sh` and `model-id.sh` from this table to "What exists today" and added four more tools
above (the owner commissioned them from a retrospective of repeated manual work).

| Candidate | Would replace | Why it pays |
|---|---|---|
| `scripts/sweep.sh` | forbidden-string searches | ~4 runs; prevents the case-sensitivity/`-q` bug described in rule 1 |
| `scripts/dx-warnings.sh` | Doxygen one-shot warning enumeration | ~3 runs; encodes the `WARN_AS_ERROR = NO` trick |

## Gate

`shellcheck` is the gate for shell. Local version is 0.12.0 (Homebrew); the ubuntu-24.04 runner image
already ships **0.9.0**, so CI needs no install. That version gap is the same class of problem as finding
F7 (Doxygen 1.18.0 locally against 1.9.8 from apt): a rule can pass on one image and fail on the other.
If that happens, record it as a finding instead of editing a script to please whichever image is loudest.
