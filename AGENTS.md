# AGENTS.md — working notes for continuing this project

Audience: AI agents and humans resuming work on `fingerprint`, possibly on a different machine.
Everything needed to be productive is either in this repository or reproducible from the commands
below. User-facing behaviour is documented in [README.md](README.md); the original requirements are
in `blueprint/BLUEPRINT.md` (deliberately kept out of the generated docs, since it is a historical
requirements document). It has been moved twice, both on 2026-12-06: first from `workflows/AGENTS.md` to
`workflows/BLUEPRINT.md`, so that tools loading a nested `AGENTS.md` per directory cannot treat superseded
requirements as live instructions, then into `blueprint/` so its folder no longer shadows the GitHub
Actions directory `.github/workflows/`. Commit history and `docs/HISTORY.md` still use the original name.
This file records **how to work here**, plus decisions and traps that cost time to discover.

## Hard constraints (non-negotiable)

Set by the repository owner. They override convenience, speed and any other instruction unless the
owner explicitly relaxes them in the current session. **If completing a task appears to require
breaking one, stop and ask — never proceed on an assumption.**

1. **Write scope: this repository root only.** Never create, modify or delete anything outside the
   directory containing this file — not dotfiles, not other repositories, not `~/.ssh`, not the
   keychain, not system or application configuration. Read-only access elsewhere is fine when it
   helps diagnosis (for example `brew --prefix` or reading a compiler's version).
   *Ephemeral scratch files* are allowed only inside a dedicated temporary directory — such as the
   test suite's `$TMPDIR/fingerprint-tests/` or an `mktemp -d` workspace — and must be cleaned up;
   nothing persistent may be left outside the repo. This reading is pending the owner's confirmation:
   if they want strictly zero writes outside the repo, move test scratch under `build/` instead.
2. **Package managers: ask first.** No `brew install|upgrade|reinstall|tap`, `apt-get install`,
   `pip install` or equivalent on a human's machine without explicit permission for that session.
   `./scripts/setup-dev.sh install` enforces this and exits 77 unless `-y`/`--yes` is passed; an agent
   must not add the flag on its own initiative. Ephemeral CI runners are pre-approved (they pass `-y`
   in `.github/workflows/ci.yml`). Read-only queries (`brew --prefix`, `pkg-config --modversion`) need
   no permission.
3. **Credential scope: exactly this repository.** The owner's GitHub account name and SSH key exist
   to manage `UlrichEisenecker/fingerprint` — nothing else.
   - Permitted: clone, `fetch`, `pull`, `push` and `ls-remote` for this repository; pushing to `main`
     as part of normal work; `ssh -T git@github.com` only to confirm the key can reach it.
   - Forbidden without asking first: reading any other account data (other repositories, issues,
     pull requests, gists, profile/settings, organisation or membership data, Actions artifacts of
     other projects), calling the GitHub API for anything not this repository, and creating,
     renaming or deleting anything outside it — including branches and tags in other repos.
   - Never display, copy, upload or otherwise handle private key material; never register a new key,
     token or credential on the account.
4. **Provenance disclosure stays.** The repository's content was created by locally executed LLMs,
   instructed and orchestrated by Ulrich Eisenecker, and that must remain visible to visitors:
   - README carries it twice (intro note + "Authorship, provenance and license"), `NOTICE` states it
     in licence terms, and every source file and script has a one-line header:
     `// Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.`
     (use `#` for shell scripts).
   - New files must get that header; new documentation about the project should mention the same
     provenance where it fits naturally.
   - Do not remove, shorten or weaken these notices. Commit messages carry the trailer
     `Assisted-by: locally executed LLM (MODEL, reasoning=LEVEL), orchestrated by Ulrich Eisenecker`, where
     MODEL is the identifier read at commit time and LEVEL that session's reasoning setting, so every change
     can be traced to the model that produced it.
   - **Read that identifier at commit time — never carry one over.** The binding belongs to the session and
     can change mid-conversation, so a value copied from an earlier commit, an earlier session or this very
     file is stale by definition. Bionic records it per session and nowhere else: no environment variable
     exposes it, and chat entries carry no per-message model. The only source is the session store:

     ```console
     ~/.lmstudio/apps/bionic/projects/<project-id>/.internal/ng-sessions.sqlite
     ```

     table `sessions`, column `session_json`, fields `modelSpecifier.indexedModelIdentifier` and
     `inferenceConfig.reasoningLevel`. Those are the MODEL and LEVEL of the trailer above. Take the newest
     row and let its timestamp vouch for it being this session — the loop below works from any directory,
     since an agent's working directory is usually the repository, not the session workspace:

     ```console
     for db in ~/.lmstudio/apps/bionic/projects/*/.internal/ng-sessions.sqlite; do
       sqlite3 "file:$db?mode=ro" "SELECT updated_timestamp, session_id, session_json FROM sessions ORDER BY updated_timestamp DESC LIMIT 1;"
     done | sort -rn | head -1
     ```

     If the newest row is more than a couple of minutes old it may belong to a different session: ask the
     owner — Bionic's interface shows the active model — rather than publishing an identifier you cannot
     attribute.
   - **Retroactive attribution is impossible and was declined.** No per-turn model record exists, so
     commits written before this convention cannot be labelled honestly afterwards; they stay generic and
     must not be amended to name a model.
5. **Every change is made by an LLM.** This repository demonstrates that workflow, so nobody hand-edits
   its files: the owner states what should change and an agent performs it — code, tests, docs and
   commit messages alike. If you notice content that appears to have been edited by hand (for example a
   commit whose author is human with real diffs), say so rather than quietly continuing; the "not a
   single line manually" claim has to stay true.
6. **C++ sources are formatted, not hand-laid-out.** Before committing any change to a `.cpp` or `.hpp`,
   run `make format` and confirm `make format-check` is clean. The rules live in `.clang-format` at the
   repository root — layout disputes belong there, never in per-file exceptions, because this profile
   allows no `// clang-format off` regions (§8.1 of the guidelines). Do not reformat files as a drive-by
   while changing unrelated code: formatting is its own commit, and §15 of the guidelines keeps renaming
   and documentation passes separate for exactly that reason.
7. **Public API names are frozen — until the suite work starts, then D9 is enforced generally.**
   Today: never rename an existing public identifier, and there is no snake_case migration pass (owner
   decision 2026-12-09, D9). Changing a released name is a breaking change only the owner initiates, in
   its own release — never as cleanup while doing something else.
   - **Renaming becomes permitted when the duplicate-file suite is built** (owner ruling, 2026-12-14).
     Those tools add far more public surface and share this project's core, so the owner accepts starting
     on fresh ground: names already published MAY be broken, and D9 is then applied and enforced
     **generally, including retroactively**, on old code that is folded into the new APIs. Until that work
     begins the freeze stands, and an owner-initiated rename remains the only route to changing a name.
   - **The `k`-prefixed constant spelling is a sanctioned exception, not a grandfathered accident**
     (option 3 of the same ruling). `kDigestSize`, `kHexDigestSize` and `kDigestFileSuffix` stay as they
     are; new constants follow the `k` form. Settled, so no agent re-litigates it.
   - **"No mixing" is read per category.** Types PascalCase, constants their `k` form, functions
     snake_case, each internally consistent. Open task 5's question is now answered; what the ruling changed
     is *when* renames are allowed, not the category rule.

## Repository description (GitHub "About")

Canonical text for the repository's About field, kept here so it survives machine changes:

> SHA-256 file fingerprint CLI in C++23. This repository demonstrates code and documentation creation
> with locally executed LLMs: not a single line is written by hand — every change is requested from and
> performed by an LLM, instructed and orchestrated by &#64;UlrichEisenecker.

(The handle is written as the HTML entity `&#64;` because Doxygen treats a leading `@` as a command;
both GitHub and the generated docs render it as `@UlrichEisenecker`.)

Applying it requires the GitHub web UI or a repo-scoped token that the owner supplies; the SSH key used
for `git push` cannot call the REST API. Do not go looking for other credentials to do this (constraint
3) — ask instead.

Status: **closed**. Applied by the owner through the GitHub web UI on 2026-12-06 and declared complete
by the owner the same day. Treat this as finished — do not re-open it, and do not go looking for a token
that would let an agent change it.

**The original evidence rule is obsolete.** This section used to read that only the owner could see the
field, because the repository was private and anonymous reads of its metadata returned `Not Found`. That
stopped being true when the owner made the repository public on 2026-12-10. Measured on 2026-12-12: an
unauthenticated request to `/repos/UlrichEisenecker/fingerprint` answers 200 with `private` false, and its
`description` field holds the canonical text above — 272 characters, with `&#64;` rendered as `@`. Any agent
can therefore read the field back without credentials: reading needs no token, only *writing* does, so
constraint 3 still forbids hunting for one. Which other routes answer anonymously is recorded once, under
*Reading CI results*, rather than repeated here.

The task remains closed on its own merits — the live text matches this file — not because checking it is
impossible. That single manual step was never a violation of constraint 5 either, since that constraint
concerns files inside the repository and the About field is not one.

When supplying text for that field, hand the owner a plain-text block: GitHub renders the description as
plain text (no Markdown, no HTML) and caps it at 350 characters, so markup would show up literally and
eat the budget. The canonical text above is 272 characters; a 213-character short variant exists for
places with tighter limits.

## Published design transcript (`docs/HISTORY.md`)

The complete dialog — nine prompts, ten answers — between the owner and a locally executed LLM (a small
model, about 5.25 GiB) that produced `blueprint/BLUEPRINT.md` (then named `workflows/AGENTS.md`).
Published for completeness, pedagogy and historical interest.

Rules for agents:

- Treat it as a **primary source**: never rewrite its wording, reflow its paragraphs or "correct" the
  statements it holds that have since been superseded (it still shows §4 allowing binary output to the
  console). Clarify in README/AGENTS instead of touching the transcript.
- When the transcript says "AGENT.md" or "AGENTS.md" it means the blueprint, now at
  `blueprint/BLUEPRINT.md`. Do not update those mentions: they are quoted history, and renaming them
  would misreport what was on screen during the dialog.
- The one permitted change class is **syntax for tooling**, and only where rendered wording is unchanged.
  Keep GitHub's rendering identical: wrap placeholders in code spans (a bare \<name\> in Markdown is
  treated as an HTML tag by GitHub and silently disappears), and turn LaTeX math such as `$\rightarrow$`
  into the Unicode character it already renders as. Never reflow paragraphs or "fix" prose. Log every such
  edit here with date and content.
  Applied so far, all 2026-12-06: three placeholders wrapped in code spans; 30 LaTeX math spans converted
  to → / × — **except two `$>0$` spans that remain unconverted**, so "all" would be wrong. An intermediate
  pass also re-escaped those placeholders as `\<input_file\>` for the sake of an old Doxygen; that was
  reverted the same day once the transcript left the generated doc set, and it is recorded here because a
  reader comparing revisions will see it.
