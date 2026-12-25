# CI, GitHub Pages, and reading build results

<!-- Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.
     Reusable: YES. GitHub Actions, GitHub Pages and the unauthenticated REST API behave the same in any
     repository, and the traps recorded here — a green deploy that serves the wrong site, cached negative
     lookups, a cancelled job that is not a failed one — are not specific to this project. Adapt before
     use: the repository name, the workflow and job names, and the run numbers quoted as evidence.
     Last verified: 2026-12-14. -->

Documentation set introduced by [`AGENTS.md`](../AGENTS.md); that file is the index. Moved here from
`AGENTS.md` on 2026-12-14.

## Release workflow (`.github/workflows/release.yml`)

Added 2026-12-25 with the first binary release (D36). Annotated tags matching `v*.*.*` build the four
binaries on three platforms and attach them to a GitHub Release; `workflow_dispatch` runs the same builds
and uploads the artifacts **without** creating a release, which is how the workflow is exercised before
any tag exists. A tag that does not match the pattern (e.g. `v0.0.0-test`) is the dry-run vehicle:
full build, no public release. Per platform: Linux and macOS build the pinned OpenSSL from upstream
source and link it **statically** into the binaries (`make all` with `OPENSSL_CFLAGS`/`OPENSSL_LIBS`
overridden on the command line — the Makefile's pkg-config defaults are only defaults); Windows builds
through MSYS2's UCRT toolchain and the project's CMake path (`FINGERPRINT_BUILD_FULL=ON`, static
OpenSSL from MSYS2's package). Every platform smoke-tests its binaries — `--version`, plus `fp`
fingerprinting `README.md` against the platform's own digest tool — before packaging. Each archive
carries `fp`, the three suite tools, and a `SHA256SUMS.txt` whose digests `fp` produced itself.

## CI (`.github/workflows/ci.yml`)

Matrix: `ubuntu-24.04` + `g++`/libstdc++, and `macos-15` + Apple clang/libc++. Steps: dependency
script → `-Werror` build → unit tests → end-to-end digest compared against the platform's own
`sha256sum` / `shasum -a 256` → docs. The runners are **older than the local dev toolchains** — measured
on 2026-12-06: ubuntu-24.04 has GCC 13.3.0, macos-15 has Apple clang 17.0.0 (local is Apple clang 21 and
Homebrew clang 23 / GCC 16). So CI is the portability check, not a copy of the laptop; if an older
libstdc++ surfaces a new warning, fix forward rather than relaxing `-Werror`.

**A green probe does not mean a green build.** `scripts/probe-cxx23.sh` compiles its own snippets and never
includes project headers, so it cannot see the language gate or anything else in `include/`. Finding F6 is
exactly that case: all `required` features probed fine on GCC 13 while no translation unit could compile.

**A cancelled macOS job is usually GitHub's arm64 runner capacity, not your code.** Measured 2026-12-22 and
2026-12-23 (three occurrences in three days): the `macOS / Apple clang + libc++` job never started and was
cancelled with the public annotations "The job was not acquired by Runner of type hosted even after multiple
attempts" and "Due to capacity constraints, jobs targeting macOS arm64 runners may experience longer queue
times" — `scripts/ci-status.sh` prints exactly these without a token. The Linux job is unaffected (x64
runners have capacity). Before treating such a cancellation as a regression: read the annotations, remember
the local `make gates` already ran the same clang++/`-Werror` gates on this arm64 Mac, and re-run the job
from the Actions UI. Only investigate the code if the annotations say something else.

**Doxygen on Linux CI is pinned to 1.18.0** by `scripts/setup-dev.sh` (apt's 1.9.8 parses Markdown
differently — finding F7) and cached under `doxygen-1.18.0-linux-<arch>`, so the ~115 MB archive is fetched
once per key rather than per run. When bumping it, keep `DOXYGEN_PIN`, the note in `Makefile` and F7 aligned.

**`.github/workflows/docs.yml` builds and publishes `doc/html` to GitHub Pages** via
`actions/upload-pages-artifact` + `actions/deploy-pages`, **on every push to `main`** plus manual dispatch.
Pages source has been **GitHub Actions** since 2026-12-12, which is what makes a push trigger safe; while the
setting read *Deploy from a branch* the same trigger lost the race every other time and was withheld rather
than leaving red on `main`. The history below explains why this file is emphatic about probing. One Linux job, not the CI matrix: publishing produces one site,
and building it with the same pinned Doxygen as the gate means students read output from a parser the
repository has actually verified.

**A green Pages deploy does not mean your content is what is served.** Measured on 2026-12-11: `docs.yml`
ran green, `deploy-pages` reported success, GitHub's own "pages build and deployment" run was green — and the
URL still served a **Jekyll-rendered README** instead of the Doxygen site. Evidence that settles it in ten
seconds, neither of which is the deploy status:

```console
$ curl -s https://<user>.github.io/fingerprint/ | grep -o '<meta name="generator"[^>]*>'
  <meta name="generator" content="Jekyll v3.10.0" />   # not Doxygen → wrong pipeline is serving
$ curl -s -o /dev/null -w '%{http_code}\n' https://<user>.github.io/fingerprint/annotated.html
  404                                                  # a real page in doc/html, absent from the site
```

The root URL returning **200 with correct-looking content is not evidence** — GitHub's branch-based build
renders `README.md` into an `index.html` that looks plausible. Probe a *sub-page* and read the generator tag.
Two related traps found while diagnosing it: GitHub Pages **ignores query strings in cache keys**, so
`?cb=12345` does not bypass anything, and negative lookups are cached — an `age:` header near 1300 on a 404
means you are being served a stale miss recorded before the deploy, which is why probing files that were never
requested before is the honest test. **While Pages built from a branch rather than from Actions, closing this
was outside every agent's reach** — and do not be misled by an occasional success, which happened here: on one push
`deploy-pages` won the race and the site genuinely served `Doxygen 1.18.0` with every sub-page returning 200;
on the very next push it lost, run #4 failed outright, and the URL was Jekyll again minutes later. So neither
a green `Docs` run nor a correct-looking live page was durable evidence while the branch pipeline existed — it
rebuilt on every push to `main` and overwrote whatever Actions published. The remedy was one setting (Pages →
Source → *GitHub Actions*), applied by the owner on 2026-12-12.

**Closed 2026-12-12, verified by probe rather than by deploy status.** `Docs` run #5 on `a1a07bf` published the
doc set: the root generator reads `Doxygen 1.18.0`, and `annotated.html`, `search/search.js`, `md_AGENTS.html`
and `md_docs_2CPP23-COMPATIBILITY.html` all answer 200 at `age: 0`. No "pages build and deployment" run
appeared for that push, so the branch pipeline is gone and the race cannot recur while the setting stays on
GitHub Actions. README now carries the URL. Keep probing after future deploys regardless — this record was
fooled once by a green run plus a plausible-looking root page.

**A failed `Docs` run does not take the site down, and a correct-looking site is therefore not evidence that
the latest push was published.** Measured on 2026-12-12: `Docs` #5 succeeded and put Doxygen live; the very next
push's `Docs` #6 failed with `No artifacts named "github-pages" were found for this workflow run` from
`deploy-pages`, while every probe still returned `Doxygen 1.18.0` at `age: 0`. Those probes were reading run #5's
artifact — the deployment simply never replaced it. So after any push, check that **that push's** `Docs` run
turned green; probing content alone cannot tell a fresh success from an unchanged stale one.

The failure was not about content: identical steps had succeeded minutes earlier on the same workflow file, and
the annotation text is GitHub's own "…Is githubstatus.com reporting issues with Pages or Actions? Please re-run"
wording. Treat `No artifacts named "github-pages"` as an artifact-store or API hiccup first — re-run before
suspecting the workflow. If it recurs on a fresh commit, then suspect the `upload-pages-artifact@v5` /
`deploy-pages@v5` pairing instead.

Two consequences for anyone verifying the published site:

- **Generated filenames differ between Doxygen builds of the same version.** Homebrew's 1.18.0 here emits
  `md__a_g_e_n_t_s.html`; CI's pinned 1.18.0 archive emits `md_AGENTS.html`. Same reported version, different
  markdown page names — so never conclude from a local build that a live URL is broken (or vice versa), and
  prefer linking stable pages (`index.html`, `annotated.html`, `classes.html`) over generated ones.
- **`make docs` does not clean `doc/html`.** Stale pages survive Doxygen upgrades, so the local tree can hold
  pages the current version would not generate — including pages built from files that exist only locally,
  since Doxygen reads `docs/` without consulting `.gitignore`. The published site is built from a git
  checkout, so it cannot contain them; verify against the live URL rather than assuming either way.


**Reading CI results.** The repository has been **public since 2026-12-10**, which changes what an agent can
verify alone: unauthenticated `GET`s against the REST API answer `200` (measured, not assumed).

| Endpoint | Unauthenticated? | Gives you |
|---|---|---|
| `/repos/OWNER/REPO` | yes | repository visibility (`private`) and the live **About** text in `description` |
| `/repos/…/actions/runs` | yes | run number, status, conclusion, `head_sha`, commit subject |
| `/repos/…/commits/<sha>/check-runs` | yes | per matrix job conclusion + annotation count |
| `/repos/…/check-runs/<id>/annotations` | yes | the failure text, e.g. "Process completed with exit code 2." |
| `/repos/…/actions/runs/<id>/jobs` | **no — 404** | step-by-step results |
| `/repos/…/actions/runs/<id>/logs` | **no — 403** | the actual build log |

So an agent can answer "is `main` red, and on which commit?" without troubling the owner, and should check
after pushing rather than assuming. Step-level detail still needs the owner (or a token, which constraint 3 in AGENTS.md
does not authorise fetching for this). Two cautions that survive the change: check **which commit a run
tested** before believing it — `workflow_dispatch` runs the default branch as it stood when the button was
pressed, so a red run can predate the fix; and an annotation's message is often just "Process completed with
exit code 2.", which names neither file nor cause. Reproduce locally instead of guessing from that: extract
the tested commit with `git archive <sha> | tar -x -C <scratch>` and build it there, which keeps the working
tree untouched and answers the question in about a second — that is how D11's root cause was found.

Closed: finding F3 (measured CI evidence, 2026-12-06; verbatim reports kept in `docs/probes/`). Findings F6
and F7 — on **2026-12-07 CI went fully green** on both matrix jobs after the language-gate fix and the
Doxygen pin; runs #1–#21 were red for those two reasons, never because of a defect in the code. Tagged as
`v0.1.1` on 2026-12-07 (see `PROJECT.md`, *Releases*); `v0.1.0` predates the gate fix and is not a clean release.
Also closed 2026-12-07 by the owner: whether D8 still stands — exceptions stay. Closed 2026-12-12: open task 7,
API documentation published to GitHub Pages; see **CI** for the probe evidence and why deploy status alone was
never sufficient.
