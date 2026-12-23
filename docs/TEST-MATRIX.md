# fp — option-behaviour test matrix

<!-- Provenance: created by locally executed LLMs, instructed and orchestrated by
     Ulrich Eisenecker. This table is the specification for `fp`'s option surface:
     every row is one behavioural contract, ruled on by the owner (2026-12-20) and
     implemented by the table-driven suite in tests/test_cli_matrix.cpp. When code
     and table disagree, one of them is wrong — find out which before editing
     either. -->

Purpose: enumerate the behaviour of `fp` over its whole option surface as a numbered
table, so that (a) every combination has a documented expected outcome, (b) the
implementation test can be generated from — or checked against — this table, and
(c) the table itself becomes part of the testing documentation.

## How to read this table

- **IDs** `T001`… are unique and stable; refer to rows by ID.
- **Invocation** shows the arguments after `fp` (the program name is irrelevant
  except where a row says otherwise).
- **Input** describes the input file's state; **Dest** the destination's state.
  `(absent)` / `(exists)` / `(unreadable)` / `(missing)` / `(dir)` / `(dangling)`
  refer to the file the *suffixed* name resolves to, not the literal `-o` value.
- **Exit** uses the fixed taxonomy: 0 success, 1 usage error (the command line is
  wrong), 2 input unreadable, 3 output refused, 4 hashing, 5 unexpected.
- **Effect** describes stdout and the filesystem after the run.
- **Basis** cites the rule the expectation comes from: blueprint §3B (help wins
  immediately), D3 (console is hexadecimal only), D11 (guards compare resolved
  paths and fire before the input is read), D13 (`.sha256` suffix, appended once),
  the exit-code taxonomy (invariant 3), or *code* (a behaviour that exists in
  `src/cli.cpp` but is not covered by any published decision — flagged for your
  ruling where marked **?**).

Rows once marked **?** have all been settled by owner rulings of 2026-12-20;
the affected rows now cite **ruling** and note where a code change is required.

## A. Help — wins immediately, whatever else is on the command line

| ID | Invocation | Input | Dest | Exit | Effect | Basis |
|----|-----------|-------|------|------|--------|-------|
| T001 | `--help` | — | — | 0 | usage text on stdout; no files touched | §3B |
| T002 | `-?` | — | — | 1 | stderr names `'-?'` as an unknown option — the flag was **removed** by owner ruling (D26, 2026-12-22): zsh expands `?` as a glob and refuses to run the command, so the spelling is untypable unquoted; do not restore | ruling |
| T003 | `-h` | — | — | 0 | usage text | §3B |
| T004 | `-help` | — | — | 0 | usage text | §3B |
| T005 | `-b --help` | — | — | 0 | usage text on stdout; stderr note that `-b` was ignored — help returns before the D3 routing check, so `-b` never errors | §3B + **ruling** |
| T006 | `-b -o existing.bin --help` | exists | exists | 0 | usage text; stderr note that `-b` and `-o existing.bin` were ignored; `existing.bin` untouched — no guard runs | §3B + **ruling** |
| T007 | `input.txt -hex -b --help` | readable | — | 0 | usage text; stderr note that `input.txt`, `-hex` and `-b` were ignored — even a mutually-exclusive pair is moot once help wins | §3B + **ruling** |

## B. Usage errors at parse time — exit 1, nothing created, input untouched

