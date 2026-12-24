<!-- Provenance: created by locally executed LLMs, instructed and orchestrated by
     Ulrich Eisenecker. Open questions raised while building the suite's
     option-behaviour matrices. Each row was one decision for the owner; the
     matrix rows marked **?** pointed here. Settled questions keep their number
     and move into the list beneath, with the outcome; the matrices carry the
     ruled behaviour in their Basis columns. -->

# Suite open decisions — none open

Raised 2026-12-24 while enumerating the CLI surface of `fdf-dupes`,
`fdf-shared` and `fdf-diff` (the matrices:
[`TEST-MATRIX-FDF-DUPES.md`](TEST-MATRIX-FDF-DUPES.md) and siblings). All
four questions were ruled on 2026-12-24 and implemented the same day; two
operand behaviours were settled earlier by analogy from `fp`. **No question
is open** — this file now exists so a future matrix pass has somewhere to
put new questions, and so the settled ones stay traceable.

## Settled (all 2026-12-24; behaviour changes recorded under D28 in
## [`DECISIONS.md`](DECISIONS.md))

- **Q1 — help precedence: ruled "Yes!".** `fp`'s D24 adopted suite-wide: the
  parsers prescan for a help spelling, so help wins wherever it appears, and
  every word that lost to it is named on stderr in fp's wording verbatim
  (`note: ignored '…' - help takes precedence`). `--version` is not
  prescanned, so it loses to help and is named as ignored. Matrix rows
  DUP-005…007, SHR-005, DIF-005.
- **Q2 — `--null` under `--json`: ruled — inform the user, in the help too.**
  With both flags (either order) the run says on stderr:
  `note: '--null' is redundant with '--json' - the JSON output is not
  NUL-terminated`; exit code and stdout are untouched. The manual's `--null`
  entry now reads "(redundant with --json)" in all three tools. Matrix rows
  DUP-043, SHR-043, DIF-043.
- **Q3 — symlink as root: ruled — tell the user the path was a link.**
  `fdf-dupes linkdir` now says `'linkdir': is a symbolic link; links are not
  followed` (the two-root tools keep their `root A/B` naming); a plain file
  still says "is not a directory". Matrix row DUP-032.
- **Q4 — header key: ruled "yes" — the spec bends to the code.** Spec §8's
  example now writes `as_of=`, matching all three tools' headers and the
  JSON field name.
- Empty operand and `-` (pre-Q-numbering, settled by analogy): adopted from
  `fp` T014/T015 (commit `19b4a24`) — `unexpected empty operand` and
  `standard input is not supported`, exit 1.
- Repeated identical flags (`--json --json`): ignored beyond the first, per
  `fp` T036/T037 — decided by analogy, documented in the matrices.
- `--sort` values stay case-sensitive (`--sort=GROUPSIZE` is an error):
  decided by analogy with `fp`'s case-sensitive flag vocabulary.
- The two diagnostic-message defects found while building the matrices
  (truncated `--head-probe` value; doubled tool name) were fixed and pinned
  in commit `58e366f`.

## Gaps — all closed

- **G1/G2** (spec §10): unreadable directories and unreadable files were
  counted in the core but printed nowhere. The owner, asked, ruled that the
  paths themselves should be **listed**, not merely counted (2026-12-24);
  implemented the same day under D29 in [`DECISIONS.md`](DECISIONS.md) —
  stderr lines per path plus `unreadable_directories` / `unreadable_files`
  arrays in every JSON record. The spec's "and in the header" half remains
  deferred, recorded under D29.