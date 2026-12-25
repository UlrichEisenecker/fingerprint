# Toolchain, environment and portability knowledge

<!-- Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.
     Reusable: YES. The failure modes, the measurement method and the verification recipes travel well
     into another repository. Adapt before use: the clone URL and owner handle under "Start here", every
     tool version quoted below, and each dated measurement — those are observations about a particular
     machine at a particular moment, not laws. Re-verify before trusting any of them.
     Last verified: 2026-12-17 (Windows section added). -->

Documentation set introduced by [`AGENTS.md`](../AGENTS.md); that file is the index. Moved here from
`AGENTS.md` on 2026-12-14.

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
- **Code behind `#if defined(__linux__)` is invisible to every build you can run here, and CI is not a
  formality for it — it is the only compiler.** Found 2026-12-15 in the suite's identity module: two
  helpers were called only from the macOS branch, so on Linux they were defined but unused, and
  `-Werror=unused-function` made that a build failure. Local Apple clang, local g++-16 and the local
  full gate run all passed, because `__linux__` is false here and the branch never compiled. Two rules
  follow. Define platform-specific helpers under the same `#if` as their only caller, so a platform
  never compiles dead code; and when you add a conditional platform branch, expect CI to find the first
  real defect in it — a green local run says nothing about the other half.
- **`__unix__` is not defined by Apple clang.** Verified 2026-12-15 against the compiler's own macro
  table: this toolchain defines `__APPLE__` and nothing matching `__unix`. A test guarded by
  `defined(__unix__)` therefore vanishes locally and runs on the Linux image, so local and CI silently
  disagree about what is covered. Probe availability with `__has_include` instead of guessing from a
  platform macro.
- **A failed CI run tells you almost nothing until you open the job.** GitHub's annotation said only
  "Process completed with exit code 2" for a compile error, and the run log needs a token this
  repository does not use. Ask the owner for the failing step's output rather than editing on a guess:
  the two plausible causes there — a glibc declaration problem and a failing assertion — needed very
  different fixes, and the real one was neither.


## Windows (owner's PC; first measured 2026-12-17)

Windows 11 Pro; MinGW-w64 GCC **14.2.0** (ucrt-posix-seh) and clang **19.1.7**; CMake **3.31.5**,
Ninja **1.12.1**; no `make`, no `pkg-config`. Catch2 **3.8.0** ships as a CMake package; OpenSSL
**4.1.1** full (Dev) install. Both compilers are above the CI floor (GCC 13 / clang 18), so no
toolchain update was needed.

- **Build with CMake, not Make.** `CMakeLists.txt` at the repository root is the Windows path
  (route-3 decision: `fdfcore` + the three suite tools by default; the released `fp` CLI and both
  Catch2 test binaries join with `-DFINGERPRINT_BUILD_FULL=ON`, because Catch2 is a Windows-side
  dependency a plain suite build should not be forced to find). `make` remains the canonical
  build on Unix; the CMake file must stay generic — machine-specific paths belong outside the repo.
  The full recipe that works here, measured 2026-12-19:

  ```console
  cmake -G Ninja -S . -B build-win \
    -DCMAKE_CXX_COMPILER=C:/mingw64/bin/g++.exe -DCMAKE_BUILD_TYPE=Release \
    -DFINGERPRINT_BUILD_FULL=ON \
    -DCMAKE_PREFIX_PATH="C:/Program Files (x86)/Catch2" \
    -C C:/Repositories/openssl_init.cmake
  cmake --build build-win
  ctest --test-dir build-win
  ```

  `ctest` sets the tool-path environment overrides (`FDF_DUPES_BIN` and friends) from the
  generator expressions in `CMakeLists.txt`, so the CLI integration tests find the binaries this
  build produced; running the test executables directly needs those variables set by hand, or the
  harness falls back to the Makefile's `build/` layout and fails.
