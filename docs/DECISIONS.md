# Decision log — why the code looks like this

<!-- Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.
     Reusable: NO. This is this project's history: one dated entry per decision, who decided, what was
     measured, and what is explicitly NOT authorised. The SHAPE is worth copying to another repository;
     the entries are not. -->

Documentation set introduced by [`AGENTS.md`](../AGENTS.md); that file is the index. Entries are
append-only and dated — never rewrite an entry, add a new one. Formerly a section of `AGENTS.md`.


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
  Enforced by constraint 7 in AGENTS.md; see also *Code style and formatting* there.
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
  code compiles; CI's Linux job is the portability check (as `CI_AND_PAGES.md` says) and it had been right for two runs.
  Second, nobody noticed because reading CI results was assumed impossible — see *Reading CI results* in `CI_AND_PAGES.md`, which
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
    so `digest_to_hex_string` was removed outright rather than deprecated in place — see constraint 7 in AGENTS.md for what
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
    non-zero plus message text (see `TESTING.md`), because `std::system()` status is not portable;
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
    identically and constraint 7 in AGENTS.md is untouched. A stripped `PATH` degrades to one cwd candidate rather than to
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
    read them from GitHub's file history or a `git show` of an older commit. Closing that means rewriting
    published history, which the owner has already weighed and declined once for this same trade-off (D15) —
    so it is **their call, never cleanup to be performed in passing.** Same discipline as D15: refer to these
    names by category in published files, do not quote them.
  - **Decided 2026-12-14: leave both exposures alone — and retract the other half of the claim.** The owner's
    reasoning is that the directory names belong to another of their own projects, published publicly, and
    that the D15 hostname is commit metadata rather than a security exposure. Both premises were checked
    before recording rather than accepted: the hostname appears in one commit, in author and committer fields
    only, with zero content hits in history and an NXDOMAIN for the host. And the claim that
    `docs/HISTORY.md` still names the private code base was **inherited unverified** — it arrived with the
    handoff that seeded this work and had never been tested, because every sweep deliberately excluded that
    file. Measured now, it does not: the apparent hits are substrings of ordinary English ("**cia**l" inside
    *crucial*, "functional components" as prose, "Qt-style" as the comment convention this project asked for).
    Recorded as a retraction as well as a decision, because an unverified claim resting in these files as
    fact is the failure worth remembering — it stayed there for two days looking like evidence.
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
- **D19 — The duplicate-file suite gets intent-based names, a branch, and publication** (owner rulings,
  2026-12-14). Three executables over one shared core — `fdf-dupes`, `fdf-shared`, `fdf-diff` — replacing
  the earlier `fingerprint-*` proposals. The reasoning generalises: a name that encodes the *technique*
  says nothing once the behaviour is obvious, whereas `fdf` states the purpose that survives a change of
  implementation. The prefix does collision work as well, since bare short words are mostly taken (`audit`
  exists at `/usr/sbin/audit` on macOS); `fdf`, `fdf-dupes`, `fdf-shared` and `fdf-diff` were checked free
  on this machine, in Homebrew and in Debian, which is not a claim about every ecosystem.
  - **Branch:** one `bionic/fdf-suite` for M1 (the core) and M2 (`fdf-dupes`), split at M3, so each tool's
    work stays reviewable and revertible on its own.
  - **Publication:** the design notes were local-only by the owner's instruction of 2026-12-07 and are now
    published. That removes two things at once — the `.git/info/exclude` entries and the `*/docs/SUITE-*`
    entry in `Doxyfile`'s `EXCLUDE_PATTERNS` — and it required rewriting their self-descriptions rather
    than deleting the banners: a published file that still says "do not publish" would be the stale-claim
    defect in a new costume.
  - **Two behavioural rulings.** The memory default is auto-detected with a floor instead of a fixed 8 GiB,
    so a run scales to the machine it runs on; an empty-file class is summarised as a count instead of
    listing every member, because every empty file shares one digest and such a class can hold millions.
  - **The escaping scheme, settled a moment later** (spec §8): TSV uses backslash escapes as the
    documented default, `--null` exists for exactness, and **JSON is the lossless format**. Worth keeping
    in the log because the owner had overlooked this question once and it nearly stayed open: it was the
    last design point blocking M1, since the output writer had no contract to aim at. A path that is not
    valid UTF-8 follows the same decision — raw bytes through TSV and `--null`, `\u` escapes in JSON
    (owner, 2026-12-15) — since filenames are byte sequences on every filesystem the suite targets.
  - **The library and its headers also dropped the technique name** (owner, 2026-12-15): `libfdfcore.a`,
    headers under `include/fdf/`, namespace `fdf`. This closes the last open question in the spec, so
    implementation has no outstanding dependency. The distinction that keeps this from being an overreach:
    the existing `include/fingerprint/` headers belong to the released `fp` CLI and are untouched — the
    rename reaches the suite, not shipped code.
  - **A name that contradicts its own rationale, recorded rather than tidied away.** The proposal argued
    for calling the third tool *reconcile*, because it is an audit and "diff" invites line-level
    expectations the tool never satisfies. The owner's original term was "semantic diff for directories",
    and `fdf-diff` follows their vocabulary. The caveat survives in both documents: it partitions two trees
    by content identity and never compares file contents line by line.
