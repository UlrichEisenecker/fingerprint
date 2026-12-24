<!-- Provenance: created by locally executed LLMs, instructed and orchestrated by
     Ulrich Eisenecker. This table is the option-surface specification for
     `fdf-shared`: every row is one behavioural contract, either ruled on by the
     owner, adopted by analogy from `fp`'s ruled matrix or from
     `fdf-dupes`' matrix, or measured from the code on 2026-12-24. When code
     and table disagree, one of them is wrong — find out which before editing
     either. -->

# fdf-shared — option-behaviour test matrix

Companion to [`TEST-MATRIX.md`](TEST-MATRIX.md) (`fp`) and
[`TEST-MATRIX-FDF-DUPES.md`](TEST-MATRIX-FDF-DUPES.md), same method. Rows
whose expectation comes from the shared core's contract (formats, head probe,
sort, report semantics) are **repeated here in full** rather than
cross-referenced: a suite-wide change must be checkable against each tool's
table on its own. The `fdf-dupes` matrix's "How to read" section applies
unchanged; rows unique to the two-root question are grouped in section C.

Exit taxonomy (spec §9): 0 success, 1 usage, 2 input, 5 unexpected. Codes 3
and 4 cannot occur: no output file; unreadable files are counted, never fatal.

## A. Help and version

