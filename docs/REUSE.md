# Reuse — what may be carried into another repository

<!-- Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.
     Reusable: YES. The method described here is generic; the table below describes this repository.
     Last verified: 2026-12-14. -->

Documentation set introduced by [`AGENTS.md`](../AGENTS.md); that file is the index.

## Why this file exists

Parts of this repository are written to be copied. That goal needs a mechanism rather than good
intentions, because a copied file carries its old claims with it: version numbers, dates, repository
names, and measurements taken on one machine at one moment. Two concrete failures from this repository
show the cost of copying carelessly — a claim that `docs/HISTORY.md` named a private code base was
repeated everywhere as fact and turned out never to have been verified, and a file's provenance header
asserted "vendored verbatim, wording must not be edited" long after the wording had been changed. Both
were found only because someone checked.

So: **every file below states whether it is reusable, and a reusable file states what to adapt.**

## The table

| File | Reusable | What to adapt before trusting it |
|---|---|---|
| [`docs/TOOLCHAIN.md`](TOOLCHAIN.md) | **yes** | the clone URL and owner handle; every tool version quoted; each dated measurement — re-run them on your toolchain |
| [`docs/CI_AND_PAGES.md`](CI_AND_PAGES.md) | **yes** | repository and workflow names; job names; the run numbers cited as evidence |
| [`docs/TESTING.md`](TESTING.md) | partly | Catch2 version specifics and the helper fixtures; the discipline transfers, the matcher names may not |
| [`docs/CPP23-COMPATIBILITY.md`](CPP23-COMPATIBILITY.md) | shape only | everything dated and every version; regenerate with `scripts/probe-cxx23.sh --all` |
| [`docs/DECISIONS.md`](DECISIONS.md) | shape only | none — this is this project's history; copying entries would misreport it |
| [`docs/PROJECT.md`](PROJECT.md) | shape only | none — About text, transcript rules and release conventions are this repository's identity |
| [`docs/GLOSSARY.md`](GLOSSARY.md) | partly | terms that belong to this project (`corpus`, the variants, the `D`/`F` references) |
| [`AGENTS.md`](../AGENTS.md) | shape only | the constraints are this project's contract with its owner; another project sets its own |
| [`docs/FORMATTING_GUIDELINES.md`](https://github.com/UlrichEisenecker/fingerprint/blob/main/docs/FORMATTING_GUIDELINES.md) | **yes, as a whole** | it is a standalone style profile; it is measured on a code base that is not named, so it travels as-is |

## The convention each reusable file follows

A reusable file opens with a provenance comment stating four things: who created it, **whether it is
reusable**, what must be adapted, and **the date it was last verified**. That date matters more than it
looks: knowledge about compilers and CI decays, and an undated finding is indistinguishable from a
current one. When you re-verify something, update the date in the same commit.

Placeholders in these files are written as plain upper-case words rather than angle brackets, on purpose:
a bare angle-bracketed name in Markdown is treated as an HTML tag by GitHub and by Doxygen and silently
disappears, which is why `docs/HISTORY.md` had to wrap its placeholders in code spans.

## When you copy something

1. Copy the file, its provenance comment and the licence — the content was created under Apache-2.0 with
   the authorship claim in `NOTICE`, and that claim must travel with the text.
2. Re-verify the dated claims you intend to rely on, and set the date to the day you did.
3. Delete the rest rather than leaving it aspirational: a stale claim that looks current is the specific
   failure this file exists to prevent.
