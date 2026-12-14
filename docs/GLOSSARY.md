# Glossary

<!-- Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.
     Reusable: PARTLY — the entries marked project-specific belong to this repository only.
     Last verified: 2026-12-14. -->

Documentation set introduced by [`AGENTS.md`](../AGENTS.md); that file is the index. Terms used across
these files, in one place, so that a reader does not have to infer them from context.

**corpus** — the code base the style profile was measured on. It is deliberately unnamed here: the
profile's rules are stated so they can be applied without knowing it. Aggregate measurements about it
survive; its layout and file names were removed as not relevant to this repository.

**profile `SPECIALIZED`** — the resolved identity of the style profile in
`docs/FORMATTING_GUIDELINES.md`: snake_case naming, Doxygen comments, 80 columns, 3-space indent, Allman
braces. The profile describes several profiles; this one is the resolved answer.

**Variant A / Variant B** — the profile's two naming conventions. **B** (`snake_case`) is the default
this repository nominally follows; **A** (camelCase/PascalCase) is the documented alternative, kept for
legacy code. Note that constraint 7 in `AGENTS.md` overrides B for the public API: its types are
PascalCase and its constants keep the `k` spelling.

**[F] / [A] / [—]** — enforcement tags on profile rules. **[F]**: a formatter enforces it. **[A]**: only
an agent can do it (naming, comments, semantics). **[—]**: neither tool can, so it needs review. The
distinction matters because `make format-check` can only ever speak to **[F]** rules.

**`fp`** — the executable's name. It was `fingerprint` until the owner asked for something shorter
(decision D13); documentation written before that date may still say `fingerprint`.

**`D` entries** — decision-log entries in [`docs/DECISIONS.md`](DECISIONS.md), numbered and dated.
"D9" means the naming decision; they are append-only, so a superseded entry stays and a new one explains
it. Refer to them by number, never by "the earlier decision".

**`F` findings** — dated findings in [`docs/CPP23-COMPATIBILITY.md`](CPP23-COMPATIBILITY.md), recorded
when a measurement contradicted an assumption. **F7** is the one most likely to bite an editor: Doxygen's
Markdown parser differs between versions, so a file can build locally and abort in CI.

**doc set** — the files Doxygen processes (`INPUT` in the `Doxyfile`, plus the exclusion list). Links
between members resolve; a relative link to a file outside the set does not, and `WARN_AS_ERROR` turns
that into a build abort. Excluded members are therefore linked by absolute URL.

**hard constraints** — the numbered rules in `AGENTS.md` set by the owner: write access limited to this
repository root, no package installation without asking, credentials used only for this repository.
They bind before any file here is read.

**blueprint** — `blueprint/BLUEPRINT.md`, the original requirements document, produced by the dialog in
`docs/HISTORY.md`. It is history, not live instructions, and is deliberately kept outside the doc set.

**definition of done** — the gate list in `AGENTS.md`: the builds, tests, docs and format checks that
must pass before a commit is pushed. It is a list, not a judgement call.
