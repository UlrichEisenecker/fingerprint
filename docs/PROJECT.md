# Project identity: About text, published transcript, releases

<!-- Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.
     Reusable: NO. This records this project's identity and history; the SHAPE may be copied, the
     content may not — none of it means anything outside this repository. -->

Documentation set introduced by [`AGENTS.md`](../AGENTS.md); that file is the index.

## Repository description (GitHub "About")

Canonical text for the repository's About field, kept here so it survives machine changes — **updated
2026-12-25** for the suite merge, applied by the owner through the GitHub web UI and verified by
read-back the same day (339 characters, `description` field answered 200 unauthenticated):

> SHA-256 fingerprint CLI plus a read-only duplicate-file suite (fdf-dupes, fdf-shared, fdf-diff) in
> C++23. This repository demonstrates code and documentation creation with locally executed LLMs: not a
> single line is written by hand — every change is requested from and performed by an LLM, instructed and
> orchestrated by &#64;UlrichEisenecker.

(The handle is written as the HTML entity `&#64;` because Doxygen treats a leading `@` as a command;
both GitHub and the generated docs render it as `@UlrichEisenecker`.)

The text it replaces (2026-12-06 through 2026-12-25) described only `fp` — "SHA-256 file fingerprint
CLI in C++23 …" — and became inaccurate the moment the suite landed, exactly as SUITE-SPEC §12
predicted. The previously mentioned 213-character short variant was never recorded in this file and is
retired with the old canonical text; the 350-character cap above is the constraint any future variant
must respect.

Applying it requires the GitHub web UI or a repo-scoped token that the owner supplies; the SSH key used
for `git push` cannot call the REST API. Do not go looking for other credentials to do this (constraint
3) — ask instead.

Status: **closed**. First applied by the owner through the GitHub web UI on 2026-12-06 and declared complete
by the owner the same day; re-applied on 2026-12-25 with the suite text above. Treat the field as the
owner's — do not re-open it, and do not go looking for a token that would let an agent change it.

**The original evidence rule is obsolete.** This section used to read that only the owner could see the
field, because the repository was private and anonymous reads of its metadata returned `Not Found`. That
stopped being true when the owner made the repository public on 2026-12-10. Measured on 2026-12-12, and
again on 2026-12-25 after the re-application: an unauthenticated request to
`/repos/UlrichEisenecker/fingerprint` answers 200 with `private` false, and its `description` field holds
the canonical text above — 339 characters as of 2026-12-25, with `&#64;` rendered as `@`. Any agent
can therefore read the field back without credentials: reading needs no token, only *writing* does, so
constraint 3 still forbids hunting for one. Which other routes answer anonymously is recorded once, in
[`CI_AND_PAGES.md`](CI_AND_PAGES.md) under *Reading CI results*, rather than repeated here.

The task remains closed on its own merits — the live text matches this file — not because checking it is
impossible. That single manual step was never a violation of constraint 5 in AGENTS.md either, since that constraint
concerns files inside the repository and the About field is not one.

When supplying text for that field, hand the owner a plain-text block: GitHub renders the description as
plain text (no Markdown, no HTML) and caps it at 350 characters, so markup would show up literally and
eat the budget. The canonical text above is 339 characters as of 2026-12-25.

## Published design transcript (`docs/HISTORY.md`)

The complete dialog — nine prompts, ten answers — between the owner and a locally executed LLM (a small
model, about 5.25 GiB) that produced `blueprint/BLUEPRINT.md` (then named `workflows/AGENTS.md`).
Published for completeness, pedagogy and historical interest.

Rules for agents:

- Treat it as a **primary source**: never rewrite its wording, reflow its paragraphs or "correct" the
  statements it holds that have since been superseded (it still shows §4 allowing binary output to the
  console). Clarify in README/AGENTS instead of touching the transcript.
