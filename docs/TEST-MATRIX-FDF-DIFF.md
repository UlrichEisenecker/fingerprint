<!-- Provenance: created by locally executed LLMs, instructed and orchestrated by
     Ulrich Eisenecker. This table is the option-surface specification for
     `fdf-diff`: every row is one behavioural contract, either ruled on by the
     owner, adopted by analogy from `fp`'s ruled matrix or from the suite's
     other matrices, or measured from the code on 2026-12-24. When code and
     table disagree, one of them is wrong — find out which before editing
     either. -->

# fdf-diff — option-behaviour test matrix

Companion to [`TEST-MATRIX.md`](TEST-MATRIX.md) (`fp`),
[`TEST-MATRIX-FDF-DUPES.md`](TEST-MATRIX-FDF-DUPES.md) and
[`TEST-MATRIX-FDF-SHARED.md`](TEST-MATRIX-FDF-SHARED.md), same method; the
dupes matrix's "How to read" section applies unchanged. `fdf-diff` is the
tool whose report someone acts on before deleting an original, so its rows
stress the places where it deliberately differs from its siblings: no group
markers, no digest column, and a per-row statement of **how** each conclusion
was reached.

Exit taxonomy (spec §9): 0 success, 1 usage, 2 input, 5 unexpected. Codes 3
and 4 cannot occur: no output file; unreadable files are counted, never fatal.

## A. Help and version