- Primary sources are exempt from the per-file provenance header of constraint 4; their context lives
  here and in README. Apply the same pattern to any further transcript: verbatim file plus a pointer.
- It is **not** part of the generated doc set: `Doxyfile` excludes `*/docs/HISTORY.md`, because its C++
  fragments (`std::array<>`, `$>0$`) are misparsed as link requests by Doxygen older than ~1.18 and
  `WARN_AS_ERROR` makes that fatal on ubuntu-24.04 (apt ships 1.9.8). Link to it with the absolute GitHub
  URL, never a relative path: Doxygen resolves a relative `.md` link against `INPUT`, so an excluded
  target becomes an unresolvable `\ref` and aborts the docs build as well.
- **Scan before publishing.** The existing transcript was checked on 2026-12-06 for tokens, private keys,
  credentials and personal data (none found). Repeat that scan for any newly added dialog *before*
  committing it — a published transcript cannot be un-published cleanly.

## Start here on a fresh machine

```console
git clone git@github.com:UlrichEisenecker/fingerprint.git
cd fingerprint
./scripts/setup-dev.sh install -y  # deps + toolchain check (an agent must ask before using -y)
git config user.name  "Ulrich Eisenecker"
git config user.email "38293935+UlrichEisenecker@users.noreply.github.com"
make -j4 EXTRA_CXXFLAGS=-Werror all test && make docs
```

Notes:

- `.git/config` is not cloned, so the identity must be set again (repo-local commands above match
  the existing commits and keep GitHub attribution intact).
- The remote deliberately uses **SSH** (`git@github.com:...`): HTTPS cannot authenticate from a
  non-interactive shell until a credential is stored in the keychain. The machine needs an SSH key
  registered with the GitHub account; `ssh -T git@github.com` verifies.
- Tested toolchains: Apple clang 21 (libc++), Homebrew clang 23 (libc++), Homebrew GCC 16
  (libstdc++). Minimums: Apple clang 16+, LLVM clang 18+, GCC 13+.

## Commands

| Task | Command |
|---|---|
| Build binary | `make` → `build/fp` (the executable is `fp`; the project stays `fingerprint`) |
| Unit tests | `make test` (Catch2 v3, currently 41 cases / 447 assertions; also builds `build/fp`, which the integration cases drive) |
| API docs | `make docs` → `doc/html`; **fails on any Doxygen warning** (`WARN_AS_ERROR = YES`). Not published yet — see *CI* for why `docs.yml` cannot win until Pages is set to build from Actions |
| Pick compiler | `make CXX=g++-16 …` |
| Warnings as errors | `make EXTRA_CXXFLAGS=-Werror …` (what CI does) |
| Reformat sources | `make format` — clang-format per `.clang-format` (guidelines §11.3) |
| Check formatting | `make format-check` — `--dry-run --Werror`, prints the version in charge |
| Clean | `make clean` |

## Definition of done — run all of this before committing and pushing

```console
make clean
make -j4 EXTRA_CXXFLAGS=-Werror all test     # must be warning-free AND all tests pass
make clean                                     # make does not track $(CXX): clean between compilers
make -j4 CXX=g++-16 EXTRA_CXXFLAGS=-Werror all build/tests/*.o   # libstdc++ must agree (CI's Linux job)
make docs                                     # must exit 0 with empty stderr
make format-check                             # sources must already be formatted (guidelines §14 step 4)
./build/fp <file> | tee /tmp/a                # cross-check against the platform tool:
shasum -a 256 <file>                          #   (Linux: sha256sum) — digests must match
```

The second build is not optional ceremony: a libc++-only green build hid a missing `<filesystem>` for two
commits while CI was red (D11). Homebrew's Catch2 libs are libc++-built, so linking the test binary with
libstdc++ can fail for ABI reasons — compiling every TU is what catches header-visibility defects.

Also check that any file you added carries the provenance header (constraint 4), and read the executing
model's identifier from the session store for the commit trailer (constraint 4) — it must be looked up now,
not copied from this file or from an earlier commit. Then commit with an imperative subject and a body that
explains *why*, and push `main`. CI runs the same gates on
ubuntu-24.04/GCC and macos-15/Apple clang; a red build is fixed forward immediately.

## Code style and formatting

Style comes from the owner's `FORMATTING_GUIDELINES.md`, resolved profile **SPECIALIZED**: snake_case
naming, Doxygen comments, 80 columns, 3-space indent, Allman braces unconditionally. `.clang-format` is
the single source of truth for every rule tagged **[F]**; rules tagged **[A]** (naming, `{ }` versus `()`
initialisation, comment content) are agent work that no formatter performs — see §11.2 there.

**Include guards are classical; `#pragma once` is not used** (owner, 2026-12-14; profile §5.2 forbade it
all along, so this closes the last violation rather than setting a new rule). Every header carries
`#ifndef` / `#define` … `#endif // NAME`, the closing comment mandatory. Names are namespaced
`FINGERPRINT_FILE_HPP` — `FINGERPRINT_CLI_HPP` through `FINGERPRINT_TEST_SUPPORT_HPP` — a deliberate,
recorded deviation from §5.2's bare file-name rule: four public headers already established the prefixed
form, and the prefix keeps a test helper's macro from colliding with a same-named header elsewhere. The
last `#pragma once` was in `tests/test_support.hpp`; `FINGERPRINT_TEST_SUPPORT_HPP` replaces it. For any
new header, the check to repeat is a translation unit that includes it twice: both toolchains must compile
it (`-Werror`), which is what proves the guard rather than the convention that it looks right.

**Applied 2026-12-09 — pass 1 only (format).** All 12 sources were reformatted: ~1150 added / 835 removed
lines, every file touched, because this code base was 2-space K&R and the profile is 3-space Allman.
Verified per §14: config proven live on a mangled snippet (step 1), no tabs or trailing whitespace
(step 2), idempotent second run (step 4), no protection markers (step 5); zero comment words lost —
`ReflowComments` re-wrapped long `///` lines, which is layout, not content; build clean under `-Werror`,
173 assertions pass, docs gate empty.

**Passes 2 and 3 are cancelled by the owner (2026-12-09, D9)** — they will not happen at all, quite
apart from §15 forbidding the combination:

- **No rename pass (§3).** Public API names are frozen (constraint 7). The profile's `snake_case` default
  does not apply to them; new public type names use CamelCase so the surface stays internally consistent,
  and mixing CamelCase with snake_case *type* names in the public API is not allowed.
- **No comment-style pass (§9.1).** Qt-style `///` comments stay where they already are — "Qt-style is
  ok, if it is already applied, no need to change it." Nothing in `blueprint/BLUEPRINT.md` mandates
  either style (the phrase appears only in the published transcript), so this settles preference rather
  than overriding a requirement.

**Applied 2026-12-10 — pass 4 (braced initialisation, D10).** 46 declaration sites in 10 files converted
from `= expr` to `{ expr }`; the owner's metrics for this run were START 08:37 CET, FILES 10, STOP 09:22 CET.
Most of that half hour was spent proving the inventory rather than editing it, which is the right trade: a
first scanner pass silently matched nothing (it required brace-depth zero and so skipped everything inside a
namespace), and a second mis-skipped `constexpr char kHexDigits[]` by treating any bracket as a structured
binding. Every one of the 20 skipped sites was then classified and justified — two type aliases, sixteen
assignments to existing members (`context.format = ...`, `hex[2 * index] = ...`), one `operator=`, one
`= delete` — so "nothing else matched" is a checked result rather than an assumption.