- **D20 — `-o` appears exactly once, and never as a dash-initial value** (owner ruling, 2026-12-20;
    test matrix rows T038 and T039 in [`TEST-MATRIX.md`](TEST-MATRIX.md)). A second `-o` is a usage
    error naming both paths, not a silent "last one wins": two destinations can only mean one was
    meant and quietly lost, and the file that never appears is the one the user will look for.
    A `-o` value starting with `-` is likewise refused, because the parser cannot distinguish it from
    an option; the message offers the workaround that works, `./-x`. Quoting is deliberately **not**
    proposed in the message: the shell strips quotes before `fp` sees the argument, so `-o "-x"` and
    `-o -x` are indistinguishable to the program, and suggesting quotes would promise a mechanism
    `fp` cannot honour or check. The quoting fact belongs in the documentation, not the error text.
- **D21 — The "already suffixed?" comparison is case-insensitive, and says so** (owner ruling,
    2026-12-20; test matrix row T052 in [`TEST-MATRIX.md`](TEST-MATRIX.md)). `digest.SHA256` is
    recognised as already carrying the suffix and written under exactly the chosen name, with a
    stderr note naming what was recognised. The owner's first proposal — probe the target filesystem
    for case sensitivity, rewrite the name to lowercase when it is not — was discussed and set aside:
    no portable API answers that question (APFS is case-insensitive by default but case-sensitive
    volumes exist; NTFS is case-preserving and case-insensitive), so any probe would be a platform
    guess that is wrong somewhere; and silently rewriting the user's chosen name would substitute one
    surprise for another. The comparison direction the owner accepted keeps the user's name intact on
    every filesystem and makes the recognition audible instead of silent.
- **D22 — Outcomes that would be hidden files are refused, not created** (owner ruling, 2026-12-20;
    test matrix rows T053 and T054 in [`TEST-MATRIX.md`](TEST-MATRIX.md)). Two spellings produced them:
    an output name that is exactly the suffix (`.sha256`, in any case) — doubled to `.sha256.sha256` —
    and a path ending in a separator (`-o somedir/`), which lands in `somedir/.sha256`. Both are usage
    errors now. The owner's reasoning, recorded because it decided a warning-versus-error debate: a sweep
    of many files with `-o .sha256` would pile every digest onto one invisible file, so "an error beats
    a warning" — a warning during a sweep is a warning nobody reads, and the damage is done by then.
    Explicitly *not* refused: dotfiles the user spelled out on purpose (`.hidden` → `.hidden.sha256`);
    the ruling targets results the suffix rule itself makes hidden.
