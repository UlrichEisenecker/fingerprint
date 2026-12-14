<!-- Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker. -->

# Proposal: more than one executable in this repository

> **Published 2026-12-14**, by explicit owner instruction. This file was local-only until then: on
> 2026-12-07 the owner directed that the proposal stay out of the remote repository, and it was kept
> untracked through `.git/info/exclude`. That instruction is reversed. The objection recorded below — an
> untracked file does not survive disk loss, against a repository whose rule is that everything needed
> to continue work lives on GitHub — is therefore no longer true of this file.

**Status: superseded by [`SUITE-SPEC.md`](SUITE-SPEC.md), which is now approved.** This document keeps
its value as the record of *why* the suite was conceived: the use cases, and the reasoning that made
three executables preferable to one. No code, build rule or test exists for any of it as of
2026-12-14. Where the two disagree, the spec governs — including the tool names, which were chosen
later (`fdf-dupes`, `fdf-shared`, `fdf-diff`) and which this document still calls by their older names.
`blueprint/BLUEPRINT.md` stays the historical requirements document for `fingerprint` alone — new
capabilities would get their own requirements here once approved, rather than being retro-edited
into the blueprint.

Requested by the owner on 2026-12-07 and written up by a locally executed LLM from that request;
the wording of the three tool descriptions below is the owner's, kept close to the original.

## What was asked for

One repository, four executables: the existing `fingerprint` plus three more targets. Names are the
owner's working names and are explicitly open for discussion — they should be "well recognizable,
intentional, and not collide with existing names".