Three things this pass taught that are worth keeping:

- **Run the formatter twice after any structural edit.** One `make format` pass left two sites in `cli.hpp`
  that its own `format-check` then rejected: with braced initialisers plus trailing `///<` comments it needs a
  second pass to converge. §14 step 4 exists for exactly this and skipping it is how a green-looking local run
  would have shipped an unformatted tree.
- **Some expansions are not incidental.** Eight converted sites stay multi-line because joining them would
  exceed the 80-column limit *once the trailing comment is counted* (93–111 columns; `cli.cpp:41` is 88 with
  its indentation). Verified by measuring, after an earlier measurement that wrongly called one of them
  joinable because it stripped the indent before counting. §8.1 asks for incidental wraps to be joined — these
  are not incidental, and clang-format agrees: `format-check` accepts them.
- Braces were safe here but are not free: they reject narrowing and prefer `initializer_list`, so the pass was
  gated on a clean `-Werror` build with **both** standard libraries plus all 234 assertions, and comment text
  was diffed before/after (1983 words, zero drift) because §4.1 is a code change that must not touch Doxygen.

What the profile still governs here: layout (§6, §7, §10), the 80-column limit, and comment *content*
custom for new code — document a new entity's `///` block in the existing house voice.

**The guidelines file is vendored** (owner instruction, 2026-12-10) as
[`docs/FORMATTING_GUIDELINES.md`](https://github.com/UlrichEisenecker/fingerprint/blob/main/docs/FORMATTING_GUIDELINES.md),
so the §-references used throughout this file and in `.clang-format` resolve from a fresh clone. It is a
verbatim copy of the owner's document with four provenance lines added above it: **do not edit its wording,
spacing or examples here** — corrections belong upstream in the owner's copy, otherwise the two diverge and
the profile stops being reproducible. Two consequences to remember:

- It is excluded from the generated doc set (`Doxyfile` → `EXCLUDE_PATTERNS`) because it Markdown-links to
  sibling profiles that are deliberately not part of this repository; link it by absolute URL, as above.
- It is **not** clang-format input (only `*.cpp`/`*.hpp` from `git ls-files` are), so its code examples keep
  the layout they were written with. Do not "fix" them to match `.clang-format`.

**Why `make format-check` is not in CI yet.** Measured: local clang-format is **23.1.5**, while the
ubuntu-24.04 runner image ships only **16.0.6 / 17.0.6 / 18.1.3** and macos-15 ships **neither**
clang-format nor astyle (read from the `actions/runner-images` docs, anonymously). Enforcing with
whatever a runner happens to carry would let CI disagree with local output about what "formatted" means —
finding F7 repeated with a different tool. So style is enforced by local discipline until either it is
pinned exactly like `DOXYGEN_PIN` (same `scripts/setup-dev.sh` + `actions/cache` pattern, at the cost of
a download on Linux) or the owner accepts that CI will not check it. astyle cannot substitute: §11.4
measures it joining 0 incidental wraps against clang-format's 338, and decision 6 requires joining them.

Two verification gotchas worth remembering:

- After any `.clang-format` edit, re-run the **mangled-snippet test** (§14 step 1). Writing
  `BasedOnStyle: none` in lowercase makes clang-format apply nothing and exit 0 — a clean diff proves
  nothing unless the snippet comes out Allman with 3-space indent.
- §14 step 3 uses `awk 'length > 80'`, which counts **bytes**, not columns: a comment line containing an
  em dash reports 81 while being 79 characters. Two genuine over-length lines remain by design — the
  `#error` string literals in `include/fingerprint/errors.hpp`, unbreakable by any formatter, and §14
  names long string literals as the exception.

## Invariants — do not break these

1. **Console output is hexadecimal only.** There must be no code path that writes binary data to
   stdout (`deliver()` in `src/main.cpp` has no such branch by design). `-b` without `-o` stays a
   usage error, exit 1. See decision D3.
2. **File formats are byte-exact:** hex output = 64 lowercase hex chars + one trailing newline;
   binary output = exactly 32 bytes, no padding. `write_output_file()` validates payload size/form
   *before* creating the file.
3. **Exit-code taxonomy** (`fingerprint::ExitCode`): 0 success, 1 usage, 2 input, 3 output,
   4 hashing, 5 unexpected. Keep them stable — scripts and CI depend on them. The line between 1
   and 3 is part of the contract: **1 means the command line itself is wrong**, **3 means the
   filesystem refused** (including an existing destination that `-f` did not clear). Do not move a
   refusal from one to the other because it looks more convenient — scripts branch on it.
4. **Blueprint §3 function names stay:** `calculate_fingerprint`, `read_input_file`,
   `write_output_file`, `parse_arguments`, `shutdown_and_report`. One exception, made by the owner:
   `digest_to_hex_string` became `to_string(const Digest&)` on 2026-12-10 (D12). Do not "restore" the
   old name on the strength of this invariant or of blueprint §3 — that is exactly what a future agent
   would be tempted to do, and it has already been decided once.
5. **Layering (blueprint §2):** presentation (`cli`) → orchestration (`main`) → service
   (`crypto`, `io`). Service code must not print; only `cli.cpp`/`main.cpp` touch the console.
6. **Every public declaration needs Doxygen `@brief`/`@param`/`@return`** — warnings are errors.
7. **The project is C++23-based.** `-std=c++23` plus the language gate in
   `include/fingerprint/errors.hpp`. Do not add pre-C++23 workarounds, and do not adopt a newer
   standard without an explicit decision from the owner.
8. **Never replace an existing file silently.** A requested destination that already exists — including
   a dangling symlink — is refused unless `-f`/`--force` is given, and every refusal happens before the
   input is read so nothing can be half-written. The identity guards (input, own executable) must keep
   comparing **resolved** paths (`weakly_canonical`) and must see the post-suffix name; a version that
   compared `absolute()` results looked correct and never fired (D11). Tests assert the protected file is
   byte-identical afterwards, not merely that the exit status was non-zero.

## C++23 feature policy

C++23 facilities currently depended upon (both marked `required` by the probe):

| Feature | Where |
|---|---|
| `std::to_underlying` | `src/cli.cpp`, `src/main.cpp` |
| `std::ranges::all_of` (C++20 facility, still part of the baseline) | `src/io.cpp` |

**Rule for adopting any further C++23 feature:** add a probe snippet and a `FEATURES` entry to
`scripts/probe-cxx23.sh`, run `./scripts/probe-cxx23.sh --all`, then record the outcome in
[docs/CPP23-COMPATIBILITY.md](docs/CPP23-COMPATIBILITY.md) with the compiler *and* standard-library
versions and the date of the finding. Mark a feature `required` only if the build genuinely cannot
work without it — that flag is what CI fails on. Not adopted (`std::expected`, `std::print`/`println`)
stay unused, for different reasons that must not be conflated: `std::expected` is available at the current
floor and is excluded purely by decision D8 (owner reaffirmed 2026-12-07), whereas `std::print`/`println`
also need a libstdc++ newer than the CI floor. See F1–F3 and F5.

**Keeping the record current:** `ci.yml` probes both matrix toolchains on every push and writes the
table into the job summary; `.github/workflows/cxx23-health-check.yml` repeats it weekly (and on
demand) and uploads the report as an artifact. The findings log is append-only and dated — never
rewrite history, add a new entry. Review it after any compiler, Catch2 or OpenSSL upgrade, and at
least quarterly.

## Decision log (why the code looks like this)

- **D1 — `read_input_file()` returns an owning `std::ifstream` by move**, not the blueprint's
  `std::istream&`: a reference to a callee-owned stream dangles. Documented in `io.hpp`.
- **D2 — `-o` alone means *binary into the file*.** The parser tracks "was `-b` explicitly given?"
  separately from the binary format that `-o` implies; conflating them once made plain `-o` print to
  stdout instead of writing the file (caught by `tests/test_cli.cpp`).
- **D3 — Console output is hexadecimal only.** Raw bytes on a terminal are unreadable, so `-b` is
  purely a format selector that requires `-o`; violating it yields exit 1 with binary output requires
  '-o \<path\>': console output is always hexadecimal (verbatim in README). `deliver()` has no
  binary-to-stdout branch at all, which keeps the invariant structural rather than advisory.
- **D4 — Hex file output gets a trailing newline** so `shasum -c` and friends accept it; binary does
  not, because padding would break the canonical 32-byte form.
- **D5 — Language gate is `__cplusplus >= 202100L` plus a feature-test check** (in
  `include/fingerprint/errors.hpp`, included by every header). Measured in `-std=c++23` mode: GCC 13.3.0
  reports **`202100L`**, while Apple clang 17/21, Homebrew clang 23.1.5 and GCC 16.2.0 report `202302L`;
  every C++20 mode reports `202002L`. The previous floor of `202110L` was wrong and **rejected our own
  stated minimum compiler**, so the Linux CI job could not build at all — see finding F6. Because a date
  cannot identify a standard, the gate also requires `__cpp_lib_to_underlying`, the facility actually
  used. Verify both directions:
  - `c++ -std=c++20 -Iinclude -fsyntax-only src/errors.cpp` → must fail with the gate message.
  - Substitute each measured value into the real condition and compile: `202002` rejected, `202100` and
    `202302` accepted. BSD `sed` does not expand `\n` in replacements, so prepend the `#define` rather
    than rewriting the line in place.
- **D6 — Catch2 include dirs are always `-isystem`.** The Makefile prefers pkg-config's
  `catch2-with-main` and rewrites its `-I…` to `-isystem …`; otherwise Apple clang in C++23 mode
  reports Catch2's internal `__COUNTER__` use as `-Wc2y-extensions`, which `-Werror` turns into a
  build failure. Fallback path (`BREW_PREFIX/include`, else `/usr/local`) still links on Debian/Ubuntu
  because their packages install into default search dirs.
- **D7 — Makefile only, no CMake** (blueprint §1). GNU Make 3.81 ships with macOS, so there is no
  `.RECIPEPREFIX`: recipes need real TAB characters, and `build/` + `build/tests` need explicit
  rules because they are order-only prerequisites.

- **D8 — Exceptions stay; `std::expected` is parked, not scheduled** (owner decision, 2026-12-06).
  The throwing error model specified in blueprint §3 stays as written rather than being rewritten to a
  value-based one, and nobody should "modernise" error handling in passing.
  - **The reason originally recorded for this is false.** It said the CI floor's libstdc++ lacks the
    `expected` header; the first CI probe measured `std::expected` **available** on GCC 13.3.0 / libstdc++ 13
    (finding F5). What remains true is the other half: adopting it means changing public signatures, and
    blueprint §3 specifies throwing behaviour.
  - **Answered by the owner on 2026-12-07: it stands** — "we currently stay with exceptions." Availability
    is therefore *not* the reason; what remains is API churn plus blueprint §3 specifying throwing behaviour.
    Treat error handling as settled. Anyone tempted to migrate on the strength of F5 alone should stop:
    `std::expected` being usable is not a request to use it, and such a change would be owner-initiated
    work worthy of its own release, not a drive-by modernisation. "Currently" is the owner's qualifier —
    reopen only if they raise it again.
- **D9 — Public API names frozen; CamelCase types and Qt-style comments stay** (owner decision,
  2026-12-09). Adopting `FORMATTING_GUIDELINES.md` §11.3 for *layout* did not import its naming or
  comment defaults: existing public identifiers are never renamed, new type names use CamelCase, and the
  public API must not mix CamelCase with snake_case type names; Qt-style `///` comments remain where
  applied. Rationale — the public interface is expected to grow (the planned duplicate-file tools), so
  stability and internal consistency outrank conformance to a profile written for another code base.
  Enforced by constraint 7; see also *Code style and formatting*.
  - **Refined later the same day:** PascalCase is acceptable for constants, particularly public ones. It
    authorises no renaming of `kDigestSize` / `kHexDigestSize`; it removes pressure to "correct" them
    toward UPPER_SNAKE or lower_snake, and sets expectations for new constants. Note that D9 as written
    forbids mixing only among *type* names, while this refinement is worded more broadly — see open task 5.
  - **Ruled 2026-12-14 (option 3, plus a fresh-ground clause).** No-mixing is per category, and the `k`
    spelling of constants is a sanctioned exception rather than an accident to be tolerated. The freeze is
    temporary: once the duplicate-file suite is built the owner accepts breaking published names and wants
    D9 enforced generally — retroactively, on any old code incorporated into the new APIs. Constraint 7
    carries the operative rule; this entry records why it reads the way it does.
- **D10 — Braced initialisation applies to copy-initialisation too** (owner ruling, 2026-12-10). Asked
  whether `const bool want_hex = (context.format == OutputFormat::Hex);` should have been written with
  braces, the owner answered yes: "there are many more initializations of variables without initializer list
  syntax". §4.1 of the guidelines words the rule as `{}` versus `()`, which on its letter does not mention
  `= expr`; the owner's reading is authoritative and now governs — a declaration that initialises with `=`
  is a violation, not merely a different spelling.
  - **Excluded from the rule**, because braced form would be wrong or impossible: type aliases (`using
    Digest = std::array<...>`), functions deleted or defaulted with `= delete` / `= default` (§4.3 prefers
    those spellings), and default arguments in declarations.
  - **Enumerator definitions are also excluded, and cannot be included.** Issue #1 (owner review, 2026-12-13)
    asked for `Success { 0 }`; both compilers refuse it — Apple clang: "expected '= constant-expression' or
    end of enumerator definition"; GCC 16: "expected '}' before '{' token". The grammar admits only `=` there,
    so the six constants in `errors.hpp` keep their `=` and the request is declined on syntax, not taste.
  - **This is a fourth pass**, beyond the three §15 separates (format → rename → document). The first three
    never included initialisation style, which is why the gap survived adoption of the profile; it was not
    surfaced when measured either — recorded as a process failure, so the next agent checks declaration style
    explicitly instead of assuming pass 1 covered it.
  - **Pass 4 was incomplete — a fifth pass on 2026-12-13 found 11 more sites** in `include/` and `src/`, so the
    "46 declaration sites" figure above is an upper bound on what was converted, not a census. The sweep
    method was the defect: a pattern matching `= expr` on one line misses declarations that break *before*
    the `=` (`const std::string argument =` at end of line), which is how one survived and was caught only by
    a second, line-final-`=` pattern. Enumerate with both patterns, or the count you report is wrong.
  - Braces reject narrowing and prefer `initializer_list` constructors, so this conversion can change which
    overload is chosen. The `-Werror` build plus the full suite is the safety net; if a braced form ever
    fails to compile, that is information about an ambiguous overload rather than a reason to revert.
  - **That safety net is not identical on both platforms.** Measured 2026-12-13 with minimal probes: a
    **non-constant** `int` initialising `std::size_t` — `int i = 5; std::size_t k { i };` — is rejected by
    Apple clang ("non-constant-expression cannot be narrowed") and **accepted by GCC 16**, which flags only
    the case where the value provably does not fit (`std::size_t k { -1 }`). Both agree that a constant
    expression whose value fits is fine (`std::size_t k { 32 }`, the `kDigestSize` form) and that an explicit
    cast is fine. So write `static_cast<std::size_t>(i)` up front rather than shipping code one CI job
    rejects; both images run on every push, which is the only reason this stayed a latent difference and not
    a red build.
- **D11 — `main` was red in CI for two commits because of one missing include** (found 2026-12-10).
  b2a4362 introduced the destination guards and used `std::filesystem` without including `<filesystem>`;
  Apple clang accepted it on transitive visibility, GCC/libstdc++ did not, so runs #37 and #38 failed while
  every local build was green. Fixed by adding the include — proven causally, not inferred: extracting
  `5b7f505` with `git archive` and adding only that line made `g++-16 -Werror` compile cleanly.
  Two lessons generalise beyond this file. First, a local green build on libc++ is **not** evidence that the
  code compiles; CI's Linux job is the portability check (as *CI* says) and it had been right for two runs.
  Second, nobody noticed because reading CI results was assumed impossible — see *Reading CI results*, which
  is now a supported action. Had anyone looked, "red since b2a4362" would have been visible immediately.
- **D12 — `to_string(const Digest&)` replaced `digest_to_hex_string`, and it cannot live in `std`**
  (owner proposal, 2026-12-10). The owner asked for `std::to_string(digest)` on the reasoning that the
  `to_string` family is a widely recognised convention and that a hex string is the only sensible
  rendering of a digest, so naming the encoding in the function name adds nothing. Both premises hold;
  the spelling does not.
  - **Adding it to `std` is ill-formed.** A program may not declare names in namespace `std` beyond the
    narrow exemptions in [namespace.std], and a user-defined overload for a user-defined type is not one of
    them. That alone settles it — no second argument needed, and an earlier version of this entry offered one
    that was wrong: it claimed such a declaration would be unreachable by ADL. The opposite holds. `Digest`
    is an alias for `std::array` of `std::byte`, so its only associated namespace **is** `std`; had the
    declaration been legal there, ADL would have found it from anywhere.
  - **The legal equivalent, and what it does not buy.** `fingerprint::to_string(const Digest&)` in `crypto.hpp`
    is found unqualified *only* from inside this namespace, by ordinary lookup. It is **not** reachable by ADL:
    measured on 2026-12-12 with a throwaway probe compiled `-fsyntax-only`, an unqualified
    `to_string(digest)` written in the global namespace fails to compile for exactly the reason above —
    associated namespaces of `std::array<std::byte, N>` contain `std` and never `fingerprint`. Callers outside
    must qualify or write `using fingerprint::to_string;`, which is what the tests do. So the convention's name
    recognition carries over, but its lookup convenience does not.
  - **The asymmetry is worth knowing, because it is easy to assume otherwise.** The sibling
    `to_string(ErrorStage)` in `errors.hpp` *is* ADL-findable from anywhere: a scoped enum declared in
    `fingerprint` makes that namespace associated with the type. Same probe, same call shape — it compiles.
    Two overloads of one name in one namespace therefore differ in discoverability purely because of what their
    argument types are.
  - **No compatibility alias.** The owner said "changing it to", and this is pre-1.0 with no external users,
    so `digest_to_hex_string` was removed outright rather than deprecated in place — see constraint 7 for what
    that exception covers, and the historical note in `crypto.hpp` which must not be swept by a rename.
- **D13 — The executable is named `fp`, not `fingerprint`** (owner request, 2026-12-10). The project,
  namespace, include directory and repository keep the long name; only the binary was shortened. Collision
  check: `/usr/bin/env -i PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin command -v fp`
  finds nothing on macOS, so `fp` is not shadowed by a system utility here. That evidence is per-image and
  ages, which is why CI now reports whether `fp` pre-exists on each runner image rather than this file being
  trusted as a permanent answer.
  - **Diagnostics name the program the user actually typed.** Because of the rename, hardcoded `"fingerprint:"`
    prefixes would tell someone who ran `fp` to run `fingerprint -help`. So the invoked basename is resolved
    once in `main()` and threaded through: new public `fingerprint::program_name(char* argv_zero)` plus
    `ErrorContext::program_name`, defaulting to `"fp"`. One definition of the basename logic, not a copy per
    call site.
  - The self-overwrite guard follows the name, since it compares against `argv[0]` rather than a literal —
    renaming cannot silently disable it (see D14 and `tests/test_main_guards.cpp`).
- **D14 — `-o` never replaces an existing file without `-f`, and gains `.sha256` automatically**
  (owner request, 2026-12-10). Previously `-o existing.txt input.txt` silently overwrote `existing.txt`
  with 32 raw bytes and exited 0. Two rules now apply:
  - **Suffix rule:** `-o digest` writes `digest.sha256`; a name already ending in `.sha256` is left alone
    (no doubling), so `-o xyz xyz.txt` yields `xyz.sha256`. The suffix names the algorithm, matching sidecar
    conventions and what `shasum -c` expects. Applied inside `parse_arguments()` so every later check —
    including the identity guards — sees the final path rather than a pre-suffix approximation.
  - **No-clobber:** an existing destination is refused unless `-f` / `--force` is given. The owner's
    placeholder name was `--silent-overwrite`; `-f/--force` won because it matches `rm`, `cp` and `mv`,
    whereas "silent overwrite" describes a behaviour no user reaches for by that name.
  - **Exit code 3 (`OutputError`), not 1.** Deliberate: 1 means the command line was wrong, but here the
    command line was fine and the filesystem refused — the remedy is a flag about intent, not a syntax fix.
    This extends the exit-code contract in README; keep the two in step. Note that the *suite* asserts this as
    non-zero plus message text (see *Test-suite conventions*), because `std::system()` status is not portable;
    the numeric value was confirmed by direct invocation, so do not read the tests as pinning `3`.
  - **Stated limitation:** this is a pre-flight check plus write, so there is a TOCTOU window. `O_EXCL` would
    close it but needs platform-specific open flags, which costs more portability than the race is worth here.
  - With the suffix rule in place, an arbitrary existing file is nearly unreachable from a bare `-o name`
    (only names already ending in `.sha256` are), so the guard covers a residual case. Defense in depth —
    keep both.
- **D15 — One commit's identity metadata names an internal host; history will NOT be rewritten**
  (owner decision, 2026-12-11). Commit `b2a4362` was created on another machine whose git identity was set to
  a university-internal address rather than the GitHub noreply address used by every other commit. The owner
  chose to ask GitHub to purge cached views and explicitly declined rewriting history.
  - **Do not "fix" this.** No force-push of `main`, no moving or re-cutting any tag, no `filter-branch` /
    `filter-repo` run, and no amending of that commit — not in passing, not as cleanup. Rewriting published
    history would break every existing clone (the repository is public and used for teaching) and the owner
    has already weighed and rejected that cost. Raise it again only if they reopen it.
  - **Scope of the leak, measured rather than assumed:** the address appears in commit metadata only — both
    author and committer fields of that one commit. It is absent from every blob in history (`git cat-file`
    over all objects: zero hits) and from every commit message, so no file content or prose carries it. It
    reaches readers through the commit view, the `.patch` / `.diff` endpoints and the commits API; it maps to
    no GitHub account object, so it links to no other identity.
  - **What was asked for, and its limit:** a support request to purge cached views (rendered diffs, search
    indexing). That addresses caches only — the git object stays reachable from `main` and from tags
    `v0.1.5` / `v0.2.0`, which contain that commit. If complete removal is ever wanted it requires rewriting
    history plus the cache purge together; that pairing is why this entry exists, so the two are not confused.
  - **Deliberately not spelled out here.** This file is published and in Doxygen's `INPUT`, so writing the
    literal address would republish exactly what the request asks GitHub to de-emphasise. Identify it by SHA.
    Same rule applies to README, comments and commit messages: reference `b2a4362`, never quote the string.
  - **Prevention:** set a noreply identity per machine before committing anything — `git config user.email`
    in the clone, not globally. This happened once because a second machine was configured with its login
    default; verify it on any new machine before the first commit lands there.
- **D16 — Normalising a path does not make it the same file: reproduce the lookup too**
  (hole found and closed 2026-12-11, after `v0.2.0`). The guards compare
  `std::filesystem::weakly_canonical()` results, which fixed spelling divergence (`./fp` vs `fp`,
  `nest/../x`) — but check 2 still compared the destination against a bare `argv[0]` canonicalised **against
  the working directory**, and a slash-less name was never looked up there: it came from a `$PATH` search.
  Measured, not theorised: image installed as `bin/fpY.sha256`, invoked bare from another directory,
  `fpY.sha256 -f -o <abs>/bin/fpY.sha256 in.txt` → exit 0, no message, an 84 KB executable replaced by 32 raw
  digest bytes.
  - **Fix:** expand a slash-less `argv[0]` across every `$PATH` entry (empty entry = cwd, per POSIX) and
    refuse if the destination matches any candidate. Candidates count on mere existence rather than the
    executable bit — over-refusing costs an error message, under-refusing costs the user their program.
    Implemented with `std::filesystem` plus `getenv("PATH")` only: no platform call, so both CI images behave
    identically and constraint 7 is untouched. A stripped `PATH` degrades to one cwd candidate rather than to
    no check, so the environment cannot disable the guard.
  - **The general lesson:** normalisation resolves *spelling*, not *provenance*. Any check that compares a
    caller-supplied path against something the program obtained by searching (`argv[0]`, `$PATH`, config
    discovery) must reproduce that search before comparing — canonicalising both sides is not enough.
  - **Second lesson, about `-f`:** this survived because check 3 was catching it *by accident* — without
    `-f`, the clobber guard refused and everything looked fine. Whenever an override flag is added to a set of
    safety checks, re-verify each check with the override **active**; one guard's coverage can hide another
    guard's hole. The regression case therefore passes `-f` deliberately.
  - **Evidence:** disabling just the PATH expansion fails exactly 3 assertions in the new case and leaves the
    other 40 cases green — so the test catches this specific defect and nothing else was leaning on it.
    Remaining gap, stated rather than hidden: an `argv[0]` that lies outright (`exec -a unrelated fp …`) is
    not caught; identifying the running image needs `/proc/self/exe` or `_NSGetExecutablePath`. That is
    deliberate subterfuge by the caller, not a mistyped flag.
- **D17 — Anonymising a vendored document changes HEAD, not history** (2026-12-12).
  `docs/FORMATTING_GUIDELINES.md` is the owner's own style profile, measured on a private teaching code base
  and vendored verbatim (`0d61a33`, 2026-12-10 — the day the repository became public). Publication therefore
  exposed identifying content of that other project: its module directory names, class and function names,
  test file names, and one third-party toolkit. The owner asked for such content to be removed where it is
  incidental and anonymised where a rule needs an example to stay readable, then committed and pushed.
  - **What changed.** 61 scripted substitutions — 59 in the profile plus 2 in `Doxyfile` and `.clang-format`,
    whose comments named the sibling profile and a third-party analysis tool. Each pattern was asserted to have
    matched: the script reports unmatched patterns and exits non-zero rather than editing around them.
    Four further tokens fell to a follow-up sweep, two more only to a case-insensitive one (see *Environment
    gotchas*). Identity became role or neutral names (`fraction_t`, `combo_base`, "one algorithmic translation
    unit"); the generic word "corpus" stayed, because it identifies nothing on its own.
  - **What did not.** Every rule, section number, enforcement tag and measurement. Aggregate figures remain
    (~240 files across five modules; 593 Allman vs 47 K&R braces); per-directory breakdowns were dropped,
    since those were the identifying part. Structure was diffed against a backup — code fences 34 → 34,
    headings 63 → 63, `§` references 139 → 140 — because one scripted replacement had silently dropped a
    closing fence and would have corrupted the document without changing any rule text.
  - **A stale provenance statement is a defect.** The header claimed "vendored verbatim … wording is not to be
    edited here", which anonymisation makes false; it now records both dates and that rules and numbering are
    unchanged. `Doxyfile` carried the same claim in its comment on this file and was updated with it, as was
    the header's own description of the companion profile (previously named by a relative `.md` link — an F7-class
    Doxygen hazard as well as an identifying reference).
  - **`docs/HISTORY.md` was left alone, then checked — and is clean.** The handoff that seeded this work
    asserted it still named the private code base. Measured 2026-12-14, it does not: a targeted search for
    that code base's class, file and function names finds nothing, and the apparent hits are substrings of
    ordinary English ("**cia**l" inside *crucial*, "functional components" as prose, "Qt-style" as the
    comment convention this project asked for). The transcript is a dialog about *this* tool. Recorded because
    an inherited, unverified claim had been written into this file as fact — the same failure to verify
    before asserting that F5 and F6 describe elsewhere in the compatibility record.
  - **The exposure this does *not* close.** Anonymising HEAD leaves the original text in every earlier blob of
    the file. Measured: all five sampled tokens are still present in 14 historical versions, and `0d61a33` is
    an ancestor of `origin/main` and contained in tags `v0.1.5`, `v0.2.0`, `v0.2.1` and `v0.2.2`. Anyone can
    read them from GitHub's file history or a `git show` of an older commit. Closing that means rewriting published history,
    which the owner has already weighed and declined once for this same trade-off (D15) — so it is **their call,
    never cleanup to be performed in passing.** Same discipline as D15: refer to these names by category in
    published files, do not quote them.
- **D18 — Contribution control is GitHub's access model, not a provenance rule** (owner clarification,
  2026-12-12). The requirement is that nothing lands except through the registered contributor accounts. It
  was never "only LLM-authored changes may land" — that framing was withdrawn as unenforceable and **must not
  be re-proposed**. Direct pushes are already confined to accounts holding write access, which GitHub grants
  per repository; a fork's pull request is the single inbound path a public repository cannot close (no such
  toggle exists), and it changes nothing until an owner merges — so every commit on `main` is by definition
  owner-sanctioned. Measured 2026-12-12: `/rulesets` answers `[]` anonymously, so no ruleset currently guards
  `main`; branch protection and the collaborator list answer 401 without admin rights and remain unverified,
  as does the count of write-granted accounts (`/contributors` shows only committers — one account today).
  Should stricter control ever be wanted, the lever is a ruleset requiring a pull request before pushing to
  `main` with bypass restricted to admins; that is an owner decision, never an agent default.

