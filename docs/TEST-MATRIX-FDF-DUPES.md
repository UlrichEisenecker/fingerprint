<!-- Provenance: created by locally executed LLMs, instructed and orchestrated by
     Ulrich Eisenecker. This table is the option-surface specification for
     `fdf-dupes`: every row is one behavioural contract, either ruled on by the
     owner, adopted by analogy from `fp`'s ruled matrix, or measured from the
     code on 2026-12-24. When code and table disagree, one of them is wrong —
     find out which before editing either. -->

# fdf-dupes — option-behaviour test matrix

Companion to [`TEST-MATRIX.md`](TEST-MATRIX.md) (the `fp` matrix, same method).
Purpose: enumerate the behaviour of `fdf-dupes` over its whole option surface as
a numbered table, so that every combination has a documented expected outcome
and the table itself becomes part of the testing documentation. The siblings —
[`TEST-MATRIX-FDF-SHARED.md`](TEST-MATRIX-FDF-SHARED.md) and
[`TEST-MATRIX-FDF-DIFF.md`](TEST-MATRIX-FDF-DIFF.md) — repeat the rows that
belong to the shared core's contract per tool rather than cross-referencing
them; a suite-wide change must be checked against all three.

## How to read this table

- **IDs** `DUP-001`… are unique and stable; refer to rows by ID. The prefix
  keeps them apart from `fp`'s `T###` rows and from the decision log's `D##`.
- **Invocation** shows the arguments after `fdf-dupes`.
- **Root** describes the state of the directory argument; `(empty tree)` means
  a directory containing nothing, `(absent)` a path that does not exist.
- **Exit** uses the suite taxonomy of spec §9: 0 success, 1 usage error,
  2 input unreadable, 5 unexpected failure. Codes 3 and 4 exist in the
  taxonomy but **cannot occur here**: the tool writes no output file (so no
  "output refused"), and an unreadable file is counted, never fatal (so no
  "hashing failed").
- **Effect** describes stdout, stderr and the filesystem after the run.
  "Synopsis" is the three-line error shape: the message, `Usage: fdf-dupes
  [options] <directory>`, and `Try 'fdf-dupes --help' … Use '.' for the
  current directory.` — the manual is never printed for an error (owner
  review, 2026-12-21).
- **Basis** cites the rule the expectation comes from: spec §n
  ([`SUITE-SPEC.md`](SUITE-SPEC.md)), a decision (`D##` in
  [`DECISIONS.md`](DECISIONS.md)), an owner ruling by date, `fp T###` for a
  row adopted by analogy from `fp`'s matrix, *code* for measured behaviour
  with no published decision behind it, **?** for a row whose expectation is
  **open** — listed in [`SUITE-OPEN-DECISIONS.md`](SUITE-OPEN-DECISIONS.md).

## A. Help and version

