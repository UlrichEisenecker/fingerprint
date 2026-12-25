<!-- Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker. -->

# Spec: `fdf-dupes`, `fdf-shared`, `fdf-diff`

> **Published 2026-12-14**, by explicit owner instruction. Until then this file was local-only: on
> 2026-12-07 the owner directed that the suite's design stay out of the remote repository, and it was
> excluded from git and from Doxygen's `INPUT` accordingly. That instruction is reversed, so the
> "does not survive disk loss" complaint in `SUITE-PROPOSAL.md` no longer applies either.

**Status: v1.0, approved — and implemented.** All three tools exist over `libfdfcore`, built on
`bionic/fdf-suite` and merged to `main` on 2026-12-25; the option contracts live in the three
`TEST-MATRIX-FDF-*.md` files and the README carries the flag and exit-code tables §12 asked for.
(Stale-claim correction, 2026-12-25: this line used to read "No code exists for any of it yet" —
true when written, false ever since the implementation caught up, and exactly the defect class the
repository records elsewhere.) Decisions marked *(owner)* were made by
the owner; items still marked *(proposed)* are this agent's recommendation and need explicit
confirmation. The design questions in §14 are settled apart from the shared library's name. Written by
a locally executed LLM from the owner's stated requirements. Revised 2026-12-14: the three names, the
memory-budget default, the empty-file policy, the TSV escaping scheme, the branch strategy, and
publication.

## 1. Scope and non-goals

Report-only tools. They **never** delete, rename, move, link or modify any scanned file — the owner
makes those decisions afterwards, which is the entire point of use case 3 (auditing an agent before
deleting an original). Also out of scope for v1: resumability *(owner: a few hours per run is
acceptable)*, archive/extract handling, content-level diffing inside files, and any claim about disk
space saved.

## 2. Three executables over one shared core *(owner chose three)*

```
libfdfcore.a           walk → funnel → classify → render   (no main)
fp                     existing single-file digest; refactored to link the core, behaviour unchanged
                       [deferred 2026-12-25, owner ruling D32: fp still links its own library half —
                        the refactor is its own change, not suite cleanup]
fdf-dupes              one root   → classes with two or more members inside it
fdf-shared             two roots  → classes touching both roots
fdf-diff               two roots  → only-first / both / only-second, for auditing an agent's report
```

The owner chose these names on 2026-12-14, replacing the earlier `fingerprint-dup` /
`fingerprint-across` / `fingerprint-reconcile`. The reasoning generalises past this suite: a name that
encodes the *technique* is a poor name once the technique is evident from the tool's behaviour, whereas
`fdf` — finding duplicate files — states the purpose that survives a change of implementation. The
prefix does collision work too: bare short words are mostly taken, and `audit` was verified to exist at
`/usr/sbin/audit` on macOS. Checked as free on this machine, in Homebrew and in Debian: `fdf`,
`fdf-dupes`, `fdf-shared`, `fdf-diff`. That is not a guarantee about every ecosystem.

The existing CLI must not change — it is released and specified by the blueprint — and it is now called
**`fp`**, renamed from `fingerprint` on 2026-12-10 (decision D13). An earlier draft of this file still
said `fingerprint`; that staleness is corrected here rather than left to mislead.

## 3. Portability requirements *(owner: do not design for Apple Silicon)*

- Portable C++23 only, bounded by the CI floor (libstdc++ 13 / libc++ 17). No ARM or Apple-specific
  intrinsics, no `<sys/apfs.h>`, no vendor extensions in portable code.
- Anything platform-specific lives behind one small capability module and must degrade to *unknown*
  rather than guess — for example hard-link detection is reliable on APFS/ext4 but inode numbers are
  synthetic on NTFS and exFAT under macOS, so each root's capability is reported, never assumed.
- `std::pmr` is allowed (standard, present at the floor). **oneTBB is not used in v1** *(owner agreed:
  start single-threaded, measure, then decide)*; it is installed locally at version 2023.2.0, but
  linking it later adds a dependency that must also be provisioned on both CI images and would need
  the owner's consent under constraint 2 for any local install change.

## 4. Core model: equivalence classes over the union of roots

The core computes content-identity classes across all input roots at once. A class record holds the
digest, the size, and its members; each member carries root id, directory index and filename. Pairs are
never emitted — that is what prevents the multiplicity explosion in use case 2 (see `SUITE-PROPOSAL.md`).