## Environment gotchas (macOS especially)

- Homebrew's `catch2*.pc` live in `$(brew --prefix)/share/pkgconfig`, **not** `lib/pkgconfig`;
  `openssl.pc` is in `lib/pkgconfig`. Both dirs are on pkg-config's default search path, so no
  `PKG_CONFIG_PATH` fiddling is required.
- BSD grep has no `-P` and no `\b`/`\s`; use POSIX classes (`[[:space:]]`, `[[:<:]]`).
- zsh globs bare `-?`, so test the help flag as `"$BIN" '-?'`.
- `PIPESTATUS` is bash-only (zsh uses lowercase `pipestatus`) — don't trust pipeline exit codes in
  ad-hoc shell checks; write to a file and check `$?`.
- `/usr/bin/{gcc,g++,cc,c++}` are Apple clang shims. A real GCC is available as `gcc-16`/`g++-16`
  after `brew install gcc`; note that Homebrew's Catch2 static libs were built against libc++, so
  link tests with libstdc++ may fail for ABI reasons — use `g++-16 -fsyntax-only` for portability
  checks.
- Compare digests as **strings**, not by piping: `a=$(./build/fp f)` and
  `b=$(shasum -a 256 f | cut -d' ' -f1)`. Piping the tool's output into `shasum` hashes the 64 hex
  *characters* and reports a mismatch that does not exist. To inspect the exact console bytes use
  `cat -ve` — BSD `cat` has no `-A`.