- **D23 — `-f` replaces regular files but never writes through a symbolic link** (owner ruling,
    2026-12-20; test matrix rows T075, T076 and T095 in [`TEST-MATRIX.md`](TEST-MATRIX.md)). The
    existing guard already refused an existing destination — a dangling link included — without `-f`;
    the ruling closes the half that remained open: with `-f`, a dangling link used to be opened
    *through*, creating a file at a location the user never named (plain POSIX behaviour, measured).
    Now a symlink destination — dangling or live — is refused with or without `-f`, and the message
    names it as a link. The same day's messaging rulings travel with it: an exists-refusal and the
    identity refusal say when a symbolic link is the reason, because "must be different" or "exists"
    alone reads like a false alarm when the paths look unrelated. The distinction `-f` keeps: a
    regular file is an explicit replacement request; a link is a redirection the user did not type.
- **D24 — Help wins wherever it appears, and ignored options are named** (owner ruling, 2026-12-20;
    test matrix rows T005–T007 and T078 in [`TEST-MATRIX.md`](TEST-MATRIX.md)). Two parts. *Precedence*:
    the parser prescans for a help flag, so `fp input.txt -hex -b --help` prints usage instead of dying
    on the `-hex`/`-b` collision — "help wins immediately" (blueprint §3B) becomes literally true rather
    than true only when help happens to come first. A known consequence, recorded so nobody re-discovers
    it as a bug: `-o --help` is a help request, not an output file named `--help`. *Diagnostics*: anything
    on the line that a help request caused to be ignored is listed on stderr ("note: ignored '…' - help
    takes precedence"), and `-f` with console output prints its own "ignored" note. The owner's reason
    for the notes, in the review's words: without them, users form the belief that the superfluous options
    helped for something. Exit codes and stdout are untouched — the notes go to stderr only, so scripts
    parsing usage output see no change.
    **Amendment, owner ruling 2026-12-24 (suite matrix question Q1, answer: "Yes!"): D24 now governs the
    suite tools as well.** `fdf-dupes`, `fdf-shared` and `fdf-diff` prescan for the help spellings and
    name every word that lost to the request in this decision's wording, verbatim; `--version` is not
    prescanned, exactly as here (fp matrix §V). The suite's matrices record the rows (DUP-005…007,
    SHR-005, DIF-005); the implementation landed the same day.
- **D25 — Path identity is standard-library-dependent; compare through `resolved_identity()` and split
  `PATH` on the platform separator** (found and closed 2026-12-21, before any release carried it).
  The guards of D11/D14/D16 compare `std::filesystem::weakly_canonical()` results. Measured on two
  toolchains from identical source (2026-12-21): for a **missing** path with no directory component,
  libstdc++ (GCC 16) returns the relative name untouched (`"in.sha256"` as typed) while libc++ prepends
  the working directory — so `in.sha256` and `./in.sha256` compared unequal under GCC and matrix row
  T091 went red on Linux CI (exit 2 from a failed input open instead of the contracted exit 1 refusal).
  MinGW-w64 reproduces the libstdc++ behaviour (Win-side agent, same day, independently), which pins the
  cause to the implementation, not the OS. Two consequences, both now in the code:
  - **Identity comparisons go through `resolved_identity()` in `src/main.cpp`**: `absolute()` first, then
    `weakly_canonical()`, so both operands enter resolution from the same starting point on every
    standard library. This is **not** the `absolute()`-only version D11 records as never firing —
    `weakly_canonical()` still resolves symlinks and still sees the post-suffix destination name. Any new
    "same file?" check must compare two `resolved_identity()` results, never two bare `weakly_canonical()`
    calls; the measurement lives in that function's Doxygen block.
  - **`PATH` is split on the platform separator** (`;` on Windows, `:` elsewhere — Win-side agent,
    2026-12-21): a hard-coded `:` cuts every drive-letter entry at its own colon, the candidate scan
    degrades to no candidates, and D16's self-overwrite guard silently stops checking bare invocations.
    No test fires that defect today because every suite invocation carries a separator; the guard must
    not keep working by accident. If a Windows CI runner is ever added, a bare-invocation regression row
    belongs in [`TEST-MATRIX.md`](TEST-MATRIX.md) with it — until then such a test would run on exactly
    one machine and nothing would notice it rotting.
  - **One platform-shaped detail, recorded so nobody relies on it:** MinGW-w64's
    `absolute()` appears to normalise `./up/..` lexically (measured by the Win-side agent,
    2026-12-22, probe output in the exchange record), whereas macOS libstdc++/libc++ keep the
    dot segments — D11's "absolute() never fired" failure mode is therefore platform-shaped.
    No code here depends on either behaviour; `resolved_identity()` is correct on all three.