| ID | Invocation | Root | Exit | Effect | Basis |
|----|-----------|------|------|--------|-------|
| DUP-001 | `--help` | any | 0 | the manual on stdout; stderr empty; nothing scanned | spec §8 (manual lives in --help); code |
| DUP-002 | `-h`, `-help` | any | 0 | the identical manual text — the suite accepts exactly the help spellings `fp` accepts | ruling 2026-12-22 |
| DUP-003 | `-?` | any | 1 | `unknown option '-?'` — the spelling is removed everywhere: zsh expands it as a glob, so it is untypable | D26 |
| DUP-004 | `--version` | any | 0 | stdout `fdf-dupes 0.2.0`; nothing else; parsing stops at the flag, whatever follows it | the suite semantics `fp` adopted verbatim (fp matrix §V); pinned |
| DUP-005 | `--help` + anything else on the line | any | 0 | the manual — a bad option, a missing value, an operand or `--version` cannot pre-empt a help request, in any position: the parser prescans for the help spelling | owner ruling 2026-12-24 (Q1): `fp`'s D24 adopted suite-wide |
| DUP-006 | `--help --nonsense .` | any | 0 | manual on stdout; stderr names every word that lost to it, in fp's wording verbatim: `note: ignored '--nonsense', '.' - help takes precedence`; exit 0 and stdout untouched; help alone prints no note | owner ruling 2026-12-24 (Q1); pinned |
| DUP-007 | `--version --help` | any | 0 | the manual, with `--version` named as ignored — `--version` itself is **not** prescanned, so only help wins wherever it appears (fp §V's sentence, same ruling) | owner ruling 2026-12-24 (Q1); pinned |

## B. Usage errors at parse time — exit 1, stdout empty, the synopsis on stderr

| ID | Invocation | Root | Exit | Effect | Basis |
|----|-----------|------|------|--------|-------|
| DUP-010 | *(no arguments)* | — | 1 | `no directory given` + synopsis | code; pinned |
| DUP-011 | `-` | — | 1 | `standard input is not supported` — named for what the reader means, not filed as an unknown option | fp T015, adopted 2026-12-24 |
| DUP-012 | `""` | — | 1 | `unexpected empty operand` — refused by name; it is silently skipped by no version | fp T014, adopted 2026-12-24 |
| DUP-013 | `"" .` | exists | 1 | the empty operand is refused even though a valid one follows | fp T014, adopted 2026-12-24 |
| DUP-014 | `-x`, `--nope` | exists | 1 | `unknown option '-x'` — the exact spelling is echoed | code |
| DUP-015 | `a b` | exists | 1 | `takes exactly one directory; 'b' is extra` — the tool name appears once, from the printer | code; fixed 2026-12-24 (was doubled) |
| DUP-016 | `--sort` *(no value)* | — | 1 | `--sort needs a value` | code; pinned |
| DUP-017 | `--sort=bogus`, `--sort bogus` | — | 1 | `--sort: 'bogus' is not one of groupsize, filesize` | code; pinned |
| DUP-018 | `--sort=GROUPSIZE` | — | 1 | refused — the two values are matched exactly, lowercase only | code; decided 2026-12-24: machine vocabulary stays case-sensitive, as `fp`'s flag names are; pinned |
| DUP-019 | `--sort .` | exists | 1 | the next word **is** the value: `--sort: '.' is not one of groupsize, filesize` — not "no directory given" | code (measured 2026-12-24); pinned |
| DUP-020 | `--head-probe` *(no value)* | — | 1 | `--head-probe needs a value` | code; pinned |
| DUP-021 | `--head-probe=abc` | — | 1 | `--head-probe: 'abc' is not a byte count` — the **whole** value is named | code; fixed 2026-12-24 (offset cut the first character) |
| DUP-022 | `--head-probe=-5` | — | 1 | refused; the value is an unsigned byte count, so `-5` is not one | code (byte_size.hpp) |
| DUP-023 | any parse error | — | 1 | stdout stays empty — a pipeline receives nothing it could mistake for a report; the manual is not printed | ruling 2026-12-21 ("names the fix"); pinned |

## C. Root state — exit 2, nothing scanned beyond the verdict

| ID | Invocation | Root | Exit | Effect | Basis |
|----|-----------|------|------|--------|-------|
| DUP-030 | `nowhere` | absent | 2 | `'nowhere': does not exist` — the path is named; one root, so one line | owner review 2026-12-23 (9c98df1); pinned |
| DUP-031 | `afile` | regular file | 2 | `'afile': is not a directory` | code; pinned |
| DUP-032 | `linkdir` | symlink to a directory | 2 | `'linkdir': is a symbolic link; links are not followed` — the path is named as the link it is; a link reports itself and is never followed, even as the root | spec §10; owner ruling 2026-12-24 (Q3); pinned |
| DUP-033 | `apipe` | FIFO / socket / device | 2 | `'apipe': is not a directory` | code (measured 2026-12-24) |
| DUP-034 | `.` | empty tree | 0 | header + `# empty_files=0` + column header, no rows; the stderr counts print zeros | code; spec §8; pinned |
| DUP-035 | `.` | unreadable subdirectory | 0 | the denied directory is skipped and the run continues — a denied directory must not kill a five-hour scan — and it is **listed**: stderr `unreadable directory '<path>': <platform reason>`, plus an `unreadable_directories` array in the JSON record | spec §10; owner ruling 2026-12-24 (list it); pinned. The spec's "and in the header" half stays deferred, under D29 |
| DUP-036 | `.` | unreadable file among candidates | 0 | counted, never fatal — and **listed**: stderr `unreadable file '<path>': could not be read`, plus an `unreadable_files` array in the JSON record | spec §10; owner ruling 2026-12-24 (list it); pinned |

## D. Output shaping

| ID | Invocation | Root | Exit | Effect | Basis |
|----|-----------|------|------|--------|-------|
| DUP-040 | *(default)* | duplicates present | 0 | TSV: `# tool=… version=… as_of=… incomplete=false head_probe=…`, `# empty_files=N`, then `category⇥size⇥path` rows; **no digest column**; rows prefixed `- ` / `* ` alternating per group; blank line between groups | ruling 2026-12-21 (spec §8.1); pinned |
| DUP-041 | `--json` | duplicates present | 0 | JSON object: the full record including digests, `groups` array; no markers — machine format | spec §8; pinned |
| DUP-042 | `--null` | duplicates present | 0 | records end in NUL instead of newline; **no** markers, **no** blank lines — machine format; file names byte-exact | spec §8; pinned |
| DUP-043 | `--json --null` (either order) | duplicates present | 0 | JSON is produced; stderr says `note: '--null' is redundant with '--json' - the JSON output is not NUL-terminated`; the manual lists `--null` as "(redundant with --json)" | owner ruling 2026-12-24 (Q2); pinned |
| DUP-044 | `--json --json` | duplicates present | 0 | accepted; a repeated flag is ignored beyond its first occurrence | fp T036/T037 analogy (decided 2026-12-24) |
| DUP-045 | `--summary` | duplicates present | 0 | header + `# empty_files=N` + three `# summary:` lines (numbers, human-readable sizes, and the explicit statement that no file is listed); no rows | spec/render; pinned by `summary_cli_test.cpp` |
| DUP-046 | `--summary --json` | duplicates present | 0 | JSON with a `summary` object (`files_listed: false`) and `"groups": []` | code (render.cpp) |
| DUP-047 | `--sort=groupsize` | several classes | 0 | most reclaimable space first; equal keys fall back to digest, then path, so the order is a function of the data | code; pinned by `sort_cli_test.cpp` |
| DUP-048 | `--sort=filesize` | several classes | 0 | largest files first; one content's copies stay adjacent | code; pinned |
| DUP-049 | `--sort groupsize` (space form) | several classes | 0 | identical to `--sort=groupsize` | code |

## E. `--head-probe` — the cost knob

| ID | Invocation | Root | Exit | Effect | Basis |
|----|-----------|------|------|--------|-------|
| DUP-050 | *(default)* | any | 0 | 4 194 304 bytes (4 MiB) probed per candidate; the window is echoed in the header, because two runs with different windows are not comparable unless each says which it used | spec §5.1; owner ruling 2026-12-15 (default), 2026-12-23 (keep the flag) |
| DUP-051 | `--head-probe=512K`, `=4M`, `=2G` | any | 0 | K/M/G are 1024-based unit suffixes, case-insensitive (`4m` ≡ `4M`); a bare number is plain bytes | spec §5.1; byte_size.hpp |
| DUP-052 | `--head-probe=0` | duplicates present | 0 | accepted: the probe reads nothing, every candidate is hashed in full, and the **report is identical** — the flag may change what a run costs, never what it reports | spec §5.1 evidence rule; pinned by `head_probe_test.cpp` |
| DUP-053 | `--head-probe 512K` (space form) | any | 0 | identical to the `=` form | code |
| DUP-054 | `--head-probe=99999999999999999999G` | any | 1 | refused — a value that would overflow is not a byte count | code (byte_size.hpp) |

## F. Report content and filesystem semantics

| ID | Invocation | Root | Exit | Effect | Basis |
|----|-----------|------|------|--------|-------|
| DUP-060 | `.` | two distinct files, same content | 0 | one `duplicate` class, one row per member; a file whose content is unique is never listed | spec §4; pinned |
| DUP-061 | `.` | one file, several names (hard links) | 0 | category `hard-link`, never `duplicate` — one file wearing names is not reclaimable space; on a filesystem whose identity numbers are synthetic (NTFS, exFAT under macOS) nothing is claimed: every member counts as distinct | spec §10, §3; identity degrades to unknown |
| DUP-062 | `.` | empty files present | 0 | counted in the header (`empty_files=N`), never listed — they share one digest and would swamp the report | owner ruling 2026-12-14 (spec §10); pinned |
| DUP-063 | `.` | symlinks present | 0 | links are never followed or hashed; they are counted on the stderr progress line ("N symlinks reported"); broken links are their own kind, reported not processed | spec §10 |
| DUP-064 | `--suppress-symlink-report` | symlinks present | 0 | links are not counted or reported at all; suppression only ever happens through this explicit flag | spec §10 (owner refinement) |
| DUP-065 | `.` | hidden files present | 0 | hidden entries are included by default — silence is worse than clutter in an audit tool | spec §10 (owner agreed) |
| DUP-066 | `.` *(twice)* | unchanged tree | 0 | byte-identical stdout across runs — entries are sorted by path, so output is a function of the data, not of container order | spec §8, §11 |
| DUP-067 | `.` | duplicates found | 0 | findings never change the exit code — a duplicate is data, not an error | spec §9 |
| DUP-068 | `.` | any tree | 0 | the tree is byte-identical afterwards: nothing is deleted, renamed, moved, linked or modified | spec §1; pinned |
| DUP-069 | `.` | any tree | 0 | exactly two stderr progress lines: `scanned N entries, D directories, S symlinks reported` and `probe read B bytes; H hashed in full; E empty files counted` | spec §5; code |
| DUP-070 | any | internal failure | 5 | `unexpected failure: …` — caught, reported and counted rather than aborting with a partial report | spec §9; code |

## Gaps and open questions

- **G1 / G2 are closed** (2026-12-24): unreadable paths are now listed on
  stderr and carried in the JSON record — rows DUP-035/036 above state the
  contract. The spec's "and in the header" half remains deferred, recorded
  under D29 in [`DECISIONS.md`](DECISIONS.md).
- All four matrix questions (Q1–Q4) were ruled on 2026-12-24 and are
  implemented; the record lives in [`SUITE-OPEN-DECISIONS.md`](SUITE-OPEN-DECISIONS.md)
  and D28 in [`DECISIONS.md`](DECISIONS.md). No question is open.

## What already pins these rows

- `tests/fdf/dupes_cli_test.cpp` — help spellings, `-?`, the error shape,
  unknown options, the message defects (DUP-011…015, 021), TSV shape,
  `--json`/`--null`, missing root, no-duplicates exit 0, read-only; the
  version line and the empty tree (DUP-004, 034); the missing-value, case
  and consume-the-next-word contracts (DUP-016, 018…020); help precedence
  and the ignored-word note (DUP-005…007); the `--null`-under-`--json`
  redundancy note and the manual's disclosure (DUP-043); the symlink-as-root
  message (DUP-032); the unreadable-path listing (DUP-035/036).
- `tests/fdf/roots_test.cpp` — not applicable here (single root); the
  overlap contract belongs to the two-root tools' matrices.
- `tests/fdf/sort_cli_test.cpp`, `summary_cli_test.cpp`, `head_probe_test.cpp`,
  `byte_size_test.cpp` — sections D and E.
- `tests/fdf/render_test.cpp`, `walk_test.cpp`, `identity_test.cpp`,
  `classify_test.cpp`, `funnel_test.cpp`, `scan_test.cpp` — the core
  contracts behind sections C, D and F.
- Rows marked *code* with no test named are the backlog: each is a one-line
  addition to `dupes_cli_test.cpp` once its expectation is confirmed.