| ID | Invocation | Input | Dest | Exit | Effect | Basis |
|----|-----------|-------|------|------|--------|-------|
| T010 | *(no arguments)* | — | — | 1 | "no input file given" on stderr | code |
| T011 | `-o out` | — | — | 1 | no input given; `-o` alone does not excuse it | code |
| T012 | `-o` | readable | — | 1 | "requires a file path" | code |
| T013 | `-o ""` | readable | — | 1 | "requires a non-empty file path" | code |
| T014 | `""` | — | — | 1 | "unexpected empty operand" | code |
| T015 | `-` | — | — | 1 | "standard input is not supported" | code |
| T016 | `-x` | readable | — | 1 | "unknown option '-x'" | code |
| T017 | `--nope` | readable | — | 1 | "unknown option '--nope'" | code |
| T018 | `a.txt b.txt` | readable | — | 1 | "unexpected extra operand 'b.txt'" | code |
| T019 | `-hex -b input.txt` | readable | — | 1 | "'-b' and '-hex' are mutually exclusive" | code |
| T020 | `-b -hex input.txt` | readable | — | 1 | same error — both orders rejected | code |
| T021 | `-b input.txt` | readable | — | 1 | "binary output requires '-o <path>'" — D3's whole point | D3 |
| T022 | `-b` | — | — | 1 | "no input file given" — the input check precedes the D3 check in the code; matches the owner's ruling that "no input" fires first | code + **ruling** |

## C. Format routing — what lands where, and in which form

Assume input is a small readable file with known content; digest `D` = its SHA-256,
`H` = the 64 lowercase hex characters of `D`.

| ID | Invocation | Input | Dest | Exit | Effect | Basis |
|----|-----------|-------|------|------|--------|-------|
| T030 | `input.txt` | readable | — | 0 | stdout: `H` + one newline; no files created | invariant 2 |
| T031 | `-hex input.txt` | readable | — | 0 | identical to T030 — explicit `-hex` on console changes nothing | D3 |
| T032 | `-o out` | readable | absent | 0 | creates `out.sha256` containing exactly the 32 raw bytes of `D`; stdout silent | D13, invariant 2 |
| T033 | `-hex -o out` | readable | absent | 0 | creates `out.sha256` containing `H` + newline (65 bytes) | D13 |
| T034 | `-b -o out` | readable | absent | 0 | creates `out.sha256` with 32 raw bytes — same as T032 | D13 |
| T035 | `--output out --hex` | readable | absent | 0 | long forms behave exactly like T033 | code |
| T036 | `-hex -hex input.txt` | readable | — | 0 | accepted; a flag repeated beyond its first specification is ignored (documented, not rejected) | **ruling** |
| T037 | `-b -b -o out` | readable | absent | 0 | accepted; a flag repeated beyond its first specification is ignored (documented, not rejected) | **ruling** |
| T038 | `-o a -o b input.txt` | readable | — | 1 | refused: only one output file may be specified; the message names both paths; neither file is created | **ruling 2026-12-20** (code change required) |
| T039 | `-o -x input.txt` | readable | — | 1 | refused: "the value of '-o' must not begin with '-'"; the message offers the workaround that works — `./-x`. Shell quoting is invisible to `fp` (the shell strips it), so it is documented, not suggested in the message | **ruling** (code change required) |

## D. Destination naming — the `.sha256` suffix rules (D13)

| ID | Invocation | Input | Dest (of the *resolved* name) | Exit | Effect | Basis |
|----|-----------|-------|------|------|--------|-------|
| T050 | `-o digest input.txt` | readable | absent | 0 | creates `digest.sha256` | D13 |
| T051 | `-o digest.sha256 input.txt` | readable | absent | 0 | creates `digest.sha256` — suffix not doubled | D13 |
| T052 | `-o digest.SHA256 input.txt` | readable | absent | 0 | creates `digest.SHA256` — the "already suffixed?" comparison is case-insensitive, so the chosen name is recognised and written as-is; stderr note: "treating '.SHA256' as an existing '.sha256' suffix". No filesystem case-sensitivity probe: no portable API exists for it, and rewriting the user's name would be its own surprise | **ruling 2026-12-20** (code change required) |
| T053 | `-o .sha256 input.txt` | readable | — | 1 | refused: the result would be the hidden file `.sha256.sha256`; the message says so and asks for a real name. (Owner: sweeping many files this way would silently pile onto one invisible file — an error beats a warning) | **ruling** (code change required) |
| T054 | `-o somedir/ input.txt` | readable | dir exists | 1 | refused: the path ends in a separator and would create the hidden file `somedir/.sha256` — same treatment as T053 (owner confirmed "same as T053") | **ruling** (code change required) |
| T055 | `-o somedir/nope input.txt` | readable | dir missing | 3 | refused with the message "output directory '…' does not exist" (a dedicated pre-check); exit stays 3 — the taxonomy's "the filesystem refused" | invariant 3 + **ruling** |
| T056 | `-o xyz input.txt.txt`… see note | readable | absent | 0 | `-o xyz` with input `xyz.txt` creates `xyz.sha256` — the D13 showcase case; **not** a self-overwrite (resolved names differ) | D13, D11 |
| T057 | `-o /abs/dir/out input.txt` | readable | absent | 0 | creates `/abs/dir/out.sha256` | D13 |
| T058 | `-o out.txt input.txt` | readable | absent | 0 | creates `out.txt.sha256` — any extension gets the suffix appended | D13 |