| Working name | Short | What it does (owner's description) |
|---|---|---|
| `duplicated_files_in_one_directory` | `dupf1dir` | Structured list of files that are duplicates within one directory, traversed recursively if specified. |
| `duplicated_file_in_two_directores` | `dupf2dir` | Same job for two directories: structured list of files duplicated between a first and a second directory, recursive traversal optional. |
| `semantic_diff_for_directories` | `sdiff4dirs` | Structured output of (a) files occurring only in the first directory and under which names, (b) files occurring in both — possibly under different names but with identical content — and their names, (c) files occurring only in the second directory and under which names. |

## Why this is architecturally one problem, not three

All three are projections of a single computation: **walk a set of trees, group entries by content
identity, emit a structured view**. The differences are the input arity (one tree vs two) and which
projection of the grouping is printed:

- `dupf1dir` — groups of size greater than one *within* one tree.
- `dupf2dir` — groups that straddle two trees.
- `sdiff4dirs` — the full three-way partition by content identity (only-first / both / only-second),
  which is close to a superset: given it, the other two are corollaries rather than separate work.

And all three already depend on the primitive this repository exists to provide: a SHA-256 digest of
file contents with the CLI and error conventions documented in `README.md`. So the open design
question is not *whether* one repo can host four binaries — it plainly can — but **how much of the
walk, group, compare and report logic is shared**, because three near-copies of that logic would be
the code-level version of the duplicated-source-of-truth problem this repository keeps having to fix
in its documentation.

## Decisions needed before any implementation (owner's call)

1. **Shared core or separate programs.** Options: a static library target that all four executables
   link; one multi-call binary with subcommands (`fingerprint dup-one-dir ...`, git/busybox style);
   or independent binaries. The middle option removes the naming-collision problem entirely and gives
   shared flags, `--help` and version reporting for free; the first keeps separate command names.
2. **Output format.** "Structured" needs a concrete answer: JSON (machine-parseable, but no JSON
   library is currently a dependency — adding one means a package-manager install, which constraint 2
   requires asking about first), TSV/CSV (needs nothing, diffs and pipes well, awkward for nested
   groups), or fixed group blocks. One format should be chosen once for all four tools.
3. **Exit codes must not collide with the existing table.** `README.md` already allocates 0 success,
   1 usage error, 2 input unreadable, 3 output unwritable, 4 hashing failed, 5 unexpected failure. A
   grep-style convention (nonzero when duplicates are found) would therefore read as a *usage error*.
   Recommendation: findings are data on stdout and exit stays 0; errors keep the existing meanings,
   extended per tool if needed — decided once, documented in one shared table.
4. **What "duplicate" means**, since it decides the core API: hard links (same inode — duplicates, or
   reported as a distinct kind?), symbolic links (follow or not), empty files (all identical to each
   other, so normally excluded or special-cased), special files such as FIFOs and device nodes
   (usually skipped), permission-denied directories (skip with a note on stderr, or fail), hidden
   files, and whether traversal crosses filesystem boundaries.
5. **Determinism.** Output order must be stable (sorted by path in byte order) or the tools cannot be
   tested by comparing output, nor diffed between runs. Filenames that contain newlines argue for an
   optional NUL-separated mode, as `find -print0` does.
6. **Names.** See the discussion below; nothing here is decided.

## Naming notes recorded for the owner's decision

- `sdiff4dirs` shares its stem with a real tool: GNU diffutils ships **`sdiff`** (interactive
  side-by-side merge). The exact string is free, but tab completion and man-page lookups will meet
  `sdiff` first. Names in this space that are already taken by other tools and should be avoided:
  `fdupes`, `jdupes`, `rdfind`, `rdiff` (librsync), `rmlint`, `duff`, `dedup`, `dircmp` (occupied in
  mindshare by Python's `filecmp.dircmp`). Also avoid any short stem that shadows a core utility
  (`df`, `du`, `diff`).
- `dupf1dir` and `dupf2dir` differ from each other by a single character, which is unfriendly to
  typing, shell history, tab completion and log grepping. The digit-for-word style (`f1`, `4dirs`)
  also reads differently from the sober single word `fingerprint` already used here.

## The owner's actual use cases (2026-12-07, second conversation)

The owner confirmed the plan: start from the existing `fingerprint` core and build the three
capabilities on top of it. What each is *for*:

1. **Find content clones to delete.** One directory tree (recursive optional); output n entries, each
   naming two or more files with full paths, so a later human decision picks which copy to keep.
   Real scale: one volume holding about 3.5 TiB, duplicates spread across directories, sometimes under
   the same name and sometimes under different names.
2. **Find what has already been copied between two trees**, possibly on different media — ignoring
   names entirely — plus which files exist only in the first or only in the second. Feeds a decision to
   copy more, or delete from one side.
3. **Audit an agent that reorganised files.** An agent reads and renames large numbers of files into a
   brand-new result directory (never in place). The tool then compares original against new by content
   and produces the three lists — only-original, in-both-under-maybe-different-names, only-new. Those
   lists are cross-checked against the agent's own report; unexplained entries mean the audit fails,
   and only a passing audit justifies deleting the original directory.

The owner noted the multiplicity problem in use case 2 themselves: with tuples of content-identical
names, intra-tree duplicates repeat — `dir1/a`, `dir1/b` (equal) plus `dir2/c` (also equal) would yield
both `(dir1/a, dir2/c)` and `(dir1/b, dir2/c)`. They suggested either a combined list or a nested one.
They also observed the three programs could be one program that infers its job from how many directories
are given, or three programs sharing identical machinery underneath, with per-tool flags made redundant
by the tool's own name.

## Proposed model: equivalence classes over the union of roots

The multiplicity problem disappears if the core never emits pairs. It computes **content-identity
classes across all input roots at once**, and each class lists its members tagged by root:

```
class sha256=3f9a…  size=1048576
  A: dir1/a   dir1/b
  B: dir2/c
```

Every requested view is then a projection of that one list, with no duplication and no pair explosion:

| Use case | Projection |
|---|---|
| Clones in one tree | classes touching one root with two or more members |
| Already copied between two trees | classes touching both roots |
| Three-way comparison / audit | classes partitioned by which roots they touch: only-A, both, only-B |

For use case 3 the third projection is exactly the evidence needed: an entry in only-new means content
the agent produced that has no origin in the original tree — the suspicious case the owner described.
Two limits worth stating plainly, because someone may delete terabytes on the strength of this output:
content comparison cannot distinguish *renamed* from *edited and renamed*; a modified file appears as
one unmatched entry on each side, never as "changed". And the tool reports **unexplained**, not
**wrong** — judging whether an unexplained entry is acceptable stays with the owner.

## Scale, corrected by the owner (2026-12-07)

The owner clarified: **tens of thousands of files**, total data up to **3.5 TiB** in one case. That is
roughly 10^4 to 10^5 entries, so average file size is on the order of tens to hundreds of megabytes —
large media-like files, not vast numbers of small ones. This corrects an assumption above:

- **Memory and path storage are non-issues.** Holding 10^5 paths plus a hash each is tens of megabytes.
  In-memory grouping by size then hash is fine; the external-sort design mentioned earlier is **not
  needed** for these workloads. It would only come back if file counts reached the millions.
- **The bottleneck is byte throughput, full stop.** 3.5 TiB read once is about 3.8 TB decimal: roughly
  32 minutes at 2 GB/s (external NVMe), about 2 hours at 500 MB/s, and 5 to 7 hours at 150-200 MB/s
  (spinning external disks). Hashing is usually not the limit on Apple silicon — SHA-256 runs at several
  GB/s with the hardware extension — but on an Intel Mac without it, software SHA-256 tops out around
  300-600 MB/s and can become the bottleneck; measure before assuming I/O dominates.
- **Never hash first; partial hashing pays unusually well here.** Funnel: stat everything, bucket by
  size, keep only sizes with candidates on the relevant side(s), probe the head of each remaining file,
  and only then compute a full SHA-256. Probing the first few MiB of a ~400 MB file costs about one
  percent and eliminates almost all full reads. The funnel applies to use case 3 as well, since a size
  present in only one tree can never match anything there.
- **Progress reporting and resumability move from nice-to-have to required.** A five-hour scan of
  external media will be interrupted. With only 10^4 to 10^5 entries, a checkpoint recording device,
  inode, size, modification time and hash makes resume trivial — but its validity assumes the tree is
  not modified during the scan, so results must carry an "as of" stamp, which matters for use case 3.
- **Concurrency depends on the medium, not the file count.** Few very large files means little to
  parallelise across on a single spinning disk (seek thrash), while SSDs and RAID gain a lot. Expose a
  jobs flag rather than guessing.
- **The stakes per clone are high.** At hundreds of megabytes each, choosing the wrong copy to delete is
  expensive in space and the hard-link / APFS-clone accounting above stops being a footnote.

Verified in the existing code: `calculate_fingerprint` already consumes the stream in fixed chunks
(`src/crypto.cpp`), so arbitrarily large files are safe memory-wise. Its chunk is 64 KiB, which is fine
for one file from the command line but means roughly 57 million read calls for 3.5 TiB; a bulk path
should use megabyte-scale reads instead of changing the single-file tool's behaviour.

## Platform facts that shape the implementation (macOS)

Throughput and funnel strategy are covered above; what follows is specific to the platform and to file
system semantics.

- **Identical content does not mean deleting frees space.** Hard links share blocks and are detectable
  via device plus inode, so they should be reported as their own category rather than as duplicates.
  APFS clones (copy-on-write) also share blocks but have *separate* inodes, and macOS exposes no reliable
  public API to ask whether a file is a clone — so the tool must **not** claim per-file space savings.
  Space reclaimed should be measured with `df` before and after, not asserted from metadata. Promising a
  number the tool cannot compute would be worse than admitting the limit.
- **Inode identity needs device plus inode**, since use case 2 spans media and inode numbers repeat
  across devices.
- **macOS noise**: AppleDouble `._` files, `.DS_Store`, extended attributes and snapshots all appear as
  duplicates or unmatched entries. They need an explicit policy (exclude by default with a flag to
  include) rather than being discovered mid-audit.
- Sparse files can be content-equal while occupying different disk space, which again decouples
  "duplicate" from "space saved".

## Naming direction after the use cases were clarified

Unifying everything under one binary named `fingerprint` would mean either a breaking change to the
released single-file CLI (v0.1.x documents `fingerprint <file>`) or an inconsistent interface mixing
flags and subcommands. Separate binaries over one shared static core avoids both, keeps each tool's flag
surface minimal exactly as the owner suggested, and a common prefix groups them in listings and tab
completion. The names were finally chosen by the owner on 2026-12-14: `fdf-dupes`, `fdf-shared`,
`fdf-diff` (earlier drafts used `fingerprint-dup`, `fingerprint-across`, `fingerprint-reconcile`).

That third name is worth a note, because it went against this document's own argument. It preferred
*reconcile*: use case 3 is an audit — accounting's meaning of reconciling two sets of records — while
"diff" invites the expectation of line-level differences, which the tool never shows. The owner's own
term from the original request was *semantic diff for directories*, and that vocabulary won. The caveat
stands and is restated in the spec: `fdf-diff` partitions two trees by content identity; it never
compares file contents line by line.

## Owner's answers to the open questions (2026-12-07, third conversation)

**Environment matrix — all of it can happen.** One volume is network-attached over what the owner
believes is 10 Gb or 100 Gb Ethernet; other data sits on NTFS and on Apple filesystems. Very large
runs will be split into chunks rather than pointed at everything at once.

**Scale range is wide.** From a directory with about a hundred small files up to the multi-terabyte
case, including trees of mid-size PDFs and JPG photographs. So the design must not assume either end.

**No resumability in v1.** A runtime of a few hours is acceptable for very large data sets.
Consequence: drop checkpointing; keep progress reporting, an "as of" timestamp, and graceful partial
output on interruption or memory exhaustion.

**Trees are treated as quiescent during a run**, so hashes computed within one run may be trusted.

**Symbolic links**: report them as symlinks and exclude them from classification in the directory where
the link sits; the real file is handled wherever it actually exists. Implementation consequences worth
noting now: traversal must never follow directory symlinks (loops such as a link to `..` would recurse
forever — track visited directories by device plus inode), broken links need their own category, and a
link whose target lies outside every scanned root can only be reported, not processed.

**Hidden files**: an explicit option must exist. Recommended default is *include everything*, with
repeatable `--exclude` patterns and a preset for macOS noise (`.DS_Store`, AppleDouble `._*`) — in an
audit tool silence is more dangerous than clutter, so omissions should never be the default.

**Hardware target**: MacBook Pro M3 Max, 128 GiB RAM. Keeping all working data resident is therefore
realistic by a wide margin (see memory policy below). Multi-threading may be explored if it buys
speed; oneTBB was named as a candidate library — note that adopting it means a new dependency and so
requires the owner's explicit consent under constraint 2, and that C++23 `std::execution` is *not*
available at the CI floor (libstdc++ 13 / libc++ 17), which rules out the standard-library answer.

## Memory policy and internal data structures (design discussion)

**Budget enforcement.** The owner wants a hard memory ceiling with an error message plus partial output
naming where processing stopped. Polling free RAM is unreliable — other processes move it constantly —
so enforce our own budget instead: allocate everything through `std::pmr` with a monotonic buffer
resource over a fixed arena sized by a flag, which makes exceeding the budget a deterministic,
catchable failure rather than luck. C++23 and both CI toolchains have `std::pmr`. At this scale the
guard is insurance rather than a live concern: 10^5 files at roughly 80 bytes of bookkeeping each is
single-digit megabytes.

**Partial output must be unmistakable.** A truncated result that looks complete would be dangerous in
use case 3, where someone may delete terabytes on the strength of it. So incomplete runs need an
explicit marker in the output (incomplete flag plus the path where processing stopped) *and* a distinct
exit code.

**Correction to the sorted-map reasoning.** The reasoning that an `unordered_map` would need linear
search for duplicate keys is not right: hashing a key and finding it is average constant time — that
is what the container is for, and only a flat `std::vector` scan would be linear. Since SHA-256 has
already been computed, deriving a cheap hash of the digest bytes costs nothing. Sorting is needed only
to make *output* deterministic and readable, and that is better done once at render time than by
maintaining an ordered tree through the whole run; `std::map` additionally costs a pointer-chasing walk
and a per-node allocation on every insert. There is also a subtlety: ordering groups by digest scrambles
paths, whereas diffable output wants paths in byte order — so classification should use
`std::unordered_map<Digest, Group>` and the writer should sort members by path before emitting.

**Digest keys** should be fixed-size byte arrays (`std::array<std::byte, 32>`) with a custom hash,
never hex strings: 64 bytes plus an allocation per entry for text that is only needed at output time.

**Path storage — the owner's interning idea, simplified.** The goal (store each directory prefix once)
is sound and cheap to get without building a pointer tree: during traversal keep a stack of current
directories, record each directory as one flat entry with an index to its parent, and store per file
only `(directory_index, name)`. Paths are reconstructed by walking parent indices at output time. Same
benefit, no tree management, cache-friendly — and at 10^5 files the saving is megabytes on a machine
with 128 GiB, so it should be done only where it does not complicate the code.

**Where threading would actually pay.** The owner's instinct is right that it matters when disk is not
the bottleneck — and on this hardware that case is real: an M3 Max hashes SHA-256 at several GB/s per
core with the hardware extension, so a fast NVMe or a 10/100 GbE NAS can outrun one core. A second and
less obvious case is the *metadata walk* on network storage, where per-operation latency dominates: a
few thousand `stat` calls at about a millisecond each is minutes of waiting that parallel directory
traversal removes even when hashing stays single-threaded. Recommendation for v1: keep one thread but
structure the work as an explicit queue of files so classification can be parallelised later without
redesigning, then measure before adding a dependency. Determinism must survive any threading — merge
per-thread results and sort before output, so results do not depend on thread count.

**Filesystem differences degrade only link reporting.** Because identity is the digest, comparing an
NTFS volume against APFS or a NAS mount is unaffected by filesystem differences. What degrades is
hard-link detection: inode numbers are synthetic on NTFS and exFAT under macOS, so `(dev, ino)` should
be treated as best effort and each root's capability reported in the output header rather than assumed.

## Still open: one application or three

Not yet decided by the owner. Recommendation recorded here: **one shared core plus three thin
executables sharing a name prefix**, because it avoids breaking the released single-file CLI, keeps
each tool's flag surface minimal (the owner's own argument that names absorb flags), and gives each
tool an explicit output contract that can be tested separately. A single binary with subcommands is
cleaner architecturally but implies a breaking v0.2.0 for `fingerprint <file>`; the busybox trick of
one artifact dispatching on `argv[0]` gets both names from one binary at the cost of making it less
obvious which code path ran, and is probably not worth it here.

## Repository mechanics this would touch (for cost assessment, not yet done)

- `Makefile` currently names one binary (`BIN := $(BUILD)/fingerprint`) plus a test binary; four
  executables need an explicit target list and per-tool test binaries, and `make all` / `make test`
  must cover every one of them.
- CI cost: the matrix is two OSes per push plus a weekly probe. More test binaries means more time
  per run — still minutes rather than tens of minutes, but it is multiplied by every push, so worth
  stating before agreeing to it (the owner has flagged CI cost as a concern).
- Tests need real directory trees with known duplicates; they must live in the existing scratch
  convention (`$TMPDIR/fingerprint-tests/`) and clean up after themselves — constraint 1.
- Every new source file needs the provenance header line (constraint 4), and `README.md` would grow a
  flag table per tool.
- The repository's identity text would become inaccurate: the GitHub About field and README describe a
  "SHA-256 file fingerprint CLI". A four-tool suite needs new wording, and the About field is plain
  text capped at 350 characters (see `AGENTS.md`).

## Provenance

This document, like everything else in this repository, was written by a locally executed LLM on
instruction from Ulrich Eisenecker; not a single line here was written by hand.
