# Testing conventions

<!-- Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.
     Reusable: YES in shape, PARTIAL in detail. The conventions below are Catch2 v3 specifics and this
     repository's helpers; the discipline they encode — one self-cleaning fixture, real cross-checks
     against the platform's own tool, assertion counts reported — transfers. Verify the Catch2 version
     against yours before copying the matcher names.
     Last verified: 2026-12-14. -->

Documentation set introduced by [`AGENTS.md`](../AGENTS.md); that file is the index. Moved here from
`AGENTS.md` on 2026-12-14.

For `fp`'s option behaviour, the contract is the numbered matrix in
[`TEST-MATRIX.md`](TEST-MATRIX.md): every row is one case of
`tests/test_cli_matrix.cpp`, and rows carry the owner's ruling that produced
them.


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