Note on T056: written as `-o xyz xyz.txt`; the row exists because it is the case
that motivated D13 and must stay un-regressed.

## E. Destination state and the overwrite guard (D11, invariant 8)

| ID | Invocation | Input | Dest | Exit | Effect | Basis |
|----|-----------|-------|------|------|--------|-------|
| T070 | `-o out input.txt` | readable | absent | 0 | creates `out.sha256` | D13 |
| T071 | `-o out input.txt` | readable | exists | 3 | refused; `out.sha256` byte-identical afterwards; **refusal happens before the input is read** (see T072) | inv. 3/8 |
| T072 | `-o out missing-input.txt` | missing | exists | 3 | exit 3, not 2 — proof the guard precedes any input reading | D11 |
| T073 | `-f -o out input.txt` | readable | exists | 0 | replaces `out.sha256` with the new digest | inv. 8 |
| T074 | `-f -o out input.txt` | readable | absent | 0 | `-f` with nothing to overwrite simply creates it | code |
| T075 | `-o out input.txt` | readable | dangling symlink | 3 | refused; the message names the destination as a symbolic link — `symlink_status` counts a dangling link as "something is there" | D11 + **ruling** |
| T076 | `-f -o out input.txt` | readable | dangling symlink | 3 | refused even with `-f`; the message informs that the destination is a symbolic link. `-f` replaces regular files (T073) but never writes *through* a link — live or dangling — because the bytes could land where the user never named | **ruling** (code change required) |
| T077 | `-o out input.txt` | readable | dir (a real directory sits at `out.sha256`) | 3 | refused by the *exists* guard — something is there; the open-failure path is never reached | invariant 3 |
| T078 | `-f input.txt` | readable | — | 0 | accepted; stderr note that `-f` was ignored because the output goes to the console; digest printed | **ruling** |
| T079 | `-f -b input.txt` | readable | — | 1 | the D3 rejection still fires — `-f` does not unlock binary-to-console | D3 |

## F. Identity guards — resolved-path comparisons (D11)