- When the transcript says "AGENT.md" or "AGENTS.md" it means the blueprint, now at
  `blueprint/BLUEPRINT.md`. Do not update those mentions: they are quoted history, and renaming them
  would misreport what was on screen during the dialog.
- The one permitted change class is **syntax for tooling**, and only where rendered wording is unchanged.
  Keep GitHub's rendering identical: wrap placeholders in code spans (a bare \<name\> in Markdown is
  treated as an HTML tag by GitHub and silently disappears), and turn LaTeX math such as `$\rightarrow$`
  into the Unicode character it already renders as. Never reflow paragraphs or "fix" prose. Log every such
  edit here with date and content.
  Applied so far, all 2026-12-06: three placeholders wrapped in code spans; 30 LaTeX math spans converted
  to → / × — **except two `$>0$` spans that remain unconverted**, so "all" would be wrong. An intermediate
  pass also re-escaped those placeholders as `\<input_file\>` for the sake of an old Doxygen; that was
  reverted the same day once the transcript left the generated doc set, and it is recorded here because a
  reader comparing revisions will see it.
- Primary sources are exempt from the per-file provenance header of constraint 4 in AGENTS.md; their context lives
  here and in README. Apply the same pattern to any further transcript: verbatim file plus a pointer.
- It is **not** part of the generated doc set: `Doxyfile` excludes `*/docs/HISTORY.md`, because its C++
  fragments (`std::array<>`, `$>0$`) are misparsed as link requests by Doxygen older than ~1.18 and
  `WARN_AS_ERROR` makes that fatal on ubuntu-24.04 (apt ships 1.9.8). Link to it with the absolute GitHub
  URL, never a relative path: Doxygen resolves a relative `.md` link against `INPUT`, so an excluded
  target becomes an unresolvable `\ref` and aborts the docs build as well.
- **Scan before publishing.** The existing transcript was checked on 2026-12-06 for tokens, private keys,
  credentials and personal data (none found). Repeat that scan for any newly added dialog *before*
  committing it — a published transcript cannot be un-published cleanly.


---

**Releases** are annotated tags, and **the newest tag is the current release**. Ask git rather than this
file: `git describe --tags --abbrev=0` for the local answer, `git ls-remote --tags origin` for what is
actually published. Deliberately no "current version" sentence lives here — any such claim goes stale the
moment a tag is cut, and an agent that trusts it over git repeats the `v0.1.0` mistake. Cut tags as
annotated (`git tag -a`) and push them with the branch; if the branch has not moved, push the tag on its
own (`git push origin <tag>`), since `--follow-tags` carries nothing then. Do not re-tag: moving a
published tag rewrites history for anyone who has already cloned it.

Since 2026-12-25 (D36) releases also carry **built binaries**: a tag matching `v*.*.*` triggers
`.github/workflows/release.yml`, which builds the four binaries on three platforms and attaches them
to the GitHub Release — the workflow's mechanics live in [`CI_AND_PAGES.md`](CI_AND_PAGES.md), and the
version all four binaries report is the repository's one common version (D35).

History of the tags, as past-tense fact (this part does not rot). Only the two instructive ones are
listed; **every tag carries a full annotation, and that is where release history lives** — read it with
`git tag -n99` or `git show <tag>`. Do not extend the list below per release: a second copy of what git
already stores is exactly the duplication this section was rewritten to remove.

- **`v0.1.0`** — cut 2026-12-06, and **not a clean release**: its commit's Linux job could not compile at
  all (finding F6), while "green" meant green *locally*. Kept as evidence of how that happened; it is not
  a usable baseline.
- **`v0.1.1`** — cut 2026-12-07 at `f9bea88`, the first release taken from a CI-green tree, so every later
  tag inherits its baseline. The owner's green report names `f7ff94e`; the two commits between them touch
  only documentation and a cache step in the weekly workflow — no source, headers, tests, `Makefile` or
  `Doxyfile` — so the buildable artifact is the one CI verified.

