<!-- Provenance: created by locally executed LLMs, instructed and orchestrated by
     Ulrich Eisenecker. Open questions raised while building the suite's
     option-behaviour matrices. Each row is one decision for the owner; the
     matrix rows marked **?** point here. Settled questions move into the
     matrix's Basis column (and, when they change behaviour, the decision log)
     and are deleted from this file. -->

# Suite open decisions — awaiting owner ruling

Raised 2026-12-24 while enumerating the CLI surface of `fdf-dupes`,
`fdf-shared` and `fdf-diff` (the matrices:
[`TEST-MATRIX-FDF-DUPES.md`](TEST-MATRIX-FDF-DUPES.md) and siblings). Two
operand behaviours that differed from `fp`'s ruled contracts were settled by
analogy and implemented the same day (empty operand → `unexpected empty
operand`; `-` → `standard input is not supported`); everything below is
genuinely open and **not** implemented.

## The questions

| # | Question | Current behaviour (measured 2026-12-24) | `fp` precedent | Recommendation |
|---|----------|------------------------------------------|----------------|----------------|
| Q1 | **Does help win wherever it appears, as in `fp`?** | The parser reads left to right. `--help --nonsense` exits 1 on the unknown option; `--help --version` prints the version (`--version` returns immediately, so it beats an earlier `--help`). | D24: `fp` pre-scans for a help flag, so help wins everywhere; D24's second half also names options a help request caused to be ignored ("note: ignored '…'"). | **Adopt D24 for all three tools**, notes included. The suite's own help-vocabulary ruling (2026-12-22) already argues for one vocabulary repo-wide; precedence is the visible remainder. Cost: a pre-scan plus the note in three parsers, plus matrix rows DUP-005…007 tightening. |
| Q2 | **Is `--null` silently ignored under `--json`?** | `--json --null` produces JSON; `--null` has no effect and no word is spoken. | D24's diagnostics half: any option that ends up ignored is named on stderr, so nobody believes it helped. | **Name it on stderr** ("note: ignored '--null' — JSON output is not NUL-terminated"), exit code unchanged. An error would be harsher than `fp`'s precedent for the same shape. |
| Q3 | **Should a symlink given as the root say so?** | `fdf-dupes linkdir` (a link to a directory) exits 2 with `'linkdir': is not a directory` — true, but it does not tell the user the path was a link. | No `fp` precedent (single input file, no link-as-input case). | **Optional, low priority.** Either keep the current message (a link is genuinely "not a directory" to a tool that never follows links, spec §10) or add the distinction ("is a symbolic link; links are not followed"). Your call; both are defensible. |
| Q4 | **Header key `as_of=` or the spec's `as-of=`?** | All three tools print `# tool=… version=… as_of=…`; the JSON field is also `as_of`. Spec §8's example writes `as-of=`. | — | **Amend the spec example to `as_of=`** — the code is consistent across stdout and JSON, and the underscore matches the JSON field name; changing the code would break anyone already parsing the header. |

## Already settled (no action needed)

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