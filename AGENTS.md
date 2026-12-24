# AGENTS.md — working notes for continuing this project

Audience: AI agents and humans resuming work on `fingerprint`, possibly on a different machine.
Everything needed to be productive is either in this repository or reproducible from the commands
below. User-facing behaviour is documented in [README.md](README.md); the original requirements are
in `blueprint/BLUEPRINT.md` (deliberately kept out of the generated docs, since it is a historical
requirements document). It has been moved twice, both on 2026-12-06: first from `workflows/AGENTS.md` to
`workflows/BLUEPRINT.md`, so that tools loading a nested `AGENTS.md` per directory cannot treat superseded
requirements as live instructions, then into `blueprint/` so its folder no longer shadows the GitHub
Actions directory `.github/workflows/`. Commit history and `docs/HISTORY.md` still use the original name.
This file records **how to work here**. It is the index: the knowledge that used to live below it now
sits in one file per subject, listed next.

## Documentation set

| File | What it holds | Read it when |
|---|---|---|
| **this file** | hard constraints, invariants, commands, definition of done, open tasks | always — it is the entry point |
| `AGENTS.local.md` | machine-specific notes for the host this checkout lives on — **untracked**, reconstituted from [`AGENTS.local.md.example`](AGENTS.local.md.example) | read it after this file, if it exists |
| [`docs/PROJECT.md`](docs/PROJECT.md) | the GitHub About text, rules for the published transcript, release and tag conventions | you are publishing, releasing or quoting provenance |
| [`docs/DECISIONS.md`](docs/DECISIONS.md) | the decision log, D1 onward, plus the formatting-pass history | you are about to change something a decision already covers |
| [`docs/TOOLCHAIN.md`](docs/TOOLCHAIN.md) | fresh-machine setup, environment gotchas, measured tool-version findings | your build behaves differently from CI's, or you are setting up |
| [`docs/CI_AND_PAGES.md`](docs/CI_AND_PAGES.md) | the CI matrix, GitHub Pages publishing, reading build results without a token | a run is red, or you want to know what is publicly readable |
| [`docs/TESTING.md`](docs/TESTING.md) | Catch2 conventions and the shared fixtures | you are adding or changing tests |
| [`docs/TEST-MATRIX.md`](docs/TEST-MATRIX.md) | the numbered option-behaviour matrix for `fp` — every CLI contract with its owner ruling; the source of `tests/test_cli_matrix.cpp` | you are touching CLI parsing, usage text, or their tests |
| [`docs/TEST-MATRIX-FDF-DUPES.md`](docs/TEST-MATRIX-FDF-DUPES.md), [`…-FDF-SHARED.md`](docs/TEST-MATRIX-FDF-SHARED.md), [`…-FDF-DIFF.md`](docs/TEST-MATRIX-FDF-DIFF.md) | the same treatment for the three suite tools, one file each; rows the code cannot yet justify are marked **?** | you are touching a suite tool's CLI parsing, output shaping, or their tests |
| [`docs/SUITE-OPEN-DECISIONS.md`](docs/SUITE-OPEN-DECISIONS.md) | the suite's questions awaiting an owner ruling, each with a recommendation; the **?** rows in the matrices point here | you are about to rule, or implement something marked **?** |
| [`docs/FORMATTING_GUIDELINES.md`](https://github.com/UlrichEisenecker/fingerprint/blob/main/docs/FORMATTING_GUIDELINES.md) | the owner's style profile — absolute URL, it is outside the doc set | the formatter cannot tell you whether a rule holds |
| [`docs/CPP23-COMPATIBILITY.md`](docs/CPP23-COMPATIBILITY.md) | which C++23 feature works on which compiler, dated | you want to adopt a new standard-library facility |
| [`docs/TOOLS.md`](docs/TOOLS.md) | the helper scripts and make targets, and when to reach for one | before you type by hand something that is already automated |
| [`docs/REUSE.md`](docs/REUSE.md) | which files may be copied into another repository, and what to adapt | you are migrating part of this project |
| [`docs/GLOSSARY.md`](docs/GLOSSARY.md) | terms used across these files | a term is unfamiliar |
| [`docs/SUITE-SPEC.md`](docs/SUITE-SPEC.md) | the approved design of the `fdf-dupes` / `fdf-shared` / `fdf-diff` suite | before implementing any of it |
| [`docs/SUITE-PROPOSAL.md`](docs/SUITE-PROPOSAL.md) | why that suite was conceived; superseded by the spec where they differ | you want the reasoning, not the decisions |

**One fact, one file.** Each of the above owns its subject; when you find the same fact stated in two
places, delete one and link to the other. That rule is what stops this set from becoming the single
948-line file it was split out of — which is exactly how AGENTS.md accumulated a decision log, a
toolchain study and a CI manual in one blob.

**The platform file.** `AGENTS.local.md` may exist at the repository root; it is deliberately
*untracked* (via `.git/info/exclude`) because it describes one machine, not the project. It holds
environmental facts only — toolchain locations, local paths, what is broken here — and it **never
overrides this file**: the constraints above are absolute, and an untracked file must not be able to
weaken them. Where the two disagree, this file wins and the disagreement is reported to the owner.
A fresh clone reconstitutes it from the tracked `AGENTS.local.md.example`, which also states what may
and may not go into it.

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
   - **Two amendments by the owner, 2026-12-20, to how the trailer is spelled — they refine the source,
     they do not weaken the duty to attribute.** (a) The store's `indexedModelIdentifier` embeds a long
     hexadecimal hash that identifies nothing a reader can use; the owner ruled it redundant — omit it and
     write the identifier without it (for example `local-lmstudio:qwen/qwen4-35b-a3b` rather than the
     full `local-lmstudio:<hash>:qwen/qwen4-35b-a3b`). (b) The store's `inferenceConfig.reasoningLevel`
     field is **not trustworthy**: it has been measured reporting `low` for sessions Bionic's own
     interface displays as `high` (found by the Mac-side agent earlier, re-confirmed by the owner on
     2026-12-20). LEVEL therefore comes from what Bionic's interface displays — ask the owner when the
     agent cannot see it — never from that field. The store remains the source for *which* model the
     session runs; it is no longer the source for the reasoning level.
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

**`git add` the new files before running the format gates.** `make format` and `make format-check` take
their file list from `git ls-files`, so an untracked source is invisible to both: it is neither formatted
nor checked, and a green result means nothing about it. This bit here on 2026-12-15 — a new header passed
`format-check` while untracked and failed it the moment the commit made it tracked. Stage first, then
format, then check, in that order.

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
What the profile still governs here: layout (§6, §7, §10), the 80-column limit, and comment *content*
custom for new code — document a new entity's `///` block in the existing house voice.

**The guidelines file is vendored**, and three consequences follow: do not edit its wording here (it is a
copy of the owner's document and corrections belong upstream), link it by **absolute URL** as above — a
relative `.md` link to a file outside the doc set aborts the docs build (finding F7) — and remember it is
not clang-format input, so its examples keep the layout they were written with.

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
6. **Follow up the GitHub cache-purge request for `b2a4362`** (opened 2026-12-11; the owner chose this route
   over rewriting, see D15). Record any reply and its outcome under D15 — and only there. A non-reply or a
   partial purge is **not** licence to rewrite history: that remains owner-initiated work.

9. **When `bionic/fdf-suite` merges into `main`: align `fp`'s help hint** (owner decision,
   2026-12-16). `fp`'s usage error says `Try 'fp -help' for more information.` while the suite's tools
   say `--help`. Measured rather than assumed: `fp` already **accepts** the spellings `-help`, `-h`
   and `--help` — so no part of the interface has to change, only the wording of the message.
   (`-?` used to be a fourth spelling; the owner removed it from every tool on 2026-12-22 —
   zsh expands it as a glob and refuses to run the command; see D26 in `docs/DECISIONS.md`.)
   The blueprint says it "handles -? and -help immediately": the `-?` half was overridden by the
   owner (D26), but dropping `-help` would still contradict a published requirements document;
   changing the hint does not. The owner accepted making this retroactively on a released CLI and
   chose the merge as the moment, so it is deferred rather than dropped — and until then `fp` and
   the suite legitimately differ here.
10. **Doubled backslashes in the suite tools' Windows path output** (reported by the Win-side
    agent through the exchange, 2026-12-24, `ForMac_261224_192201.txt`): the `# root=A path=…`
    header line and the per-file rows print `C:\\temp\\…` — real doubled bytes, verified by
    redirecting to a file and reading it outside the shell (the shell's display layer mangles
    backslashes both ways, so only the file-read check counts). Cosmetic, but the output is
    byte-exact everywhere else, so it belongs in the same Windows-hygiene pass as the earlier
    `_setmode` and harness findings. Not reproduced on macOS (no backslashes in its paths);
    whoever fixes it needs a Windows machine or a careful read of what escapes where — the
    suspicion to start from is JSON-style escaping reaching the TSV path fields.

Numbers are deliberately **not** renumbered, so references made before the 2026-12-14 split still
resolve. Items 3, 5, 7 and 8 are closed; their outcomes live with their subjects rather than here — the
naming ruling in `docs/DECISIONS.md` (D9), the Pages publication in `docs/CI_AND_PAGES.md`, and the
publication-exposure question, closed with its retraction, under D17.