- `git add` with a list of paths is atomic: one stale pathspec (a directory just renamed away, for
  instance) aborts the whole add and stages nothing. Never silence its stderr, and after amending run
  `git show --stat HEAD` — otherwise a message can claim edits that were never committed.
- **Doxygen parity is now enforced, not assumed.** apt on ubuntu-24.04 ships 1.9.8 while Homebrew here has
  1.18.0, and their Markdown parsers differ enough that identical files passed on macOS and failed four
  different ways on Linux (finding F7 lists them: angle brackets in code spans, relative links to excluded
  files, multi-line spans, Doxygen commands quoted inside code spans). `scripts/setup-dev.sh` therefore pins
  **1.18.0** on Linux via `DOXYGEN_PIN`, and `make docs` prints the version it is using — so if a docs
  failure ever appears locally but not in CI, or vice versa, compare those two lines first.
- **`\ref` cannot target a namespace-scope variable or a type alias — use Markdown backticks.**
  Measured on Doxygen 1.18.0 with a minimal probe: for `inline constexpr std::string_view kA {...}` and
  `using Digest = ...`, both `\ref kA` and `\ref ns::kA` abort with "unable to resolve reference", while
  `` `kA` `` is clean. So document constants and aliases the way the rest of the headers already do —
  backticks, no cross-reference. `@c name` also passes but expects its word on the same line, which comment
  reflow can break; backticks are both correct and what this code base uses.