- **D26 — `-?` is removed from every tool: zsh makes it untypable** (owner ruling, 2026-12-22;
    matrix row T002 in [`TEST-MATRIX.md`](TEST-MATRIX.md)). Measured in the owner's terminal,
    not theorised: the default macOS shell is zsh, and zsh expands `?` as a glob — `./fp -?`
    dies with `zsh: no matches found: -?` before the program ever runs. (Bash passes an
    unmatched pattern through, which is why the flag survived every test until it met the
    owner's shell.) A help spelling nobody can type is worse than none, so the owner removed
    it from `fp` **and** from the three suite tools, on every platform; `-?` is now an
    ordinary unknown option (exit 1). The blueprint's §3B wording "handles -? and -help
    immediately" is therefore half-overridden — the same pattern as D12: the owner's word
    prevails over the historical requirements document, and the override is recorded here
    so that no agent "restores" the flag on the strength of the blueprint. `-h`, `-help`
    and `--help` remain everywhere, and the help texts now list exactly those three.
- **D27 — Overlapping roots are refused, not reported** (owner ruling, 2026-12-24,
  found in the owner's own testing of `fdf-shared`). `fdf-shared . platini_et_al_qanswer_2020`
  scanned a directory **and one of its own subdirectories** as two roots and reported every
  file under the subdirectory as a duplicate present on both sides — one physical file,
  visited once per root. The owner considered this dangerous: a user or an agent who does
  not know the roots overlap may conclude the listed files can be safely deleted, when
  each exists exactly once. `fdf-diff` failed the same way in mirror image — every file
  under the inner root landed in the partition as "on both sides", and the tool's own
  per-side totals stopped adding up to the files that exist. The fix, exactly the shape
  the owner proposed: both roots are **fully expanded** first (D25's `absolute()` +
  `weakly_canonical()`, so a subdirectory reached through a relative path or a symlink
  is caught too), and the pair is refused when one lies within the other — **or when
  both are the same directory**, which made every file a duplicate of itself for the
  same reason. Exit code 2 (input), like every root failure; the refusal names the inner
  root and the enclosing one, and happens **before the scan**, so a nested pair on a
  large tree is refused without hashing anything. Detection is component-wise, never a
  string prefix, so a sibling named `ab` beside a root `a` stays valid. Core:
  `fdf::classify_root_overlap()` in `include/fdf/roots.hpp`; unit tests in
  `tests/fdf/roots_test.cpp`, CLI contracts pinned in the two tools' CLI tests.
  **Known limitation, recorded rather than hidden — and then partially retracted by
  measurement, 2026-12-24:** the comparison is per-component exact and folds no case,
  but on macOS the gap does not occur for existing directories: `weakly_canonical()`
  goes through the OS `realpath()`, which returns the canonical on-disk spelling of
  every resolved component — measured, `fdf-shared MixedCase mixedcase` and a
  mid-path spelling difference are both refused as the same directory. What remains
  genuinely open is wherever the expansion does not consult the filesystem for names
  (NTFS under MinGW is the candidate — unmeasured at the time of writing). The owner,
  asked about a fix, ruled the direction on 2026-12-24: a check wherever it is
  necessary and possible, and a warning where it is necessary but not possible. His
  read-only probe (open one of the root's files under a case-flipped name; same file
  ⇒ case-insensitive; a different file answering ⇒ case-sensitive; failure ⇒ unknown,
  and then warn) is the planned mechanism, to be built after the NTFS behaviour is
  measured — the expansion may already cover it, exactly as it covers macOS.
- **D28 — The suite's matrix questions Q2–Q4: a redundancy note, a named link, and the spec's key
  corrected** (owner rulings, 2026-12-24; the questions and their wording live in
  [`SUITE-OPEN-DECISIONS.md`](SUITE-OPEN-DECISIONS.md), the ruled behaviour in the three matrices).
  Three small CLI contracts, ruled together after the option matrices had surfaced them:
  - **`--null` with `--json` is reported as redundant, in the run and in the manual.** The two
    flags together produced JSON with `--null` silently dropped; silence would teach the reader
    the flag helped (the same reason D24 names ignored options). Now, in either order, stderr
    carries `note: '--null' is redundant with '--json' - the JSON output is not NUL-terminated`,
    and every tool's `--help` lists `--null` as "(redundant with --json)". Exit code and stdout
    are untouched.
  - **A symlink given as a root is named as a link.** `is not a directory` was true but never
    told the user the path was a link — the fact they were missing. The three tools now say
    `is a symbolic link; links are not followed` (the two-root tools keep their `root A/B`
    naming); a plain file keeps `is not a directory`. Interaction worth knowing: a link that
    resolves **into the other root or to it** is still the D27 overlap refusal, which fires
    first — D27 compares expanded paths, so the link case it catches never reaches this message.
  - **Spec §8's example header now reads `as_of=`**, matching the code: all three tools print
    `as_of=` and the JSON field is `as_of`; the example's `as-of=` was the outlier. The spec
    bent to the code because the code is consistent across stdout and JSON, and changing the
    code would break anyone already parsing the header.
- **D29 — Unreadable paths are listed, not merely counted (G1/G2 closed; the spec's header half
  stays deferred)** (owner ruling, 2026-12-24). Spec §10 required an unreadable directory to be
  "skip, count, report on stderr and in the header", and unreadable files to be counted — but the
  suite only counted: `WalkReport::unreadable_directories`, `FunnelReport::unreadable` and
  `ClassifyReport::unreadable` were incremented and the paths dropped, so a five-hour scan that
  silently skipped forty denied directories produced a report that **looked complete** — the one
  failure mode an audit tool must not have. Asked about the gap, the owner ruled the paths
  themselves should be **listed**. State of play:
  - Every unreadable directory gets a stderr line `unreadable directory '<path>': <platform
    reason>`; every unreadable file `unreadable file '<path>': could not be read` (the digest
    module reports failure, not its cause — the line omits a reason rather than inventing one).
  - Both lists are sorted by path, so two runs over an unchanged tree stay byte-identical (§11).
  - Every JSON record — all three tools, plain and `--summary` — carries
    `unreadable_directories` and `unreadable_files` arrays, present even when empty: a machine
    reader must see the gaps without scraping stderr.
  - The core now carries the data (`UnreadablePath` in `walk.hpp`; an `unreadables` vector beside
    each stage's count), so a later header field needs no re-plumbing.
  - **The spec's "and in the header" half remains unimplemented and open on purpose:** a new
    field in the `# tool=…` line changes all three tools' byte-exact headers at once, and the
    owner chose stderr + JSON when the proposal was put ("almost complete", plus the listing).
    Until that is revisited, the header still says nothing about gaps.
- **D30 — The owner's case probe: the overlap guard asks the filesystem, and warns when it cannot
  answer** (owner ruling, 2026-12-24; measured the same day on both platforms). D27's case-folding
  question came back from the owner with a direction — **the check wherever it is necessary and
  possible, a warning wherever it is necessary but not possible** — and a proposal for the check:
  a read-only probe that needs no write access, unlike the temp-file idea it replaced. The
  measurement that fixed the scope: on NTFS under MinGW the expansion is **purely lexical**
  (Win-side agent, ForMac_261224_192201: `weakly_canonical` returns the given spelling verbatim),
  so `fdf-shared MixedCase mixedcase` really did report one file as a duplicate pair — the gap is
  real on Windows, while macOS is covered by its canonicalising `realpath()` (D27's correction).
  The implemented contract:
  - `compare_roots()` runs the exact comparison first; only when it says `Disjoint` but ASCII-case
    folding would make the roots equal — or one contain the other — does the filesystem get asked.
    Zero probes in the normal case.
  - `probe_case_behaviour()` (the owner's, read-only): up to 100 files under the first root; for
    the first whose name admits a variant (fully upper-cased when it contains lower case, fully
    lower-cased otherwise), the variant is stat'ed beside the original. **Same file ⇒
    Insensitive** (by identity where the platform gives it, by size and 4 KiB of leading bytes
    otherwise — the owner's content comparison, with the head-only ceiling recorded: two
    coexisting files would have to share size and head to fool it). **Variant missing (ENOENT) ⇒
    Sensitive** — a case-insensitive lookup cannot miss a name that provably exists. **Variant
    answering with a different file ⇒ Sensitive** — both spellings coexist. **Any other refusal,
    or nothing probeable ⇒ Unknown** — never read as "sensitive".
  - Insensitive makes the folded verdict stand, so the guard fires exactly as on macOS; Sensitive
    leaves the exact verdict (the spellings genuinely are different directories); **Unknown makes
    both two-root tools print a warning** naming the root and saying case-differing directories
    are treated as distinct. Exit codes unchanged throughout.
  - Folding is ASCII-only and deliberate: Unicode case rules differ per locale, and a probe must
    not change its answer with the environment.
  - Empty files are skipped in the content branch: all empties share their one content, so without
    identity numbers nothing proves same-or-not.
- **D31 — `fp`'s usage hint becomes `--help`, aligned with the suite at the merge** (owner decision
  of 2026-12-16, exercised 2026-12-25; closes AGENTS.md open task 9). `fp`'s usage error said
  `Try 'fp -help' for more information.` while the suite's tools say `--help`. Measured before the
  change, as the task required: `fp` already **accepts** `-help`, `-h` and `--help`, so no part of
  the interface changed — only the hint's wording, in `shutdown_and_report()` and the two test pins
  that repeat it. The blueprint's §3B wording ("handles -? and -help immediately") is not
  contradicted: `-help` remains accepted everywhere (D26 removed only `-?`, which zsh makes
  untypable); the hint now points at the spelling the whole repository uses. The owner accepted
  making this retroactively on a released CLI and chose the suite merge as the moment — which is
  why it waited instead of riding an earlier commit.
- **D32 — The §2 "fp links the core" refactor is deferred, recorded rather than quietly dropped**
  (owner ruling, 2026-12-25, at the merge decision). SUITE-SPEC §2's diagram describes `fp` as
  "refactored to link the core, behaviour unchanged"; that refactor was never done — `fp` still
  links its own library half (`errors`, `crypto`, `io`, `cli`), not `libfdfcore`. Asked whether the
  merge should carry it, the owner chose **defer-and-record**: it is internal structure with no
  behaviour change, `fp` is released and stable, and folding a refactor into a publication event
  would mix risk into the one moment that should be boring. The spec carries the deferral note at
  §2; whoever picks it up should treat it as its own change with its own review, not as suite
  cleanup.
- **D33 — Header comment lines are not TSV fields: `path=` values print with real separators**
  (defect fix, 2026-12-25, closes AGENTS.md open task 10; reported by the Win-side agent through
  the exchange, `ForMac_261224_192201.txt`). The suite tools printed Windows paths as
  `C:\\temp\\…` in BOTH the `#` header lines and the rows. The rows are correct as they are:
  §8's owner-settled convention (2026-12-14) escapes `\\` in TSV fields so a field stays
  unambiguous, and on Windows every path carries separators — the convention note ("a reader has
  to know it") covers that, with `--null` and JSON as the ladder out. The header was the leak:
  `# root=A path=…` and `# stopped_at=…` are comments, not fields — §8's own example prints
  `path=/Volumes/Data` raw — yet they went through `escape_tsv_field`. They now go through a
  header-only escaper that escapes `\t`, `\n` and `\r` (one value stays on one line) and passes
  backslashes through. Pinned in `render_test.cpp` with a synthetic root, so the pin runs on
  every platform. Should the owner ever want the Windows ROWS unescaped too, that reopens the
  2026-12-14 ruling and belongs in its own decision. (The owner did — see D34.)
- **D34 — §8 amendment: Windows TSV fields pass backslashes through; path rows print real separators**
  (owner decision, 2026-12-25, amending part of the 2026-12-14 escaping ruling recorded under D19; it is
  the decision D33 left open). The original convention escaped `\\` in every TSV field, so a filename's
  own backslash could not forge an escape — settled before the suite ever ran on Windows, where every
  path field then printed `C:\\temp\\…` and the owner judged the noise not worth its keep. The
  amendment's basis is that the ambiguity it guarded against cannot exist there: a Windows filename can
  never contain a backslash, because the backslash *is* the separator. `escape_tsv_field` now escapes
  `\\` on POSIX only; `\t`, `\n` and `\r` are escaped everywhere, JSON is unchanged (it escapes by
  rule, `\\` included), `--null` is unchanged, and D33's header fix is untouched. Spec §8 carries the
  amended wording at the line; `render_test.cpp` pins both branches with `#ifdef _WIN32`. A reader tool
  that parsed Windows TSV under the old convention must be re-pointed at `--null` or JSON — the ladder
  §8 describes — which is the documented answer for exactness anyway.
- **D35 — One version for the whole repository, and the first shared number is 0.3.0** (owner ruling,
  2026-12-25). The consistency audit surfaced the split: `fp` reported 0.2.2 while the three suite
  tools reported 0.2.0, and a reader may reasonably expect one version per repository. The owner chose
  a **common version**: all four binaries carry the same number, bumped together at every release, and
  the number they now share is **0.3.0** — a minor bump, because the suite's arrival is a feature
  event for the repository, not a patch. Every `kVersion`, the renderer's default, the matrix pins
  (fp T200/T201, the suite tools' CLI tests, the header pin in `render_test.cpp`) and the README moved
  in one commit; the spec's §8 example header keeps its dated 0.2.0 as the example it is.
- **D36 — The first binary releases: built by CI, statically linked, Apple Silicon and x86_64 only**
  (owner rulings, 2026-12-25, on the four questions the feasibility analysis raised). (a) Releases
  carry downloadable binaries, produced by a `release.yml` workflow on annotated tags — the
  repository's existing release convention, no new machinery. (b) **OpenSSL is linked statically** on
  every platform, so an artifact runs where its platform runs without installing anything; the pinned
  version is the one the development machines already run (4.1.1 at the time of writing). (c) **macOS
  ships Apple Silicon only** — the arm64 runner's native output; Intel Macs are excluded deliberately
  rather than by a universal-binary spike nobody asked for. (d) **Windows is built by CI too**, through
  the project's existing CMake/MinGW path — the earlier assumption that only the owner's machine could
  produce Windows binaries did not survive checking: the runners and the route-3 build make it a job
  like any other. Checksums ride along, produced by `fp` itself — the tool fingerprinting its own
  release, which is the repository's whole point on a good day.


---

## Formatting-pass history

The evidence behind the two style decisions above, moved here from `AGENTS.md` on 2026-12-14 so the
index holds rules rather than narration.

**Applied 2026-12-09 — pass 1 only (format).** All 12 sources were reformatted: ~1150 added / 835 removed
lines, every file touched, because this code base was 2-space K&R and the profile is 3-space Allman.
Verified per §14: config proven live on a mangled snippet (step 1), no tabs or trailing whitespace
(step 2), idempotent second run (step 4), no protection markers (step 5); zero comment words lost —
`ReflowComments` re-wrapped long `///` lines, which is layout, not content; build clean under `-Werror`,
173 assertions pass, docs gate empty.

**Passes 2 and 3 are cancelled by the owner (2026-12-09, D9)** — they will not happen at all, quite
apart from §15 forbidding the combination:

- **No rename pass (§3).** Public API names are frozen (constraint 7 in AGENTS.md). The profile's `snake_case` default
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