- **The OpenSSL full install is MSVC-shaped**: import libraries in `lib\VC\x64\MD\` (`libcrypto.lib`,
  `libssl.lib`), runtime DLLs (`libcrypto-4-x64.dll`) in `bin\`. CMake's FindOpenSSL MinGW branch
  searches only `lib/MinGW`, `lib` and `lib64` — and *overwrites* a preset `OPENSSL_CRYPTO_LIBRARY`
  hint with its own (empty) result. The working recipe is an initial-cache file (`cmake -C …`) that
  presets `LIB_EAY`/`SSL_EAY` to those import libraries; GNU ld links MSVC COFF import libs fine.
  Keep such a file outside the repository (it holds machine paths).
- **`lstat` does not exist on MinGW-w64** although `<sys/stat.h>` does — finding F8 in
  [`CPP23-COMPATIBILITY.md`](CPP23-COMPATIBILITY.md). That is the documented exception to the
  "`__has_include` over platform macros" rule above: the header probe alone lies about the symbol.
  The test suite now probes identity support and skips where it is absent, so the identity cases
  run on POSIX and skip here rather than failing for an environment reason.
- **Text-mode stdout translates `\n` into `\r\n` on Windows — and the byte-exactness contracts
  forbid it.** Measured 2026-12-19: `fp`'s console digest and every line of a redirected `fdf-*`
  report arrived with a carriage return, breaking the §8/invariant-2 byte contracts and the tests
  that compare them. The fix is `_setmode(_fileno(stdout), _O_BINARY)` at the top of each `main()`
  (fp and all three suite tools), guarded by `_WIN32`; on POSIX it changes nothing. Any new tool
  that writes the byte-exact output must carry the same line.
- **`std::system()` runs `cmd.exe` on Windows, not `/bin/sh`** — so the test harnesses' POSIX
  command strings (`./prog`, single-quoted words, `&&`) do not survive it: single quotes are
  literal characters to cmd.exe, and `./prog` is not an executable form there. The harnesses now
  route the line through `sh -c` on Windows (Git for Windows ships `sh` on the PATH) and convert
  path separators to forward slashes, because measured: backslash paths do not survive the
  cmd.exe→sh chain (`C:\tmp\x` arrived as `C:tmpx`) while forward-slash paths do, unquoted and
  untouched. Unix and the CI images are unaffected — the branches are `_WIN32`-only.
- **The MinGW CRT silently mangles or refuses exotic file names.** Measured 2026-12-19: a tab in
  a file name becomes a space at creation (so two "tab-named" files collapse into one and the
  duplicate pair never forms); a quote in a name is refused outright — the stream reports success
  and no file appears. Tests whose premise needs such a name probe for it and skip or degrade,
  never fail. Related: `copy_file` with `overwrite_existing` reports "File exists" and copies
  nothing (the `Scratch::overwrite_copy` helper removes the destination first instead).
- **Symlink creation needs developer mode or admin** on Windows ("Function not implemented"
  without it). The walk/funnel/identity/output tests that need one probe with the `error_code`
  overload and `SKIP` where the platform refuses — the same capability pattern as the hard-link
  identity cases, and an environment fact rather than a regression (TESTING.md).
- **git-over-SSH on Windows depends on the session context, not on the network.** Measured
  2026-12-17/18 across three contexts on the same machine, same key, same repository:

  | Context | Authentication | Bulk transfer (fetch/push) |
  |---|---|---|
  | local desktop session (`powershell ← Bionic.exe ← explorer.exe`) | ok | **ok** — fetch 2.9 s, push 3.7 s |
  | sshd-spawned shell (remote control from another machine) | ok | **stalls** — hangs after `Server accepts key` |
  | macOS side | ok | ok |

  The stall is therefore a property of the sshd-spawned session, not of the network, the key or
  the git installation. Two theories were tested and rejected: a port-22 middlebox (GitHub's
  SSH-over-443 endpoint, `ssh.github.com:443`, stalls identically) and key/agent scope
  (`ssh-add -l` lists the key and `Server accepts key` appears in the failing context too, so
  authentication completes and the stall is after it). An unencrypted key would not help for the
  same reason. **Consequence:** on Windows, run git from a local session — the agent working on
  that machine does so natively. Do not drive git-over-SSH there through an sshd-spawned shell;
  use the local agent, or fetch over HTTPS if a remote shell genuinely must.
- **PowerShell 5.1 traps** that cost real debugging time here: no `&&` (use `;`); `>` and
  `Set-Content` write UTF-16 unless told otherwise (`-Encoding ascii`); `Start-Process
  -RedirectStandardInput NUL` is rejected; empty-string native arguments are silently dropped;
  a command killed on timeout leaves orphan `ssh`/`git` processes that hold locks and make the
  *next* attempt fail — after any timeout, check `Get-Process git,ssh`, kill the orphans, and
  retry before believing a hang is real.
- **Two credential-store traps, measured 2026-12-18 on Git 2.56.1.windows.2** — kept because they
  will bite again whoever next needs headless HTTPS auth on Windows:
  1. `git credential-store` parses **only LF-terminated** credential files. A line ending CRLF
     matches *nothing, silently*; the identical line with LF matches. Half a debugging cycle went
     into a file that looked correct and simply was not read.
  2. The GCM vault (`wincredman`) **cannot be written from sshd-spawned sessions** — the same
     logon-session limitation that hides the ssh-agent from service-spawned processes. `cmdkey`
     reports it as "cannot store credentials from this logon session". The headless workaround is
     a repo-local `credential.helper store` pointing at an LF-only file.

  A fine-grained token scoped to this repository was stored this way on 2026-12-18 to prove the
  write path (verified with a throwaway branch, since deleted). It was **revoked the same day**
  once the session-context finding above removed the need for it; the credential file and the
  helper configuration were removed with it. Nothing credential-bearing is left on that machine.

## Remote desktop into the owner's Windows PC (settled 2026-12-19)

Findings from that evening; **corrected 2026-12-20 at the owner's account** — the second one
was recorded as a cause and never measured as one:

- **A Windows account whose `PrincipalSource` is `MicrosoftAccount` cannot be trusted for RDP
  from a non-Windows client.** Measured on 2026-12-18/19: with NLA on (CredSSP) the client's
  `MicrosoftAccount\<e-mail>` identity was refused in a loop despite a reachable login endpoint
  and the Windows-Hello-only toggle being off; with NLA off (NTLM) the local name was refused
  because the SAM hash was stale. Converting the account to a **local** account
  (Settings → Accounts → *Sign in with a local account instead*) made it work, with NLA left
  **on**. This is the verified fix and the only one: it is the change after which the
  connection succeeded. A dedicated local standard-user account is a sound fallback and costs
  nothing.
- **(Unverified, recorded 2026-12-19, downgraded 2026-12-20.)** The Mac's Windows App kept
  offering the old `MicrosoftAccount\…` username during the troubleshooting and reported its
  own `0x1f07` ("credentials were not provided in time") for what the server log showed was a
  wrong identity. A client-side purge of the staged user entries (delete every user entry, quit
  the app completely so the cache is released) was tried **alongside** the server-side
  conversion and was never isolated as a variable: the owner's account is that the caching
  problem disappeared with the conversion and was never reproduced afterwards, so whether the
  purge was necessary, sufficient, or irrelevant is **unknown**. It remains a cheap first step
  if a client ever keeps offering a stale identity after the server's account changed — but do
  not quote the 2026-12-19 wording ("must be purged") as a measured finding; it was an
  inference from two changes landing in the same window.

Diagnosis method worth reusing: read the server's `Security` log for event **4625** (failed
logon) and look at the `Konto` field — it names the identity the client actually sent. That one
line separated "the path is broken", "the credential is wrong" and "the client is sending the
wrong identity", which no amount of client-side guessing could. `Microsoft-Windows-
TerminalServices-RemoteConnectionManager/Operational` event 261 likewise proves arrival when a
client claims it never connected.

## Measured on real data — 2.2 TiB archive, 649,974 entries (2026-12-16)

`fdf-dupes` over a 2.2 TiB archive on local APFS, twice, differing only in the head-probe window:

| Head-probe window | Wall time | Probe bytes | Files hashed in full |
|---|---|---|---|
| 4 MiB (the default) | 518 s | 473 GiB | 232,179 |
| 512 KiB | 428 s | 356 GiB | 232,323 |

Both runs produced **identical reports**; the window changes cost, never conclusions, which is now
tested rather than asserted. The archive held 232,146 duplicate files across 86,776 distinct contents,
of which 166.7 GiB was reclaimable keeping one copy of each.

Two conclusions, and the first contradicts an obvious guess:

- **The tool is I/O-bound, not CPU-bound.** A sanitizer build, which costs two to three times the CPU,
  took 592 s against 518 s — twelve percent. Aggregate throughput was the same ~1.5 GiB/s in both
  runs, so wall time tracks bytes read and nothing else. Traversal is not the cost either: `du -sh`
  over the whole tree took under eight seconds.
- **The probe cap is a modest lever, not the big one.** Cutting it eightfold reduced probe bytes by
  only a quarter, because most probed files are *smaller* than the cap and `min(size, window)` reads
  them whole either way. It bought 90 s and cost 144 extra files at the full hash — the window trades
  discrimination against bytes, and on this data both sides of that trade are small.

What is **not** established: the storage's ceiling. A `dd` of a 1.7 GiB file reported 6.7 GB/s, but
that file had been read moments earlier, so the figure measures the page cache rather than the disk.
Settling it needs a cold-cache benchmark, which on macOS means purging the cache — an action needing
elevated privileges this project does not use. Until that is measured, whether 1.5 GiB/s is the disk's
limit or the read pattern's limit is open, and threading should not be justified by it either way.