| ID | Invocation | Roots | Exit | Effect | Basis |
|----|-----------|-------|------|--------|-------|
| DIF-001 | `--help` | any | 0 | the manual on stdout; stderr empty; nothing scanned | spec §8; code |
| DIF-002 | `-h`, `-help` | any | 0 | the identical manual text | ruling 2026-12-22 |
| DIF-003 | `-?` | any | 1 | `unknown option '-?'` | D26 |
| DIF-004 | `--version` | any | 0 | stdout `fdf-diff 0.2.0`; parsing stops at the flag | suite semantics `fp` adopted (fp §V); pinned |
| DIF-005 | `--help` + anything else, incl. `--version --help` | any | 0 | the manual in every position; every word that lost to it is named on stderr (`note: ignored '…' - help takes precedence`, fp's wording); `--version` is not prescanned, so only help wins | owner ruling 2026-12-24 (Q1): `fp`'s D24 adopted suite-wide; pinned |

## B. Usage errors at parse time — exit 1, stdout empty, synopsis on stderr

Synopsis: message + `Usage: fdf-diff [options] <directory-A>
<directory-B>` + `Try 'fdf-diff --help' …`.

| ID | Invocation | Roots | Exit | Effect | Basis |
|----|-----------|-------|------|--------|-------|
| DIF-010 | *(no arguments)* | — | 1 | `no first directory given` + synopsis | code; pinned |
| DIF-011 | `a` | A exists | 1 | `no second directory given` | code; pinned |
| DIF-012 | `-` | — | 1 | `standard input is not supported` | fp T015, adopted 2026-12-24 |
| DIF-013 | `"" b`, `a ""` | — | 1 | `unexpected empty operand` | fp T014, adopted 2026-12-24 |
| DIF-014 | `-x` | — | 1 | `unknown option '-x'` | code |
| DIF-015 | `a b c` | all exist | 1 | `takes exactly two directories; 'c' is extra` — tool name once | code; fixed 2026-12-24 |
| DIF-016 | `--sort`, `--sort=bogus`, `--head-probe` *(no value)*, `--head-probe=abc` | — | 1 | the same value-or-message contracts as DUP-016…023 | code; pinned |
| DIF-017 | `--sort=groupsize` | valid trees | 1 | `--sort=groupsize does not apply; this tool reports files, not groups.` plus the two suggested alternatives — a flag that cannot mean anything here is refused, not ignored | code; **decision**: refusal over silent acceptance, the same principle as fp T038's second-`-o` error; pinned |

## C. The two-root question

Identical contract to the shared matrix's section C (SHR-030…038): per-root
failure lines naming the side (owner review 2026-12-23); the D27 refusals for
a root inside the other (wording: "…would be counted as being on both sides;
refusing") and for the same directory twice, all fired **before the scan**
and only when both roots exist; full expansion catches relative spellings and
symlinked roots; the case-insensitive-filesystem limitation is recorded, not
handled. All pinned (`diff_cli_test.cpp`, `roots_test.cpp`).

## D. Output shaping — where this tool differs on purpose

| ID | Invocation | Roots | Exit | Effect | Basis |
|----|-----------|-------|------|--------|-------|
| DIF-040 | *(default)* | any files | 0 | TSV: `# tool=… as_of=… incomplete=false head_probe=…`, one `# root=…` line per side, then `category⇥size⇥root⇥path` rows in **walk order**; categories `only-first` / `both` / `only-second`; **no digest column, no group markers, no blank lines** — the rows are files, not groups, and a marker claiming a group boundary would be a lie | ruling 2026-12-21 (spec §8.1 scope); pinned |
| DIF-041 | `--json` | any files | 0 | JSON with `roots`, per-row `side`, `content_verified`, and `digest` **only where verified** — an unverified row's field is empty rather than filled with something that looks like a digest | spec §8; classify.hpp; pinned |
| DIF-042 | `--null` | any files | 0 | NUL-terminated records; (no markers exist to suppress) | spec §8; pinned |
| DIF-043 | `--json --null` (either order) | any files | 0 | JSON; stderr says `--null` is redundant with `--json`; the manual lists it as such | owner ruling 2026-12-24 (Q2); pinned |
| DIF-044 | `--json --json` | any files | 0 | accepted; repeats ignored | fp T036 analogy |
| DIF-045 | `--summary` | any files | 0 | `# summary: files=N both=B only_first=F only_second=S` plus the explicit "no files are listed in this mode" line; no rows | code (render.cpp); pinned |
| DIF-046 | `--summary --json` | any files | 0 | JSON with a `summary` object (the four counts) | code |
| DIF-047 | `--sort=filesize` | any files | 0 | largest files first; per-side totals in the stderr line still add up | code; pinned |

## E. `--head-probe`

Identical contract to DUP-050…054 (default 4 MiB echoed in the header;
1024-based case-insensitive K/M/G; `=0` accepted, report identical — the
evidence rule; overflow refused). Pinned by `head_probe_test.cpp` and
`byte_size_test.cpp`.

## F. Report content — the audit contract

| ID | Invocation | Roots | Exit | Effect | Basis |
|----|-----------|-------|------|--------|-------|
| DIF-060 | `A B` | a file only in A | 0 | `only-first` row for it; every regular file gets exactly one row per side it occurs on | spec §2, §4; pinned |
| DIF-061 | `A B` | identical content on both sides | 0 | `both` — the row appears once per side, each labelled with its root | spec §4 |
| DIF-062 | `A B` | any files | 0 | the per-side counts on stderr add up to the number of regular files scanned — a mismatch would mean something was dropped, and the tool says so by construction of the line | spec §2; code |
| DIF-063 | `A B` | settled-by-hash vs settled-by-size | 0 | the second stderr line states how many rows were settled by hashing; the rest by size and head probe — a conclusion should say how it was reached, because the next step may be deletion | classify.hpp (owner's audit use case); pinned |
| DIF-064 | `A B` | hard links, symlinks, empty files, hidden files | 0 | the core's §10 semantics as in DUP-061…065: links never followed, hard links by identity where the filesystem allows, empties counted not listed, hidden included | spec §10 |
| DIF-065 | `A B` *(twice)* | unchanged trees | 0 | byte-identical stdout across runs | spec §8, §11 |
| DIF-066 | `A B` | any outcome, including "nothing differs" | 0 | findings never change the exit code — "no differences" is a result, not an error | spec §9 |
| DIF-067 | `A B` | any trees | 0 | both trees byte-identical afterwards | spec §1; pinned |
| DIF-068 | any | internal failure | 5 | `unexpected failure: …` | spec §9 |

## Gaps and open questions

- G1/G2 are closed (2026-12-24): the unreadable-path listing applies to this
  tool identically — see the dupes matrix for the contract.
- All four matrix questions (Q1–Q4) were ruled on 2026-12-24 and are
  implemented; the record lives in [`SUITE-OPEN-DECISIONS.md`](SUITE-OPEN-DECISIONS.md)
  and D28 in [`DECISIONS.md`](DECISIONS.md). No question is open.

## What already pins these rows

- `tests/fdf/diff_cli_test.cpp` — partition rows and JSON fields, both
  missing roots named, the D27 refusals, the `--sort=groupsize` refusal,
  message defects, read-only, help, totals, the version line and a missing
  option value (DIF-004 and its value contracts), help precedence with the
  ignored-word note, the `--null`-under-`--json` note, the symlink-as-root
  message, and the unreadable-directory listing.
- `tests/fdf/roots_test.cpp` — the overlap classification (section C).
- `summary_cli_test.cpp`, `sort_cli_test.cpp`, `head_probe_test.cpp`,
  `byte_size_test.cpp`, `render_test.cpp` and the core tests — sections D–F.