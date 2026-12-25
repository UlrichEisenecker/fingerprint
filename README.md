# fingerprint

Command-line tool that computes a collision-resistant SHA-256 fingerprint of a file's
contents, implementing the blueprint in `blueprint/BLUEPRINT.md`.

[![CI](https://github.com/UlrichEisenecker/fingerprint/actions/workflows/ci.yml/badge.svg)](https://github.com/UlrichEisenecker/fingerprint/actions/workflows/ci.yml)

**Language level: C++23.** The build compiles with `-std=c++23`, the code uses C++23 facilities
(`std::to_underlying`, `std::ranges`) and an older language mode is rejected by a project-wide
`#error`. Which feature works on which compiler — measured, with versions and dates — is recorded in
the [C++23 compatibility matrix](docs/CPP23-COMPATIBILITY.md).

**Provenance:** the content of this repository was created by locally executed LLMs, instructed and
orchestrated by [Ulrich Eisenecker](https://github.com/UlrichEisenecker) — see the *Authorship,
provenance and license* section below.

**Purpose.** This repository illustrates how both code **and** documentation are created with locally
executed large language models. The working rule is that not a single line is written by hand: every
desired change — feature, fix, test, comment or document — is requested from an LLM and carried out by
it, while the human supplies intent, judgement and review. The `fingerprint` CLI is the artefact; the
process that produced it is the subject. For completeness, pedagogy and historical interest the full
dialog that produced the project blueprint is published:
[docs/HISTORY.md](https://github.com/UlrichEisenecker/fingerprint/blob/main/docs/HISTORY.md).

```console
$ fingerprint README.md
9f2c1d...e7a0            # 64-character hex digest on stdout
```

## Build and test

Requires a **C++23** compiler (Apple clang 16+, LLVM clang 18+, or GCC 13+ — see the
[compatibility matrix](docs/CPP23-COMPATIBILITY.md)), GNU Make,
OpenSSL (≥ 3.x, tested with 4.1) and
[Catch2 v3](https://github.com/catchorg/Catch2) for the tests; Doxygen is needed only for
`make docs`.

Get the dependencies (macOS via Homebrew, Debian/Ubuntu via apt — this is also what CI runs):

```console
./scripts/setup-dev.sh install -y  # installs deps, then prints a toolchain check
./scripts/setup-dev.sh check       # verify only, changes nothing
```

The `-y` is required because installing packages changes machine state; an automated agent must ask
the owner before adding it (see [AGENTS.md](AGENTS.md), *Hard constraints*).

```console
make            # -> build/fp
make test       # builds and runs the Catch2 suite (and ./build/fp, which it drives)
make docs       # Doxygen HTML in doc/html (warnings are errors)
make format     # reformat sources with clang-format
make format-check  # fail if they are not formatted
make clean
```

The API documentation is published at [ulricheisenecker.github.io/fingerprint](https://ulricheisenecker.github.io/fingerprint/),
rebuilt by `.github/workflows/docs.yml` on every push to `main`. It uses the same pinned Doxygen 1.18.0 that
`make docs` runs locally, and it does **not** relax `WARN_AS_ERROR`: a comment or Markdown defect stops the
publish rather than shipping a page with broken markup.

Prefer linking that root over deep links into the doc set. Doxygen names generated pages from the build path,
and those names differ between platforms even at the same version — a URL copied out of a local `doc/html` can
404 for readers (AGENTS.md, then `docs/TOOLCHAIN.md` under *Environment gotchas*).

Source layout follows `.clang-format` — 80 columns, 3-space indent, Allman braces. Formatting is a
deliberately separate kind of change from editing code, so `make format` should be committed on its own.

Useful knobs:

```console
make CXX=g++-16                       # pick a compiler
make EXTRA_CXXFLAGS=-Werror           # treat warnings as errors (what CI does)
make BREW_PREFIX=/usr/local           # override the Homebrew prefix used for Catch2
```

The executable is **`fp`** — short enough to type all day. The repository, the namespace and the include
directory stay `fingerprint`, so building against the library looks unchanged; only the command name moved
(owner decision D13). Nothing else on a normal system answers to `fp` here or on either CI image, which CI
now reports every run rather than leaving anyone to assume it.

Dependency discovery: OpenSSL flags come from `pkg-config openssl`; Catch2 is looked up via
`pkg-config catch2-with-main` first (Linux distro packages and current Homebrew bottles) and
falls back to `-isystem $(BREW_PREFIX)/include` / `-L$(BREW_PREFIX)/lib`. Third-party include
directories are always passed as `-isystem`, so Catch2's own headers cannot add warnings to our
build. On Apple Silicon the keg-only prefix is resolved through `brew --prefix`.

## Usage contract (blueprint §4)

```
Usage: fp [options] <input-file>

  -o, --output <path>   Write the digest to <path>.sha256 instead of the console.
  -hex, --hex           Force the 64-character hexadecimal form.
  -b, --binary          Force the raw 32-byte binary form (requires -o).
  -f, --force           Replace an existing destination file; without it an
                        existing file is refused.
  -h, -help, --help     Show help and exit successfully. (`-?` was removed
                        by owner ruling D26: zsh expands it as a glob.)
  --version             Print `fp <version>` and exit successfully.
```

| Flags            | Format | Destination             | Exit code on success |
|------------------|--------|-------------------------|----------------------|
| *(none)*         | hex    | console (stdout)        | 0                    |
| `-hex`           | hex    | console (stdout)        | 0                    |
| `-o PATH`        | binary | `PATH.sha256`           | 0                    |
| `-b -o PATH`     | binary | `PATH.sha256`           | 0                    |
| `-hex -o PATH`   | hex    | `PATH.sha256`           | 0                    |
| `-b` (no `-o`)   | —      | **rejected**            | 1 (usage)            |

In this table `PATH` means a file name you supply; the usage text above spells the same thing as an
angle-bracket placeholder.

### Destination naming: the `.sha256` suffix

Unless the last component of `PATH` already ends in `.sha256`, that suffix is appended. So all three of
these land on the same file, `xyz.sha256`:

```console
$ fp -o xyz  xyz.txt        # suffix added
$ fp -o xyz.sha256 xyz.txt  # already spelled in full — not doubled
```

`.sha256` names the algorithm rather than this tool, which is what sidecar checksum files are called
everywhere else and what `shasum -a 256 -c` style tooling expects. Two edges worth knowing: a final
component starting with a dot has no extension in `std::filesystem`, so `-o .sha256` yields
`.sha256.sha256`; and `-o` takes a file name, not a directory — `-o somedir/` produces the hidden file
`somedir/.sha256`.

File output details: the hex form is written with a trailing newline so it can be consumed by
tools such as `shasum -c`; the binary form is exactly 32 bytes with no padding.

> **Console output is hexadecimal only.** Raw bytes on a terminal are unreadable, so `-b` selects
> the binary format for file destinations exclusively; without `-o` it fails with exit code 1 and this
> message. No code path in `main()` can write binary data to stdout.

```
binary output requires '-o <path>': console output is always hexadecimal
```

### Exit codes

| Code | Meaning                                                            |
|------|--------------------------------------------------------------------|
| 0    | Success                                                             |
| 1    | Usage error — the command line itself is wrong: unknown option; an option given no path or an empty one; no input file; an extra or empty operand; `-b` together with `-hex`; `-b` without `-o`; `-` (stdin) refused; destination equal to the input; destination equal to this program |
| 2    | Input file cannot be opened or read                                 |
| 3    | Output file cannot be created or written — including a destination that already exists and was not cleared with `-f` |
| 4    | Hashing failed (OpenSSL problem)                                    |
| 5    | Unexpected failure                                                  |

Those are the categories, deliberately not a catalogue of message text: `fp -help` shows the flags, and the
parser owns the wording. Branch on the code — see *Destination guards* for why exit 1 and exit 3 are kept
apart.

### Destination guards

When a destination is requested with `-o`, `main()` refuses three cases **before reading the input** — so a
refusal costs nothing and cannot leave a half-written file behind:

| Refused case                                       | Message fragment                             | Exit |
|----------------------------------------------------|----------------------------------------------|------|
| Destination resolves to the input file itself        | `input and output paths must be different`   | 1    |
| Destination resolves to this executable              | `is the executable itself`                   | 1    |
| Destination already exists and `-f` was not given     | `refusing to overwrite the existing file`    | 3    |

The first two compare by **resolved identity**, not spelling: both paths are normalised with
`std::filesystem::weakly_canonical()` first. That matters, because `in.txt`, `./in.txt` and
`nest/../in.txt` all name one file while a purely textual or prefix-with-cwd comparison calls them three.
An earlier version compared `absolute()` results and so never fired at all — the digest replaced its own
input, or the program replaced itself. Both checks see the **final** name, after the suffix rule.

Identity has to account for *where a name came from*, not just how it is spelled. A bare `argv[0]` such as
`fp` was found by searching `$PATH`, so normalising it against the working directory names an unrelated file;
the check therefore expands a slash-less name across every `$PATH` entry and refuses if the destination
matches any of them. This closed a real hole: with the image installed under a name ending in `.sha256`,
`fpY.sha256 -f -o /abs/bin/fpY.sha256 in.txt` invoked from another directory replaced an 84 KB executable
with 32 raw digest bytes and exited 0, silently.

The third case exists because writing a sidecar next to data you care about should not be able to destroy
that data by a typo in `-o`. Before it, `fp -o notes.sha256 input.txt` on an existing file exited 0 and left
32 raw bytes where the file had been. Now nothing that exists is replaced unless asked twice — once by name,
once with `-f`. A dangling symlink counts as "something is there", because writing through it would create a
file you never named.

Exit code **1** versus **3** is deliberate: 1 means *your command line is wrong*, 3 means *the filesystem
said no and the remedy is a flag*. Scripts can branch on that without parsing text.

Two limitations are stated rather than hidden. The executable check trusts `argv[0]`, so an invocation that
lies about its own name — `exec -a unrelated fp …` — matches nothing and is not caught; identifying the
running image portably would need a platform call (`/proc/self/exe` on Linux, `_NSGetExecutablePath` on
macOS). That is deliberate subterfuge by whoever ran the command rather than a mistyped flag, so it is out of
scope. And between the existence check and the write there is a window in which another process could create
that name — closing it needs `O_EXCL` at open time, a platform-specific call deliberately not taken on for a
single-user tool.

## The duplicate-file suite: `fdf-dupes`, `fdf-shared`, `fdf-diff`

Three report-only tools over one shared core (`libfdfcore`), designed in
[`docs/SUITE-SPEC.md`](docs/SUITE-SPEC.md) and built like everything else here — by locally executed
LLMs, under the owner's direction. They answer three questions about duplicate *content*:

| Tool | Question | Roots |
|------|----------|-------|
| `fdf-dupes` | Which files duplicate each other **inside one tree**? | one directory |
| `fdf-shared` | Which content exists in **both** of two directories? | two directories |
| `fdf-diff` | Where does each file's content occur — only in A, only in B, or both? | two directories |

**They never delete, rename, move, link or modify anything** — that is the whole point: the report is
the product, and the deletion decision stays with the reader. Findings never change the exit code;
duplicates found is data, not an error. The complete option behaviour of every tool — every flag,
every refusal, every message shape — is a numbered contract in
[`TEST-MATRIX-FDF-DUPES.md`](docs/TEST-MATRIX-FDF-DUPES.md),
[`…-FDF-SHARED.md`](docs/TEST-MATRIX-FDF-SHARED.md) and
[`…-FDF-DIFF.md`](docs/TEST-MATRIX-FDF-DIFF.md); those tables are the specification, and the test
suites pin their rows.

### Flags

`fdf-dupes [options] <directory>` — and `fdf-shared` / `fdf-diff` `[options] <directory-A>
<directory-B>`. All three accept the same options;
`fdf-diff` reports files rather than groups, so `--sort=groupsize` is refused there with an
explanation (`--sort=filesize` and `--summary` apply).

| Option | Meaning |
|--------|---------|
| `--json` | JSON output — the full record, machine-readable and lossless |
| `--null` | records end in NUL bytes instead of newlines; file names byte-exact (redundant with `--json`, and says so) |
| `--suppress-symlink-report` | do not list symbolic links (reporting is on by default; only this flag turns it off) |
| `--summary` | totals only; no individual files — and the report says so explicitly |
| `--sort=groupsize\|filesize` | most reclaimable space first, or largest files first |
| `--head-probe=<size>` | read at most this much of each candidate before hashing it; `K`, `M`, `G` are KiB/MiB/GiB (1024-based); bare numbers are bytes; default 4 MiB. It changes what a run *costs*, never what it *reports* |
| `--version` | `fdf-dupes 0.2.0` and friends |
| `-h`, `-help`, `--help` | the manual — the same three spellings `fp` accepts |

Read-only guarantees aside, the interesting contracts are the refusals: a root inside the other root,
or the same directory twice, is refused before any scanning (D27/D30 — including a read-only probe
for case-insensitive filesystems); unreadable directories and files are **listed**, not merely
counted; a missing value names itself in full. The matrices own the details.

### Exit codes

The suite uses the same taxonomy as `fp` (the table under *Exit codes* above) and never emits 3 or 4:
there is no output file, and an unreadable file is counted, not fatal.

| Code | Meaning in the suite |
|------|----------------------|
| 0 | Success — **including** duplicates found, and "no differences" |
| 1 | Usage error — the command line itself is wrong |
| 2 | Input refused — a root missing, not a directory, a symlink as root, or an overlapping root pair |
| 5 | Unexpected failure — caught, reported, never a partial report that looks complete |

## Architecture (blueprint §2)

| Layer              | Files                              | Responsibility                                             |
|--------------------|------------------------------------|-----------------------------------------------------------|
| Presentation       | `include/fingerprint/cli.hpp`, `src/cli.cpp` | Flag parsing, usage text, `shutdown_and_report()` diagnostics. |
| Orchestration      | `src/main.cpp`                     | `main()` transaction boundary: parse → read → hash → deliver, all inside `try`/`catch`. |
| Service (pure)     | `include/fingerprint/crypto.hpp`, `src/crypto.cpp` | `calculate_fingerprint()`, `to_string()` (hex), `digest_to_binary_string()`. |
| Service (OS I/O)   | `include/fingerprint/io.hpp`, `src/io.cpp` | `read_input_file()`, `write_output_file()`.                |
| Shared diagnostics | `include/fingerprint/errors.hpp`, `src/errors.cpp` | `FingerprintError`, `ErrorStage`, `ExitCode`.              |

Hashing uses OpenSSL's EVP interface and streams the input in 64 KiB chunks, so file size is not
bounded by memory. Every function matches the contracts in blueprint §3; the one deliberate
adaptation is that `read_input_file()` returns an owning `std::ifstream` **by move** rather than
the blueprint's `std::istream&`, because a reference to a callee-owned stream would dangle.

## Tests

```console
$ make test
...
All tests passed (447 assertions in 41 test cases)
```

- `tests/test_crypto.cpp` — canonical SHA-256 vectors (empty input, `"abc"`, one million `'a'`s),
  hex/binary serialisation shapes.
- `tests/test_io.cpp` — opening files, typed errors for missing/uncreatable paths, empty-file
  handling, exact byte counts written per mode.
- `tests/test_cli.cpp` — every routing row above, the suffix rule, `-f`, help flags, usage-error taxonomy,
  report text.
- `tests/test_main_guards.cpp` and `tests/test_output_destination.cpp` — drive the real binary as a
  subprocess in a scratch directory: the three destination refusals (each asserting that the file it protects
  is byte-for-byte unchanged afterwards), suffix behaviour, `-f`, console output being unaffected. The guard
  cases vary how `argv[0]` is spelled — relative, absolute, and found through `$PATH` from an unrelated
  directory — because identical spellings would let a broken comparison pass.
- `tests/test_digest_vs_reference.cpp` — compares our digest against the platform's own tool over real files:
  empty input, a MiB (past the read chunk), non-text bytes, and names with spaces and non-ASCII characters.
  The reference is probed at run time (`sha256sum`, `/sbin/sha256sum`, `shasum -a 256`); if a machine has
  none the case skips rather than fails.

The unit tests pin our output to NIST vectors, which proves we match the standard; the reference comparison
proves something different and complementary — that we agree with what a user will check us against. Both are
worth having. Integration cases assert only zero versus non-zero exit status: `std::system()` returns an
implementation-defined value, so decoding a specific code there would not be portable — which is why they also
match the stderr text to know *which* refusal fired.

## C++23 status

The blueprint's baseline was C++20 with a "migration path to C++23"; that migration is complete for the
toolchain and for the library features this project uses. `include/fingerprint/errors.hpp` carries one
project-wide language gate: it requires `__cplusplus >= 202100L` *and* `std::to_underlying`, so an older
compiler fails with a single readable message rather than dozens of diagnostics.

- **In use:** `std::to_underlying`, `std::ranges::all_of`.
- **Deliberately not adopted for now:** `std::expected` — available on every toolchain we test,
  including the CI floor, but adopting it means changing public signatures and blueprint §3 specifies
  throwing behaviour, so the tool keeps exceptions (decision D8). `std::print` / `std::println` are not
  available on libstdc++ at that floor, which is a genuine blocker there.

Both statements rest on measurements taken by CI, not on release notes — an earlier version of this list
carried floors copied from documentation, and they were wrong (findings F5 and F6).

Per-feature support by compiler version — with the date each result was measured — lives in the
[compatibility matrix](docs/CPP23-COMPATIBILITY.md), which CI refreshes instead of anyone's memory.

## Continuous integration

`.github/workflows/ci.yml` runs on pushes to `main`, pull requests and manual dispatch, over a
matrix of **ubuntu-24.04 / GCC + libstdc++** and **macOS 15 / Apple clang + libc++**. Each job:
builds with `-Werror`, runs the Catch2 suite, verifies the digest against the platform's own
`sha256sum` / `shasum -a 256`, probes the toolchain's C++23 feature support, and generates the API
documentation (the Doxyfile sets `WARN_AS_ERROR = YES`, so a missing doc comment fails the build).

A separate workflow, **C++23 health check**, re-runs that probe weekly (and on demand) across both
platforms and stores the report as an artifact — this is how the compatibility matrix stays current
instead of rotting. `./scripts/probe-cxx23.sh --all` reproduces it locally.

## Continuing the work

[AGENTS.md](AGENTS.md) is the entry point for agents and contributors resuming this project — on the same
machine or a new one. It carries the hard constraints, the invariants that must not break, the commands,
the pre-commit verification checklist and the open tasks, and it indexes the rest of the documentation
set: [`docs/DECISIONS.md`](docs/DECISIONS.md) holds the decision log behind non-obvious code (including
where we deliberately deviate from the blueprint), [`docs/TOOLCHAIN.md`](docs/TOOLCHAIN.md) the setup
commands and platform gotchas that cost time to rediscover, [`docs/CI_AND_PAGES.md`](docs/CI_AND_PAGES.md)
the CI and publishing behaviour, [`docs/TESTING.md`](docs/TESTING.md) the test conventions, and
[`docs/REUSE.md`](docs/REUSE.md) explains which of those files may be carried into another repository.

It opens with **Hard constraints** set by the owner — write access limited to this repository root,
package-manager changes only after asking, credentials usable for exactly this repository, and keeping
the provenance notices intact. Those rules bind any agent working here.

Code layout follows [`docs/FORMATTING_GUIDELINES.md`](https://github.com/UlrichEisenecker/fingerprint/blob/main/docs/FORMATTING_GUIDELINES.md),
the owner's formatting profile, vendored verbatim so its §-references resolve from a fresh clone.
`.clang-format` is the machine-readable expression of everything in it that a formatter can enforce; run
`make format` after editing sources and `make format-check` to verify.

## Authorship, provenance and license

This repository's content — source code, tests, build files, CI workflows, documentation and working
notes — was **created by locally executed large language models (LLMs), instructed and orchestrated
by [Ulrich Eisenecker](https://github.com/UlrichEisenecker)**. He defined the requirements, chose
between the designs that were proposed, reviewed every change and is responsible for the result.
The same statement appears in [`NOTICE`](NOTICE) and as a one-line header in every source file and
script; git history records the individual steps. Commit messages go one step further and name the
specific model behind each change in an `Assisted-by:` trailer, read from the executing session at
commit time. That convention started partway through the history, so earlier commits carry only the
generic statement — they are not retro-labelled, because no record survives to say which model wrote them.

Consistent with the *Purpose* statement above, no line in this repository was typed manually — including
this sentence.

### Design transcript

[`docs/HISTORY.md`](https://github.com/UlrichEisenecker/fingerprint/blob/main/docs/HISTORY.md)
is the complete dialog — nine prompts and ten answers — between
Ulrich Eisenecker and a locally executed LLM (a small model, about 5.25 GiB) that produced the project
blueprint in `blueprint/BLUEPRINT.md`. It is published for completeness, pedagogical value and
historical interest: it shows how the requirements were shaped by questioning rather than written
down once.

Its wording is **verbatim**, so it still contains decisions that were later revised — most notably
blueprint §4 originally allowed forcing binary output to the console, which has since been removed.
Where the transcript and the current code disagree, the code and README describe today's behaviour; the
transcript shows how we got here.

The only edits ever made to it are typographical, all on 2026-12-06 and all so that documentation tooling
stops misreading markup: three literal placeholders (two `\<input_file\>` and one `\<output_file\>`) were
first wrapped in code spans and then backslash-escaped, because an older Doxygen reads unescaped angle
brackets as an HTML tag even inside a code span; and 30 LaTeX math spans — `$\rightarrow$` twenty-nine
times and `$32 \times 2 = 64$` once — became the Unicode characters they already rendered as (→ and ×). No
word was added, removed or rephrased, and how GitHub renders the transcript is unchanged.

OpenSSL and Catch2 are third-party components under their own licences. The project itself is licensed
under the [Apache License, Version 2.0](LICENSE).