| Tool | Projection of the same classes |
|---|---|
| `fdf-dupes` | classes touching one root with two or more members |
| `fdf-shared` | classes touching both roots |
| `fdf-diff` | classes partitioned by roots touched: only-first, both, only-second |

## 5. Algorithm and run semantics

Funnel, in order: stat everything → bucket by size → keep sizes with candidates on the relevant side(s)
→ probe the head of each remaining file (a few MiB; about one percent of a large file) → full SHA-256
only for what survives. Never hash first.

### 5.1 Why `--head-probe` exists, and what its values mean *(owner ruling, 2026-12-23: keep)*

The probe is the funnel's **cost filter**. Two files with different first bytes cannot be duplicates,
so a candidate whose probed head differs from its same-size peers is discarded *before* any full
SHA-256 runs; only equal heads pay for the full hash. The option therefore tunes one thing — how
much of each candidate is read before that decision — and nothing else.

**What the values mean.** `K`, `M`, `G` are unit suffixes, not size categories: each multiplies the
number written before it, on the 1024 basis (`K` = kibibyte = 1024 bytes, `M` = mebibyte,
`G` = gibibyte), the same convention as `du -h`, `ls -lh` and `find -size`. A bare number is plain
bytes. So `512K` reads 524 288 bytes per candidate, `4M` the default 4 194 304 bytes (4 MiB), and
`--head-probe=1` reads one byte. The default is the owner's decision of 2026-12-15
(`kHeadProbeBytes` in `include/fdf/funnel.hpp` records it).

**When it pays, and when it does not.** The probe pays when many same-size candidates have
*different* content: every head mismatch skips a full hash of a possibly large file. It is overhead
when candidates are smaller than the probe — there the head pass reads the whole file and the full
hash runs regardless — so trees of small files (books, code) gain little, while trees of large
files (media, images, archives) gain a lot. Block and cluster alignment is **not** a concern: the
probe is a single sequential read per file, which the filesystem services in whole blocks whatever
the requested length; an unaligned value costs at most one extra partial block per file.

**The guarantee, and the evidence rule.** The flag may change what a run *costs*, never what it
*reports* — that is asserted by `tests/fdf/head_probe_test.cpp`, so a wrong value can only make the
misuser's own run slower, never wrong. On 2026-12-23 the owner considered dropping the option
entirely and ruled to keep it, on the grounds recorded here and in that test. The evidence that would
justify changing the default later is a real run's **discrimination ratio** — how many files the
probe discarded against how many it passed on — which is why the report counts them instead of only
returning candidates. Read those counts before retuning or removing anything.

Long runs must print progress to stderr (files scanned, bytes read, classes found — roughly every N
seconds), stamp output with an **as-of** timestamp and elapsed time, and treat the tree as quiescent
*(owner)* during a run. Interruption or budget exhaustion produces partial output that is unmistakably
partial: `incomplete` set true plus `stopped_at` naming the last path processed *(owner asked for the
location explicitly)* — because in use case 3 a truncated result mistaken for ground truth could cause
data loss.

## 6. Internal data structures

- Key type `Digest = std::array<std::byte, 32>` with a custom hash; never hex strings as keys.
- Classification uses `std::unordered_map<Digest, Group>` — average constant-time lookup, no ordering
  cost during the run. Determinism comes from sorting at render time (members by path byte order), not
  from an ordered container; this also keeps output independent of any future thread count.
- Paths: flat directory table where each entry stores its parent index, plus per-file `(dir_index,
  name)`. Reconstruct on output by walking parents. This is the owner's prefix-interning idea without a
  pointer tree. At 10^5 files total bookkeeping is single-digit megabytes.

## 7. Memory budget *(owner requirement)*

`--max-memory=<bytes>` with **no fixed default** *(owner, 2026-12-14)*: the default is auto-detected
from the memory available to the process and clamped to a floor, so a run scales to the machine it runs
on instead of being timid on a 128 GiB workstation. Enforced by allocating through `std::pmr` over a
fixed arena, so exceeding the budget is deterministic and catchable rather than left to what other
processes are doing — the OS never becomes the component that says no. On exhaustion: message to stderr,
partial output marked incomplete with the path where processing stopped, distinct exit code (below).

*(proposed, unconfirmed)* a 1 GiB floor and a ceiling expressed as a fraction of available memory; the
exact numbers are an implementation detail to be recorded here once measured on both CI images, not
something to argue about in the abstract.

