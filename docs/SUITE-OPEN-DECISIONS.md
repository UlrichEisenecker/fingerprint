<!-- Provenance: created by locally executed LLMs, instructed and orchestrated by
     Ulrich Eisenecker. Open questions raised while building the suite's
     option-behaviour matrices. Each row is one decision for the owner; the
     matrix rows marked **?** point here. Settled questions move into the
     matrix's Basis column (and, when they change behaviour, the decision log)
     and are deleted from this file. -->

# Suite open decisions — awaiting owner ruling

Raised 2026-12-24 while enumerating the CLI surface of `fdf-dupes`,
`fdf-shared` and `fdf-diff` (the matrices:
[`TEST-MATRIX-FDF-DUPES.md`](TEST-MATRIX-FDF-DUPES.md) and siblings). Q1 was
ruled the same day ("Yes!") and implemented; the empty-operand and `-`
behaviours were settled by analogy and implemented as well. Everything below
is genuinely open and **not** implemented. Question numbers are stable: a
settled question keeps its number and moves to the list beneath.

## The questions

| # | Question | Current behaviour (measured 2026-12-24) | `fp` precedent | Recommendation |
|---|----------|------------------------------------------|----------------|----------------|
| Q2 | **Is `--null` silently ignored under `--json`?** | `--json --null` produces JSON; `--null` has no effect and no word is spoken. | D24's diagnostics half: any option that ends up ignored is named on stderr, so nobody believes it helped. | **Name it on stderr** ("note: ignored '--null' — JSON output is not NUL-terminated"), exit code unchanged. An error would be harsher than `fp`'s precedent for the same shape. |
| Q3 | **Should a symlink given as the root say so?** | `fdf-dupes linkdir` (a link to a directory) exits 2 with `'linkdir': is not a directory` — true, but it does not tell the user the path was a link. | No `fp` precedent (single input file, no link-as-input case). | **Optional, low priority.** Either keep the current message (a link is genuinely "not a directory" to a tool that never follows links, spec §10) or add the distinction ("is a symbolic link; links are not followed"). Your call; both are defensible. |
| Q4 | **Header key `as_of=` or the spec's `as-of=`?** | All three tools print `# tool=… version=… as_of=…`; the JSON field is also `as_of`. Spec §8's example writes `as-of=`. | — | **Amend the spec example to `as_of=`** — the code is consistent across stdout and JSON, and the underscore matches the JSON field name; changing the code would break anyone already parsing the header. |

## Already settled (no action needed)

- **Q1 — help precedence: ruled 2026-12-24 ("Yes!").** `fp`'s D24 adopted
  suite-wide: the parsers prescan for a help spelling, so help wins wherever
  it appears, and every word that lost to it is named on stderr in fp's
  wording verbatim (`note: ignored '…' - help takes precedence`). `--version`
  is not prescanned, so it loses to help and is named as ignored. Implemented
  in all three parsers, pinned by each tool's "help wins wherever it appears"
  test case; matrix rows DUP-005…007, SHR-005, DIF-005 record the outcome.
- Empty operand and `-`: adopted from `fp` T014/T015 on 2026-12-24
  (commit `19b4a24`), pinned in all three tools' CLI tests.
- Repeated identical flags (`--json --json`): ignored beyond the first, per
  `fp` T036/T037 — decided by analogy, documented in the matrices.
- `--sort` values stay case-sensitive (`--sort=GROUPSIZE` is an error):
  decided by analogy with `fp`'s case-sensitive flag vocabulary.
- The two diagnostic-message defects found while building the matrices
  (truncated `--head-probe` value; doubled tool name) were fixed and pinned
  in commit `58e366f`.

## Gaps that are not questions

- **G1/G2** (spec §10): unreadable directories and unreadable files are
  counted in the core but printed nowhere. Implementation work against the
  approved spec — no decision needed, tracked in the dupes matrix.