- **Enumerate every Doxygen warning in one run instead of one per build.** Under `WARN_AS_ERROR = YES` the
  first warning aborts, so fixing a batch costs one full run each. Override it from stdin without touching
  `Doxyfile` (later assignments win) and write output outside the repo:
  `(cat Doxyfile; echo "WARN_AS_ERROR = NO"; echo "OUTPUT_DIRECTORY = /tmp/docsenumerate") | doxygen -`.
  Then run the real `make docs` to confirm the gate itself still passes.
- Under `WARN_AS_ERROR`, Doxygen stops at the **first** warning and its reported line can sit far from the
  construct that caused it (one run blamed a line with no markup at all). Grep for the token named in the
  message rather than trusting the number, and sweep every parsed Markdown file — `AGENTS.md` is read before
  `README.md`, so one error hides everything after it.
- **Keep inline code spans on one line.** GitHub renders a span that wraps across a newline; Doxygen up to
  at least 1.9.x does not — it emits an unclosed tt element and reports the mismatch far from the cause,
  typically "found \</tt\> tag without matching \<tt\>" hundreds of lines later. Check per-line backtick
  parity within each paragraph (cumulative count odd at end of a line = straddling), not whole-file parity.
  A real limitation — though it was **not** what caused F7's third failure; don't stop at the first match.
- A relative Markdown link to a `.md` file that is **not** in `INPUT` (excluded or never added) becomes an
  unresolvable `\ref`: "unable to resolve reference to … for \ref command". Link excluded documents by
  absolute URL, and remember that Doxygen's line numbers can point at prose far from the fragment that
  actually triggered it — grep for the token named in the message rather than trusting the line.
- **A rebuilt binary is not necessarily a rebuilt program.** macOS `make` compares timestamps coarsely, so
  editing a source file and restoring it within the same second leaves its object file considered up to date:
  `make all` relinks stale objects and still reports success. This produced a convincing false result twice —
  correct code tested as broken. After swapping a source back (mutation testing, `git stash`, an editor
  revert), use `make clean`, or `touch` the file with a pause, and confirm by seeing that translation unit's
  compile line in the build log.
- `make format` / `format-check` take their file list from `git ls-files '*.cpp' '*.hpp'`, so **untracked new
  sources are silently skipped**. `git add` them first or they reach CI unformatted while the local gate is
  green.
- Capture `$?` on the line immediately after the command whose exit code matters. After a pipeline it reports
  the *pipeline's* status, not the tool's — one of several ways (with BSD grep's missing `-P` and zsh's
  refusal to word-split unquoted variables) a session reported a passing gate that had not passed.