## 8. Output contract *(owner confirmed TSV long form plus JSON)*

Default **TSV** = tab-separated values, *long* form: one line per file, grouped by shared digest, so a
set of names is simply all lines sharing that key and no field ever needs an embedded separator.

```
# tool=fdf-dupes version=0.2.0 as_of=2026-12-07T14:03:11+01:00 incomplete=false
# root=A path=/Volumes/Data
digest	size	root	path
3f9a…c1	1048576	A	dir1/a
3f9a…c1	1048576	A	dir1/b
```

`--json` emits the same data as classes with member arrays, hand-written — no JSON dependency is added.
Ordering is byte-order by root then path; identical inputs give byte-identical output (tested). Paths
containing tabs or newlines are escaped in TSV with **backslash escapes** — `\t`, `\n`, `\r` — the
documented default *(owner, 2026-12-14)*. On POSIX, `\\` is escaped along with them, so the field stays
unambiguous even when a filename legitimately contains a backslash; on Windows the backslash passes
through *(owner amendment, 2026-12-25, D34)* — there it is the path separator and can never appear in a
filename, so path fields print their real separators. It is a convention, not a guarantee: a reader has
to know it to interpret it.
`--null` offers NUL-terminated records in the style of `find -print0` for exactness without reading
escapes, and **JSON is the lossless format** — it escapes by rule, and a JSON reader needs no convention
at all. The three are a ladder rather than equivalents: TSV for reading and pipes, `--null` for shell
tools, JSON for programs.

A path that is not valid UTF-8 passes through TSV and `--null` as raw bytes, and is escaped in JSON as
`\u` sequences over those bytes *(owner, 2026-12-15)* — lossless, though the result may not be readable as
text. Filenames are byte sequences on every filesystem this suite targets, so this is met in practice
rather than in theory, and a consumer that decodes JSON as text should expect to see escapes there.

### 8.1 The human-readable text report *(owner ruling, 2026-12-21)*

After using `fdf-shared` on real data (65 561 entries, 1 490 shared classes), the owner ruled that the
default text report must be readable in an 80-column terminal. Three changes, all confined to the
**default text form** — `--json` and `--null` keep their exact formats from §8:

1. **No digest column.** A 64-character hex string wrapped every row; the digest identifies content the
   reader cannot act on by eye. `--json` remains the lossless format and still carries it. (Columns are
   now `category  size  [root]  path`.)
2. **Group markers.** Every row of a content group is prefixed `- ` or `* `, alternating per group in
   output order. Two adjacent groups can never share a glyph, so a symbol change is always a group
   boundary and a repeated symbol always the same group. ASCII only, so every platform's terminal renders
   it identically (an earlier ■/● proposal died on ambiguous-width glyphs).
3. **Blank lines between groups**, so each class is its own visual block.

Scope: `fdf-shared` and `fdf-dupes`, whose reports are emitted in content-group order. **`fdf-diff` keeps
digest-free columns but gets no markers and no blank lines** — its rows arrive in walk order and the tool
"reports files, not groups", so a marker claiming a group boundary would be a lie; markers belong to a
report that is actually grouped. Consequence, accepted by the owner: the default text form is no longer
pure TSV (marker prefix, blank lines). It remains one row per file with tab-separated fields; `--null`
and `--json` are the machine interfaces.

## 9. Exit codes — one policy for all four tools

Existing meanings stay: 0 success, 1 usage error, 2 input unreadable, 3 output unwritable, 4 hashing
failed, 5 unexpected failure. **Findings never change the exit code** — duplicates found is data, not an
error, and a grep-style nonzero would read as misuse here. *(Proposed)* additions: 6 memory budget
exceeded, 7 interrupted with partial output. One shared table documented once in `README.md`.

## 10. Filesystem semantics policy

