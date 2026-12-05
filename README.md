# fingerprint

Command-line tool that computes a collision-resistant SHA-256 fingerprint of a file's
contents, implementing the blueprint in `workflows/AGENTS.md`.

[![CI](https://github.com/UlrichEisenecker/fingerprint/actions/workflows/ci.yml/badge.svg)](https://github.com/UlrichEisenecker/fingerprint/actions/workflows/ci.yml)

```console
$ fingerprint README.md
9f2c1d...e7a0            # 64-character hex digest on stdout
```

## Build and test

Requires a **C++23** compiler (Apple clang 16+, LLVM clang 18+, or GCC 13+), GNU Make,
OpenSSL (≥ 3.x, tested with 4.1) and
[Catch2 v3](https://github.com/catchorg/Catch2) for the tests; Doxygen is needed only for
`make docs`.

Get the dependencies (macOS via Homebrew, Debian/Ubuntu via apt — this is also what CI runs):

```console
./scripts/setup-dev.sh install -y  # installs deps, then prints a toolchain check
./scripts/setup-dev.sh check       # verify only, changes nothing
```

The `-y` is required because installing packages changes machine state; an automated agent must ask
the owner before adding it (see [AGENTS.md](AGENTS.md), *Hard constraints*).

```console
make            # -> build/fingerprint
make test       # builds and runs the Catch2 unit suite
make docs       # Doxygen HTML in doc/html (warnings are errors)
make clean
```

Useful knobs:

```console
make CXX=g++-16                       # pick a compiler
make EXTRA_CXXFLAGS=-Werror           # treat warnings as errors (what CI does)
make BREW_PREFIX=/usr/local           # override the Homebrew prefix used for Catch2
```

Dependency discovery: OpenSSL flags come from `pkg-config openssl`; Catch2 is looked up via
`pkg-config catch2-with-main` first (Linux distro packages and current Homebrew bottles) and
falls back to `-isystem $(BREW_PREFIX)/include` / `-L$(BREW_PREFIX)/lib`. Third-party include
directories are always passed as `-isystem`, so Catch2's own headers cannot add warnings to our
build. On Apple Silicon the keg-only prefix is resolved through `brew --prefix`.

## Usage contract (blueprint §4)

```
Usage: fingerprint [options] <input-file>

  -o, --output <path>   Write the digest to <path> instead of the console.
  -hex, --hex           Force the 64-character hexadecimal form.
  -b, --binary          Force the raw 32-byte binary form (requires -o).
  -?, -h, -help         Show help and exit successfully.
```

| Flags            | Format | Destination      | Exit code on success |
|------------------|--------|------------------|----------------------|
| *(none)*         | hex    | console (stdout) | 0                    |
| `-hex`           | hex    | console (stdout) | 0                    |
| `-o <path>`      | binary | `<path>`         | 0                    |
| `-b -o <path>`   | binary | `<path>`         | 0                    |
| `-hex -o <path>` | hex    | `<path>`         | 0                    |
| `-b` (no `-o`)   | —      | **rejected**     | 1 (usage)            |

File output details: the hex form is written with a trailing newline so it can be consumed by
tools such as `shasum -c`; the binary form is exactly 32 bytes with no padding.

> **Console output is hexadecimal only.** Blueprint §4 originally routed `-b -o <path>` to the
> console as raw bytes; that capability has been removed because 32 binary bytes on a terminal are
> unreadable and corrupt the display. `-b` now simply selects the binary format, which requires a
> file destination: using it without `-o` fails with exit code 1 and the message
> `binary output requires '-o <path>': console output is always hexadecimal`. There is no code path
> in `main()` that can write binary data to stdout.

### Exit codes

| Code | Meaning                                     |
|------|---------------------------------------------|
| 0    | Success                                      |
| 1    | Usage error (bad flag, missing operand)      |
| 2    | Input file cannot be opened or read          |
| 3    | Output file cannot be created or written     |
| 4    | Hashing failed (OpenSSL problem)             |
| 5    | Unexpected failure                           |

## Architecture (blueprint §2)

| Layer              | Files                              | Responsibility                                             |
|--------------------|------------------------------------|-----------------------------------------------------------|
| Presentation       | `include/fingerprint/cli.hpp`, `src/cli.cpp` | Flag parsing, usage text, `shutdown_and_report()` diagnostics. |
| Orchestration      | `src/main.cpp`                     | `main()` transaction boundary: parse → read → hash → deliver, all inside `try`/`catch`. |
| Service (pure)     | `include/fingerprint/crypto.hpp`, `src/crypto.cpp` | `calculate_fingerprint()`, `digest_to_hex_string()`, `digest_to_binary_string()`. |
| Service (OS I/O)   | `include/fingerprint/io.hpp`, `src/io.cpp` | `read_input_file()`, `write_output_file()`.                |
| Shared diagnostics | `include/fingerprint/errors.hpp`, `src/errors.cpp` | `FingerprintError`, `ErrorStage`, `ExitCode`.              |

Hashing uses OpenSSL's EVP interface and streams the input in 64 KiB chunks, so file size is not
bounded by memory. Every function matches the contracts in blueprint §3; the one deliberate
adaptation is that `read_input_file()` returns an owning `std::ifstream` **by move** rather than
the blueprint's `std::istream&`, because a reference to a callee-owned stream would dangle.

## Tests

```console
$ make test
...
All tests passed (164 assertions in 24 test cases)
```

- `tests/test_crypto.cpp` — canonical SHA-256 vectors (empty input, `"abc"`, one million `'a'`s),
  hex/binary serialisation shapes.
- `tests/test_io.cpp` — opening files, typed errors for missing/uncreatable paths, empty-file
  handling, exact byte counts written per mode.
- `tests/test_cli.cpp` — every routing row above, help flags, usage-error taxonomy, report text.

## C++23 status

The blueprint's baseline is C++20 with a "migration path to C++23". The toolchain now builds at
`-std=c++23`, and `include/fingerprint/errors.hpp` carries a single project-wide language gate so
an older compiler fails with one readable message instead of a cascade.

Adopted (available on both libstdc++ ≥ 13 and libc++):

- `std::to_underlying` — scoped enum → exit status, in place of `static_cast<int>`.
- `std::ranges::all_of` — hex payload validation in `src/io.cpp`.
- `-Werror` is one flag away (`make EXTRA_CXXFLAGS=-Werror`) and CI runs with it on every push.

Deliberately deferred, with the reason:

| Feature | Why not yet |
|---|---|
| `std::expected<T, E>` error model | Blueprint §3 specifies "throws on read error"; switching return types is an API change that deserves its own step (and a toolchain floor of libstdc++ ≥ 14 — Ubuntu 24.04 ships 13). |
| `std::print` / `std::println` for diagnostics | `<print>` is missing from libstdc++ ≤ 14, so it would force a non-distro toolchain in CI for cosmetic gain; iostreams stay. |

## Continuous integration

`.github/workflows/ci.yml` runs on pushes to `main`, pull requests and manual dispatch, over a
matrix of **ubuntu-24.04 / GCC + libstdc++** and **macOS 15 / Apple clang + libc++**. Each job:
builds with `-Werror`, runs the Catch2 suite, verifies the digest against the platform's own
`sha256sum` / `shasum -a 256`, and generates the API documentation (the Doxyfile sets
`WARN_AS_ERROR = YES`, so a missing doc comment fails the build).

## Continuing the work

[AGENTS.md](AGENTS.md) is the working notes file for agents and contributors resuming this project —
on the same machine or a new one. It holds the setup commands, the pre-commit verification checklist,
the invariants that must not break, the decision log behind non-obvious code (including where we
deliberately deviate from the blueprint), and platform gotchas that cost time to rediscover.

It opens with **Hard constraints** set by the owner — write access limited to this repository root,
package-manager changes only after asking, and credentials usable for exactly this repository. Those
rules bind any agent working here.