| ID | Invocation | Input | Dest | Exit | Effect | Basis |
|----|-----------|-------|------|------|--------|-------|
| T090 | `-o in in.sha256` (input already carries the suffix) | `in.sha256` readable | — | 1 | "input and output paths must be different"; refused before reading. Corrected from the draft, whose `-o in.txt input.txt` could never collide — the suffix rule turns the destination into `in.txt.sha256` first |
| T091 | `-o ./in in.sha256` | `in.sha256` readable | — | 1 | same file, different spelling — `weakly_canonical` sees through it | D11 |
| T092 | `-o digest digest.sha256` | `digest.sha256` readable | — | 1 | input already carries the suffix; `-o digest` resolves onto the input itself — rejected, **not** silently "re-created" | D11 + D13 |
| T093 | `-o out input.txt` | readable | absent | 0 | control case: near-miss names are not refused (see T056) | D11 |
| T094 | output resolves to the running executable | readable | — | 1 | "…is the executable itself" — triggered in the suite via the established mechanism (argv[0] handling); kept here for completeness | D11 |
| T095 | `-o in.txt input.txt` where `in.txt` is a symlink to `input.txt` | readable | — | 1 | refused; the message states that the paths resolve to the same file via a symbolic link | D11 + **ruling** |
| T096 | `in.txt in.txt` (no `-o`) | readable | — | 1 | the second operand is a usage error ("unexpected extra operand") — the write guards never fire without `-o`, but the line is still rejected as malformed. Corrected from the draft, which wrongly expected success | D11 + code |
| T097 | `-o out out.sha256` — the input **is** the would-be output | `out.sha256` readable | exists (it is the input) | 1 | guard order: the identity guard fires before the exists-guard, so the exit is 1, not 3, even though `out.sha256` both exists and equals the input; the message names both resolved paths. (The owner's scenario — plain `input.txt` plus an existing `out.sha256` without `-f` — is T071: exit 3, refused) | D11 + code |

## G. Input states

| ID | Invocation | Input | Dest | Exit | Effect | Basis |
|----|-----------|-------|------|------|--------|-------|
| T110 | `missing.txt` | missing | — | 2 | "cannot read input" — exit 2, never 3 (no destination involved) | inv. 3 |
| T111 | `noperm.bin` | unreadable (chmod 000) | — | 2 | input refused | inv. 3 |
| T112 | `empty.bin` | readable, empty | — | 0 | prints the known empty-content SHA-256 `e3b0c442…` + newline | NIST-adjacent |
| T113 | `-o out empty.bin` | readable, empty | absent | 0 | `out.sha256` gets the 32 raw bytes of the empty digest | D13 |
| T114 | `somedir` (a directory) | dir | — | 2 | refused with an explicit message: "input 'somedir' is a directory" — a dedicated pre-check, not a read failure | **ruling** (code change required) |
| T115 | `-hex -o "wird gelesen" "wird gelesen.txt"` (the harness passes each quoted name as ONE argv element, as any correct caller does) | readable, name with spaces/UTF-8 | absent | 0 | paths are byte sequences end-to-end; `wird gelesen.sha256` created (the `-o` value gains the suffix; the input's `.txt` stays). Corrected from the draft, which expected `wird gelesen.txt.sha256` | SUITE-SPEC §8 spirit |
| T116 | the same name typed unquoted in a shell, so it arrives as two operands | — | — | 1 | "unexpected extra operand" — with an improved message adding the hint that the *shell* needs the name quoted. `fp` cannot enforce quoting (the shell strips it before `fp` runs); nothing is processed or discarded — this is a refusal, not a silent drop | **ruling** (message change) |

## H. Selected multi-option combinations (coverage, not explosion)

Full cross-product would be thousands of rows repeating the same four rules;
these are the combinations where two or more rules interact.

| ID | Invocation | Input | Dest | Exit | Effect | Basis |
|----|-----------|-------|------|------|--------|-------|
| T130 | `-hex -f -o out input.txt` | readable | exists | 0 | hex form (65 bytes) replaces `out.sha256` | D13 + inv. 8 |
| T131 | `-b -f -o out input.txt` | readable | exists | 0 | binary form (32 bytes) replaces it | D13 + inv. 8 |
| T132 | `-hex -b -o out input.txt` | readable | absent | 1 | mutual exclusion beats everything, with or without `-o` | code |
| T133 | `--output out --force --hex input.txt` | readable | exists | 0 | all long forms ≡ T130 | code |
| T134 | `-f -o out missing.txt` | missing | exists | 2 | `-f` satisfies the exists-guard, so parsing proceeds and the *input* error surfaces as 2; the no-`-f` ordering (guard before any read, exit 3) is T072. Corrected from the draft, which forgot that `-f` was on the line | D11 + code |
| T135 | `-hex -o out -f input.txt` | readable | exists | 0 | flag order is irrelevant — `-f` may follow `-o` (the `-hex` makes the written form assertable; `-o` alone writes binary). Invocation corrected from the draft | code |
| T136 | `-hex -o out input.txt extra` | readable | absent | 1 | the extra operand is a usage error even with valid output options | code |
| T137 | `-o out.sha256 -hex input.txt` where `out.sha256` exists | readable | exists | 3 | suffix rule + exists-guard: resolved name already suffixed, still refused without `-f` | D13 + inv. 8 |
| T138 | `-b -o out missing.txt` | missing | absent | 2 | D3 satisfied (has `-o`) and an operand is present, so parsing succeeds; the *input-file* error then surfaces as 2. Corrected from the draft, whose `-b -o out` had no operand at all — that is a usage error (1), not an I/O error | inv. 3 |
| T139 | `-o out input.txt` run twice, second with `-f` | readable | exists (from run 1) | 0 | the natural user workflow: create, then refresh | D13 |

## V. The version flag (owner request, 2026-12-23)

`--version` adopts the suite tools' spelling and semantics: it prints
`fp <version>` — a FIXED product name, not the invoked one, because the
version identifies the product — and parsing stops at the flag. Unlike
help (D24), it is NOT pre-scanned: the command line is read left to right
and the first thing encountered wins.

| ID | Invocation | Input | Dest | Exit | Effect | Basis |
|----|-----------|-------|------|------|--------|-------|
| T200 | `--version` | — | — | 0 | stdout `fp 0.2.2`; no files touched | owner request |
| T201 | `in.txt --version` | readable | — | 0 | the version line; the operand before it is consumed, and nothing would follow it anyway | owner request + suite semantics |
| T202 | `-x --version` | — | — | 1 | stderr names `'-x'` as an unknown option — a bad option BEFORE the flag errors first; only help wins wherever it appears (D24) | owner request |

## Rulings of 2026-12-20 (all **?** rows settled)

1. **T022** — "no input file" fires first; the code already does this. No change.
2. **T036/T037** — repeated identical format flags: ignored beyond the first,
   documented, not rejected.
3. **T038** — a second `-o` is an **error** (exit 1), naming both paths.
4. **T039** — a `-o` value beginning with `-` is an **error** (exit 1) offering
   the `./-x` workaround; quoting is documented, not suggested (the shell strips
   quotes before `fp` sees anything).
5. **T052** — suffix comparison becomes **case-insensitive**; the chosen name is
   written as-is, with a stderr note. No filesystem case-sensitivity probe.
6. **T053/T054** — hidden-file outcomes (`.sha256` alone; trailing separator)
   are **errors** (exit 1).
7. **T055** — dedicated pre-check with the message "output directory '…' does
   not exist"; exit stays 3.
8. **T075/T095** — refusal messages name symbolic links explicitly.
9. **T076** — `-f` never writes through a symlink, dangling or live: refused
   with an explanatory message (exit 3).
10. **T078** — `-f` with console output: accepted (exit 0) with a stderr note
    that it was ignored.
11. **T114** — a directory as input is refused explicitly (exit 2).
12. **T115/T116** — quoting stays the shell's job; the extra-operand message
    gains the quoting hint.

The decision entries for the behaviour changes above are D20–D24 in
`docs/DECISIONS.md`, each written with its implementation commit.

## Relationship to the implementation

`tests/test_cli_matrix.cpp` is generated from this table: every row is one case
asserting exit code, the stdout/stderr contract and the post-run filesystem
state. The rows marked "code change required" under the 2026-12-20 rulings are
implemented under decision entries D20–D24 in [`DECISIONS.md`](DECISIONS.md).
When a future ruling changes a row, change the row and the test in the same
commit — the table is the spec, the test is the proof, and neither should drift
alone.