| ID | Invocation | Roots | Exit | Effect | Basis |
|----|-----------|-------|------|--------|-------|
| SHR-001 | `--help` | any | 0 | the manual on stdout ("Lists content that exists in BOTH directories, naming each side"); stderr empty; nothing scanned | spec §8; code |
| SHR-002 | `-h`, `-help` | any | 0 | the identical manual text | ruling 2026-12-22 |
| SHR-003 | `-?` | any | 1 | `unknown option '-?'` | D26 |
| SHR-004 | `--version` | any | 0 | stdout `fdf-shared 0.2.0`; parsing stops at the flag | suite semantics `fp` adopted (fp §V); pinned |
| SHR-005 | `--help` + anything else, incl. `--version --help` | any | 0 | the manual in every position; every word that lost to it is named on stderr (`note: ignored '…' - help takes precedence`, fp's wording); `--version` is not prescanned, so only help wins | owner ruling 2026-12-24 (Q1): `fp`'s D24 adopted suite-wide; pinned |

## B. Usage errors at parse time — exit 1, stdout empty, synopsis on stderr

Synopsis: message + `Usage: fdf-shared [options] <directory-A>
<directory-B>` + `Try 'fdf-shared --help' …`.

| ID | Invocation | Roots | Exit | Effect | Basis |
|----|-----------|-------|------|--------|-------|
| SHR-010 | *(no arguments)* | — | 1 | `no first directory given` + synopsis | code; pinned |
| SHR-011 | `a` | A exists | 1 | `no second directory given` — one directory is half a comparison | code; pinned |
| SHR-012 | `-` | — | 1 | `standard input is not supported` | fp T015, adopted 2026-12-24 |
| SHR-013 | `"" b`, `a ""` | — | 1 | `unexpected empty operand` — refused by name, in any position | fp T014, adopted 2026-12-24 |
| SHR-014 | `-x` | — | 1 | `unknown option '-x'` | code |
| SHR-015 | `a b c` | all exist | 1 | `takes exactly two directories; 'c' is extra` — tool name once | code; fixed 2026-12-24 |
| SHR-016 | `--sort`, `--sort=bogus`, `--sort=GROUPSIZE`, `--head-probe` *(no value)*, `--head-probe=abc` | — | 1 | the same value-or-message contracts as the dupes matrix rows DUP-016…023 | code; pinned |

## C. The two-root question — what only this tool has

| ID | Invocation | Roots | Exit | Effect | Basis |
|----|-----------|-------|------|--------|-------|
| SHR-030 | `A B` | B absent | 2 | `root B 'B': does not exist` — the side is named; A is not blamed | owner review 2026-12-23 (9c98df1); pinned |
| SHR-031 | `A B` | A absent, B absent | 2 | one line per bad root, both named | 9c98df1; pinned |
| SHR-032 | `A B` | B is a regular file | 2 | `root B 'B': is not a directory` | code; pinned |
| SHR-033 | `A B` | B inside A (`fdf-shared . sub`) | 2 | `root B 'sub' is inside root A '.'; every file under it is also under the other root and would be reported as a duplicate of itself; refusing` — **before any scan** | D27 (owner ruling 2026-12-24); pinned |
| SHR-034 | `B A` | A inside B | 2 | the same refusal with the sides swapped and named accordingly | D27; pinned |
| SHR-035 | `A A` | same directory twice | 2 | `roots A and B are the same directory '<expanded>'; refusing to compare a directory with itself` — every file would be a duplicate of itself | D27; pinned |
| SHR-036 | `A L` | L a symlink resolving into A (or to A) | 2 | refused as SHR-033/035 — both roots are fully expanded (D25's `absolute()` + `weakly_canonical()`) before comparison, so relative spellings and links are caught | D27; `roots_test.cpp` |
| SHR-037 | `A B` | B inside A **but A also has a missing piece**: `A A/nowhere` | 2 | the per-root `does not exist` line wins — the overlap guard fires only when both roots exist | D27 precedence; pinned |
| SHR-038 | `D a` / `d A` | case-differing spellings of one directory | 2 | **refused on both platforms, measured 2026-12-24**: macOS via the canonicalising `realpath()` (both expand to one name, the exact test fires); NTFS/MinGW — where the expansion is lexical — via the owner's read-only case-flip probe (D30): same file ⇒ the folded verdict stands and the guard fires; a missing or different file ⇒ the spellings are genuinely distinct and the run proceeds; inconclusive ⇒ the run proceeds **with a warning** naming the root | D27 (corrected), D30; probe pinned in `roots_test.cpp`; **verified on NTFS** (Win-side agent, 2026-12-24: all four refusal shapes — same-directory in both spellings and strictly-inside in both orders and both tools — plus the warning path on an inconclusive probe; ctest 100% on `770fad9`) |
| SHR-039 | `A B` | unrelated trees | 0 | the report lists only classes whose members sit on **both** sides; a class duplicated only inside A is not this tool's answer and is not printed | spec §2, §4; pinned |

## D. Output shaping

| ID | Invocation | Roots | Exit | Effect | Basis |
|----|-----------|-------|------|--------|-------|
| SHR-040 | *(default)* | shared classes exist | 0 | TSV: `# tool=… as_of=… incomplete=false head_probe=…`, one `# root=A path=…` and `# root=B path=…` line, `# empty_files=N`, then `category⇥size⇥root⇥path` rows; no digest column; `- ` / `* ` group markers; blank line between groups | ruling 2026-12-21 (spec §8.1); pinned |
| SHR-041 | `--json` | shared classes exist | 0 | JSON with a `roots` array (name + path), per-row `root` field, digests | spec §8; pinned |
| SHR-042 | `--null` | shared classes exist | 0 | NUL-terminated records; no markers, no blank lines | spec §8; pinned |
| SHR-043 | `--json --null` (either order) | shared classes | 0 | JSON; stderr says `--null` is redundant with `--json`; the manual lists it as such | owner ruling 2026-12-24 (Q2); pinned |
| SHR-044 | `--json --json` | shared classes | 0 | accepted; repeats ignored | fp T036 analogy |
| SHR-045 | `--summary` | shared classes | 0 | totals only, with the explicit "no duplicate files are listed" line | code; `summary_cli_test.cpp` |
| SHR-046 | `--sort=groupsize` / `--sort=filesize` | several classes | 0 | the two orders, ties broken by digest then path | code; `sort_cli_test.cpp` |

## E. `--head-probe`

Identical contract to the dupes matrix rows DUP-050…054 (default 4 MiB,
echoed in the header; 1024-based case-insensitive K/M/G; `=0` accepted and
report-identical — the evidence rule; overflow refused). Pinned by
`head_probe_test.cpp` and `byte_size_test.cpp`.

## F. Report content and filesystem semantics

The core contracts are the dupes matrix's section F (DUP-060…070), with three
two-root readings:

| ID | Invocation | Roots | Exit | Effect | Basis |
|----|-----------|-------|------|--------|-------|
| SHR-060 | `.` | one shared class | 0 | the class's members are listed **per side**: the same content under A and under B appears twice, each row labelled with its root | spec §2, §4 |
| SHR-061 | `.` | hard links | 0 | `hard-link` category; capability per root, degraded to "every member distinct" where identity is synthetic | spec §10, §3 |
| SHR-062 | `.` | empty files | 0 | counted in `empty_files`, never listed — and note an empty file exists on both sides trivially, so the count is per the run, not per side | owner ruling 2026-12-14; code |
| SHR-063 | `.` | symlinks | 0 | never followed; counted on stderr; `--suppress-symlink-report` is the only way to silence them | spec §10 |
| SHR-064 | *(twice)* | unchanged trees | 0 | byte-identical stdout across runs | spec §8, §11 |
| SHR-065 | `.` | shared classes found | 0 | exit 0 — findings never change the exit code; `0 classes touch both` is also exit 0 | spec §9 |
| SHR-066 | `.` | any trees | 0 | both trees byte-identical afterwards | spec §1; pinned |
| SHR-067 | `.` | any trees | 0 | stderr: `scanned N entries across 2 roots; K classes touch both` | code |
| SHR-068 | any | internal failure | 5 | `unexpected failure: …` | spec §9 |

## Gaps and open questions

- G1/G2 are closed (2026-12-24): the unreadable-path listing applies to this
  tool identically — see the dupes matrix for the contract.
- All four matrix questions (Q1–Q4) were ruled on 2026-12-24 and are
  implemented; the record lives in [`SUITE-OPEN-DECISIONS.md`](SUITE-OPEN-DECISIONS.md)
  and D28 in [`DECISIONS.md`](DECISIONS.md). Q3's symlink message is pinned
  here with the two-root wording (`root B '…': is a symbolic link; …`).

## What already pins these rows

- `tests/fdf/shared_cli_test.cpp` — labels and root column, JSON roots,
  per-root failure lines, the D27 refusals (nested both ways, identical),
  message defects, read-only, help, the version line and a missing option
  value (SHR-004, 016), help precedence with the ignored-word note,
  the `--null`-under-`--json` note, the symlink-as-root message, and the
  unreadable-directory listing.
- `tests/fdf/roots_test.cpp` — the overlap classification itself (SHR-033…036).
- `summary_cli_test.cpp`, `sort_cli_test.cpp`, `head_probe_test.cpp`,
  `byte_size_test.cpp`, `render_test.cpp` and the core tests — sections D–F.