- **Symlinks** *(owner)*: never followed for traversal or hashing; reported as symlinks and excluded
  from classification where they sit; the real file is handled wherever it actually exists. Reporting is
  on by default and can only be suppressed by an explicit flag such as `--suppress-symlink-report`
  *(owner's refinement)*. Broken links and links whose target lies outside every scanned root are their
  own categories, reported not processed. Traversal guards against loops by tracking visited
  directories via device plus inode.
- **Hidden files** *(owner agreed)*: included by default; repeatable `--exclude=PATTERN`, plus a preset
  for macOS noise (`.DS_Store`, AppleDouble `._*`). Omissions are never the silent default — in an audit
  tool silence is worse than clutter.
- **Hard links**: reported as their own category, not as duplicates, with per-root capability stated;
  no space-saving claims, since APFS clones cannot be identified reliably through public API. Measure
  reclaimed space with `df` before and after instead.
- **Empty files** *(owner, 2026-12-14)*: included, but a class of them is **summarised as a count**
  rather than listing every member. Every empty file shares one digest, so on a large drive they collapse
  into a single class that could hold millions of members — correct, unreadable, and able to swamp the
  output. Completeness survives; the noise does not. *(proposed)* a flag to list the members explicitly.
- **Unreadable directories**: skip, count, report on stderr and in the header — a single denied
  directory must not kill a five-hour scan; if strictness is wanted, `--strict` makes it exit 2.

## 11. Testing strategy

Catch2 unit tests over small synthetic trees created under the existing scratch convention
(`$TMPDIR/fingerprint-tests/`) and cleaned up — constraint 1. Golden TSV fixtures per tool; a determinism
test that runs twice and compares bytes; explicit cases for symlinks, empty files, unreadable dirs,
paths containing tabs/newlines, and the owner's `dir1/a`, `dir1/b` vs `dir2/c` multiplicity example. No
real user data in CI. Any future threading must preserve byte-identical output at every thread count.

## 12. Build and repository mechanics

Explicit Makefile target list (four binaries plus per-tool test binaries); `make all` and `make test`
cover every one. New headers land under **`include/fdf/`**, with namespace `fdf` *(owner, 2026-12-15)*,
inside the `include` directory that is already in Doxygen's `INPUT`, so documenting them needs no
configuration change. The existing `include/fingerprint/` headers belong to the released `fp` CLI and are
untouched: the rename applies to the suite, not to shipped code. README
grows a flag table per tool and the shared exit-code table; every new file gets the provenance header
(constraint 4). The GitHub About text becomes inaccurate ("SHA-256 file fingerprint CLI") and would
need new wording applied by the owner through the web UI. CI cost grows with more test binaries across
two OSes — still minutes, but paid on every push.

## 13. Phasing

M0 spec approved *(owner)* → M1 core: walk, funnel, classify, render, with unit tests and no CLI →
M2 `fdf-dupes` end to end → M3 `fdf-shared` → M4 `fdf-diff` → M5 measure throughput on real media and
only then decide on threading. Each milestone green on both CI jobs before the next starts.

All of it happens on one branch, `bionic/fdf-suite`, covering M1 and M2 *(owner, 2026-12-14)*; a new
branch is split off at M3 so each tool's work stays reviewable and revertible on its own.

*(Superseded in practice, 2026-12-25: the split never happened — all three tools, the matrices and
the D27–D30 rulings were built and verified on the single `bionic/fdf-suite` branch, and that branch
merged to `main` on 2026-12-25. The reviewability argument kept its force through the commit
granularity rather than through branch splits; recording it here so no agent hunts for the M3
branch that never existed.)*

## 14. Open items needing the owner

The deferral imposed on 2026-12-12 was lifted the same day. Everything it covered is now answered, and
the only question left standing is the one raised afterwards, in item 5.

1. ~~Confirm or replace the three names~~ — **decided**: `fdf-dupes`, `fdf-shared`, `fdf-diff` (§2).
2. ~~Publication policy~~ — **decided**: published on the owner's instruction, so these files now live in
   git and in the generated doc set. The reason they were kept local was that an untracked file does not
   survive disk loss; that argument is gone, and so is the exclusion from Doxygen's `INPUT`.
3. ~~Branch name~~ — **decided**: a single `bionic/fdf-suite` for M1 and M2, split at M3 (§13).
4. Split — all three **decided**. **(a)** the memory default is auto-detected with a floor (§7).
   **(b)** an empty-file class is summarised as a count (§10). **(c)** TSV uses backslash escapes, `--null`
   gives exactness, and JSON is the lossless format (§8), settled 2026-12-14 after the owner had
   overlooked it once. With that, nothing in the design blocks M1: the output writer finally has a
   contract to aim at.
5. ~~whether the shared library should shed its `fingerprint`-based name~~ — **decided 2026-12-15**:
   `libfdfcore.a`, headers under `include/fdf/`, namespace `fdf`. Every design question this specification
   raised is now settled, and implementation on `bionic/fdf-suite` has no outstanding dependency.