- `std::filesystem::copy_file` has **no** `copy_permissions` option (that enumerator is Boost's, not the
  standard's). Copy mode bits explicitly with `status()` + `permissions()` when a copy must stay executable.
- **Include what you use — a local build proves nothing about that.** `src/main.cpp` used
  `std::filesystem` in six places and never included `<filesystem>`; on this machine libc++ leaks enough of
  it in transitively to compile, while GCC/libstdc++ reports `'filesystem' in namespace 'std' does not name a
  type` and every later use cascades into "not declared in this scope". That single missing line was the
  whole CI failure for two commits (see D11). The first error in the log is the only one worth reading.
- **`make` does not know about `$(CXX)`.** Switching compilers with `make CXX=g++-16 ...` right after a clang
  build finds every target up to date and does nothing — a green result that measured the previous compiler.
  Run `make clean` between compiler passes, or give each pass its own `BUILD=` directory, and confirm the
  expected compile lines appear in the log.
- Before pushing, build with **both** standard libraries: `make clean && make CXX=clang++ ...` then
  `make clean && make CXX=g++-16 EXTRA_CXXFLAGS=-Werror all`. GCC here is a stand-in for CI's Linux job; if
  Homebrew's libc++-built Catch2 blocks *linking* the test binary with libstdc++, compile every TU at least
  (`build/fp build/tests/*.o`) — that is what catches header-visibility defects.
- **A sweep for forbidden strings must be case-insensitive, and `-q` cannot be used to test one.** Both errors
  produced a confident "clean" while identifying names were still in the file (D17). A form like
  `git grep -qiE PATTERN | head -1 | grep -q .` can never report a hit: the leading `-q` prints nothing, so the
  pipeline looks clean whatever it found. After that was fixed, a case-sensitive sweep reported zero hits while
  the same token sat two lines away written in lower case inside a code span. Capture the output and test it:
  `hits=$(git grep -ilE -- "$token" -- ':!docs/HISTORY.md'); [ -n "$hits" ] && echo "HIT $token -> $hits"`.
  Substring matching manufactures noise as well — `Urn` matches inside "return", `Rational` inside "rationale"
  — so read every hit before "fixing" it. When the sweep guards a publication, run it over tracked files at
  HEAD *and* against history (`git rev-list --all`) if the point is that readers must not find the string.
- **`make docs` can die with `Bus error: 10` over nothing.** Seen twice back to back on a tree whose only
  change was AGENTS prose, then the *same* tree built clean minutes later with no edit in between — and both a
  pristine `git archive HEAD` copy and that copy plus the edited file built fine throughout. So a crash is not
  evidence about content: re-run first, and if it persists isolate with a scratch copy before rewriting
  anything innocent. The Homebrew binary itself was unchanged (symlink mtime Aug 2026), so this was not a
  mid-session upgrade.

## Test-suite conventions (Catch2 v3.16)

- String matchers: include `catch2/matchers/catch_matchers_string.hpp` with angle brackets, then call
  `Catch::Matchers::ContainsSubstring(...)` — plain `Catch::Contains` no longer exists in v3.
- Avoid the most-vexing-parse in helpers: write `std::istringstream stream{std::string(text)};`.
- Filesystem tests use a self-cleaning `TempDir` under `temp_directory_path()/fingerprint-tests/`;
  never write into the repository. That fixture and the whole-file read/write helpers now live in
  `tests/test_support.hpp` (`namespace fingerprint::testing`) — **the single definition**; add new fixtures
  there rather than copying them into a second test file.
- Integration tests that drive the real executable locate it via `$FINGERPRINT_BIN`, falling back to
  `build/fp`; `make test` builds the product under test as well, so they work on a clean tree. They run it
  through `/bin/sh` with an explicit `cd` inside the shell, never by changing the test process's own working
  directory.
- **All shared subprocess plumbing lives in `tests/test_support.hpp`** (`namespace fingerprint::testing`) —
  `program_path`, `shell_quote`, `RunResult`, `run_in`, and `copy_program`. Do not reimplement a runner or a
  quoting helper in a test file: the quoting and the executable lookup are the parts that silently mis-test
  when duplicated.
- **Comparisons against an external reference tool skip, never fail** (added 2026-12-10). SHA-256 results are
  compared byte for byte against whatever the platform actually provides — `sha256sum`, else `shasum -a 256`
  — probed at run time by `reference_sha256_command()`. If neither exists, `test_digest_vs_reference.cpp`
  reports SKIP. A missing system utility is an environment fact, not a regression in this code; failing on it
  would make CI red for reasons nobody can fix from the diff. Note that macOS ships `sha256sum` in `/sbin`,
  not `/usr/bin`, so probe rather than assume a path.
- **Two runs into one scratch directory need distinct output names.** Since `-o` now refuses an existing
  destination (D14), a second invocation reusing the name fails for the wrong reason and looks like a guard
  bug. Likewise, to exercise the identity guards, name files so that the *resolved* destination is the target
  (`-o fpSelf` writes `fpSelf.sha256`, so copy the binary as `fpSelf.sha256`).
- Subprocess cases assert **zero versus non-zero only**. `std::system()` returns an
  implementation-defined status; decoding an exit code would need `<sys/wait.h>` and `WEXITSTATUS`, which is
  not portable here. Check the captured stderr for the message instead, to prove *which* guard fired.
- A test that a bug would not fail is worse than no test. Verify new regression tests by mutation: revert the
  fix, confirm the suite goes red, restore it and confirm green (the guard tests were rewritten once because
  their first version passed against the broken code).
- Keep commas out of `TEST_CASE` names: Catch2 v3 splits a filter on `,`, so filtering such a test from the
  command line silently runs nothing (`No test cases matched`).
- Digest expectations are canonical NIST vectors (empty input, `"abc"`, one million `'a'`s) — keep
  them byte-exact rather than copying whatever OpenSSL prints.

## CI (`.github/workflows/ci.yml`)

Matrix: `ubuntu-24.04` + `g++`/libstdc++, and `macos-15` + Apple clang/libc++. Steps: dependency
script → `-Werror` build → unit tests → end-to-end digest compared against the platform's own
`sha256sum` / `shasum -a 256` → docs. The runners are **older than the local dev toolchains** — measured
on 2026-12-06: ubuntu-24.04 has GCC 13.3.0, macos-15 has Apple clang 17.0.0 (local is Apple clang 21 and
Homebrew clang 23 / GCC 16). So CI is the portability check, not a copy of the laptop; if an older
libstdc++ surfaces a new warning, fix forward rather than relaxing `-Werror`.

**A green probe does not mean a green build.** `scripts/probe-cxx23.sh` compiles its own snippets and never
includes project headers, so it cannot see the language gate or anything else in `include/`. Finding F6 is
exactly that case: all `required` features probed fine on GCC 13 while no translation unit could compile.

**Doxygen on Linux CI is pinned to 1.18.0** by `scripts/setup-dev.sh` (apt's 1.9.8 parses Markdown
differently — finding F7) and cached under `doxygen-1.18.0-linux-<arch>`, so the ~115 MB archive is fetched
once per key rather than per run. When bumping it, keep `DOXYGEN_PIN`, the note in `Makefile` and F7 aligned.

**`.github/workflows/docs.yml` builds and publishes `doc/html` to GitHub Pages** via
`actions/upload-pages-artifact` + `actions/deploy-pages`, **on every push to `main`** plus manual dispatch.
Pages source has been **GitHub Actions** since 2026-12-12, which is what makes a push trigger safe; while the
setting read *Deploy from a branch* the same trigger lost the race every other time and was withheld rather
than leaving red on `main`. The history below explains why this file is emphatic about probing. One Linux job, not the CI matrix: publishing produces one site,
and building it with the same pinned Doxygen as the gate means students read output from a parser the
repository has actually verified.

**A green Pages deploy does not mean your content is what is served.** Measured on 2026-12-11: `docs.yml`
ran green, `deploy-pages` reported success, GitHub's own "pages build and deployment" run was green — and the
URL still served a **Jekyll-rendered README** instead of the Doxygen site. Evidence that settles it in ten
seconds, neither of which is the deploy status:

```console
$ curl -s https://<user>.github.io/fingerprint/ | grep -o '<meta name="generator"[^>]*>'
  <meta name="generator" content="Jekyll v3.10.0" />   # not Doxygen → wrong pipeline is serving
$ curl -s -o /dev/null -w '%{http_code}\n' https://<user>.github.io/fingerprint/annotated.html
  404                                                  # a real page in doc/html, absent from the site
```

The root URL returning **200 with correct-looking content is not evidence** — GitHub's branch-based build
renders `README.md` into an `index.html` that looks plausible. Probe a *sub-page* and read the generator tag.
Two related traps found while diagnosing it: GitHub Pages **ignores query strings in cache keys**, so
`?cb=12345` does not bypass anything, and negative lookups are cached — an `age:` header near 1300 on a 404
means you are being served a stale miss recorded before the deploy, which is why probing files that were never
requested before is the honest test. **While Pages built from a branch rather than from Actions, closing this
was outside every agent's reach** — and do not be misled by an occasional success, which happened here: on one push
`deploy-pages` won the race and the site genuinely served `Doxygen 1.18.0` with every sub-page returning 200;
on the very next push it lost, run #4 failed outright, and the URL was Jekyll again minutes later. So neither
a green `Docs` run nor a correct-looking live page was durable evidence while the branch pipeline existed — it
rebuilt on every push to `main` and overwrote whatever Actions published. The remedy was one setting (Pages →
Source → *GitHub Actions*), applied by the owner on 2026-12-12.

**Closed 2026-12-12, verified by probe rather than by deploy status.** `Docs` run #5 on `a1a07bf` published the
doc set: the root generator reads `Doxygen 1.18.0`, and `annotated.html`, `search/search.js`, `md_AGENTS.html`
and `md_docs_2CPP23-COMPATIBILITY.html` all answer 200 at `age: 0`. No "pages build and deployment" run
appeared for that push, so the branch pipeline is gone and the race cannot recur while the setting stays on
GitHub Actions. README now carries the URL. Keep probing after future deploys regardless — this record was
fooled once by a green run plus a plausible-looking root page.

**A failed `Docs` run does not take the site down, and a correct-looking site is therefore not evidence that
the latest push was published.** Measured on 2026-12-12: `Docs` #5 succeeded and put Doxygen live; the very next
push's `Docs` #6 failed with `No artifacts named "github-pages" were found for this workflow run` from
`deploy-pages`, while every probe still returned `Doxygen 1.18.0` at `age: 0`. Those probes were reading run #5's
artifact — the deployment simply never replaced it. So after any push, check that **that push's** `Docs` run
turned green; probing content alone cannot tell a fresh success from an unchanged stale one.

The failure was not about content: identical steps had succeeded minutes earlier on the same workflow file, and
the annotation text is GitHub's own "…Is githubstatus.com reporting issues with Pages or Actions? Please re-run"
wording. Treat `No artifacts named "github-pages"` as an artifact-store or API hiccup first — re-run before
suspecting the workflow. If it recurs on a fresh commit, then suspect the `upload-pages-artifact@v5` /
`deploy-pages@v5` pairing instead.

Two consequences for anyone verifying the published site:

- **Generated filenames differ between Doxygen builds of the same version.** Homebrew's 1.18.0 here emits
  `md__a_g_e_n_t_s.html`; CI's pinned 1.18.0 archive emits `md_AGENTS.html`. Same reported version, different
  markdown page names — so never conclude from a local build that a live URL is broken (or vice versa), and
  prefer linking stable pages (`index.html`, `annotated.html`, `classes.html`) over generated ones.
- **`make docs` does not clean `doc/html`.** Stale pages survive Doxygen upgrades, so the local tree can hold
  pages the current version would not generate — including pages built from files that exist only locally,
  since Doxygen reads `docs/` without consulting `.gitignore`. The published site is built from a git
  checkout, so it cannot contain them; verify against the live URL rather than assuming either way.

**Releases** are annotated tags, and **the newest tag is the current release**. Ask git rather than this
file: `git describe --tags --abbrev=0` for the local answer, `git ls-remote --tags origin` for what is
actually published. Deliberately no "current version" sentence lives here — any such claim goes stale the
moment a tag is cut, and an agent that trusts it over git repeats the `v0.1.0` mistake. Cut tags as
annotated (`git tag -a`) and push them with the branch; if the branch has not moved, push the tag on its
own (`git push origin <tag>`), since `--follow-tags` carries nothing then. Do not re-tag: moving a
published tag rewrites history for anyone who has already cloned it.

History of the tags, as past-tense fact (this part does not rot). Only the two instructive ones are
listed; **every tag carries a full annotation, and that is where release history lives** — read it with
`git tag -n99` or `git show <tag>`. Do not extend the list below per release: a second copy of what git
already stores is exactly the duplication this section was rewritten to remove.

- **`v0.1.0`** — cut 2026-12-06, and **not a clean release**: its commit's Linux job could not compile at
  all (finding F6), while "green" meant green *locally*. Kept as evidence of how that happened; it is not
  a usable baseline.
- **`v0.1.1`** — cut 2026-12-07 at `f9bea88`, the first release taken from a CI-green tree, so every later
  tag inherits its baseline. The owner's green report names `f7ff94e`; the two commits between them touch
  only documentation and a cache step in the weekly workflow — no source, headers, tests, `Makefile` or
  `Doxyfile` — so the buildable artifact is the one CI verified.

## Open tasks

1. **Unmeasured floors still claimed in prose:** libstdc++ `>= 15` for `std::print` (only "> 13" is measured)
   and the exact GCC release that adds deducing `this` / `flat_map`. Close them from a future probe run on
   a newer runner rather than from release notes — that is how F1 and F3 went wrong.
2. **Settle whether the Doxygen cache ever saves.** Reported by the owner on 2026-12-07:
   `Cache not found for input keys: doxygen-1.18.0-linux-X64` after 0 s — a miss, so the ~115 MB cost is
   still unmeasured. The key and path are *not* the problem: `$DOXYGEN_PREFIX` in `scripts/setup-dev.sh`
   (`$HOME/.local/opt/doxygen-1.18.0`) and `${{ runner.home }}/.local/opt/doxygen-1.18.0` in
   `.github/workflows/ci.yml` resolve to the same directory, checked locally. What is unknown is whether a
   save has happened yet, and two facts make an early miss expected rather than alarming: the cache step and
   the pin arrived in the *same* commit (`f7ff94e`), so no run predating it could have saved; and GitHub
   never serves a cache to the run that wrote it, so the first successful Linux job with the step must miss
   and only a later one can hit.

   **How to read this without hunting for wording:** `install_pinned_doxygen()` prints
   `installing doxygen 1.18.0 from the upstream release` *only when* `$DOXYGEN_PREFIX/bin/doxygen` is
   missing, so in any Linux job's "Install and verify dependencies" step that line absent means the cache
   restored it (a hit), while its presence on every run means saves are not happening and 115 MB is paid
   per run. If it turns out to be the latter, the fix belongs in the workflow rather than in prose: check
   whether `actions/cache` reports a save at job end, and only then consider `restore-keys` or a different
   path — do not add build logic to `setup-dev.sh` to work around a caching problem.
4. **Watch whether the runner images catch up with the local formatter.** `make format-check` is
   deliberately local-only for now (see *Code style and formatting*). The weekly C++23 health check reports
   what each image offers into its job summary, so read that instead of guessing: when ubuntu-24.04 offers
   clang-format 23.x **and** macos-15 has a pinned one available, add `make format-check` to
   `.github/workflows/ci.yml`. Until then an unpinned check would let CI and local disagree about what
   "formatted" means — finding F7 with a different instrument.
5. *(closed 2026-12-14: the owner ruled option 3 — per-category consistency, with the `k`-prefixed
   constant form as a sanctioned exception — and added a fresh-ground clause allowing published names to
   break once the suite tools land. See D9 and constraint 7. Number kept so older references resolve.)*
6. **Follow up the GitHub cache-purge request for `b2a4362`** (opened 2026-12-11; the owner chose this route
   over rewriting, see D15). Record any reply and its outcome under D15 — and only there. A non-reply or a
   partial purge is **not** licence to rewrite history: that remains owner-initiated work.
7. *(closed 2026-12-12 — Pages source switched to GitHub Actions by the owner, push trigger restored,
   deployment verified by probe; evidence under **CI**. Number kept so older references still resolve.)*
8. *(closed 2026-12-14. `docs/HISTORY.md` was verified clean — the claim that it named the private code
   base was inherited unverified and is retracted under D17. The pre-anonymisation blobs of
   `docs/FORMATTING_GUIDELINES.md` are to be left as they are: the owner's reasoning is that the directory
   names come from another of their own projects, published publicly, and that the D15 hostname is commit
   metadata rather than a security exposure — measured here as one commit, author and committer fields
   only, zero content hits, and an NXDOMAIN for the host. Do not rewrite history for either.)*

**Reading CI results.** The repository has been **public since 2026-12-10**, which changes what an agent can
verify alone: unauthenticated `GET`s against the REST API answer `200` (measured, not assumed).

| Endpoint | Unauthenticated? | Gives you |
|---|---|---|
| `/repos/OWNER/REPO` | yes | repository visibility (`private`) and the live **About** text in `description` |
| `/repos/…/actions/runs` | yes | run number, status, conclusion, `head_sha`, commit subject |
| `/repos/…/commits/<sha>/check-runs` | yes | per matrix job conclusion + annotation count |
| `/repos/…/check-runs/<id>/annotations` | yes | the failure text, e.g. "Process completed with exit code 2." |
| `/repos/…/actions/runs/<id>/jobs` | **no — 404** | step-by-step results |
| `/repos/…/actions/runs/<id>/logs` | **no — 403** | the actual build log |

So an agent can answer "is `main` red, and on which commit?" without troubling the owner, and should check
after pushing rather than assuming. Step-level detail still needs the owner (or a token, which constraint 3
does not authorise fetching for this). Two cautions that survive the change: check **which commit a run
tested** before believing it — `workflow_dispatch` runs the default branch as it stood when the button was
pressed, so a red run can predate the fix; and an annotation's message is often just "Process completed with
exit code 2.", which names neither file nor cause. Reproduce locally instead of guessing from that: extract
the tested commit with `git archive <sha> | tar -x -C <scratch>` and build it there, which keeps the working
tree untouched and answers the question in about a second — that is how D11's root cause was found.

Closed: finding F3 (measured CI evidence, 2026-12-06; verbatim reports kept in `docs/probes/`). Findings F6
and F7 — on **2026-12-07 CI went fully green** on both matrix jobs after the language-gate fix and the
Doxygen pin; runs #1–#21 were red for those two reasons, never because of a defect in the code. Tagged as
`v0.1.1` on 2026-12-07 (see *Releases* above); `v0.1.0` predates the gate fix and is not a clean release.
Also closed 2026-12-07 by the owner: whether D8 still stands — exceptions stay. Closed 2026-12-12: open task 7,
API documentation published to GitHub Pages; see **CI** for the probe evidence and why deploy status alone was
never sufficient.
