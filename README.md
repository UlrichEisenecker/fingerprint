# fingerprint

Command-line tool that computes a collision-resistant SHA-256 fingerprint of a file's
contents, implementing the blueprint in `workflows/AGENTS.md`.

```console
$ fingerprint README.md
9f2c1d...e7a0            # 64-character hex digest on stdout
```

## Build and test

Requires a C++20 compiler (tested with Homebrew clang 23), GNU Make, OpenSSL
(≥ 3.x, tested with 4.1) and [Catch2 v3](https://github.com/catchorg/Catch2) for the tests.

```console
make            # -> build/fingerprint
make test       # builds and runs the Catch2 unit suite
make docs       # Doxygen HTML in doc/html
make clean
```

On Apple Silicon the Makefile resolves Homebrew's keg-only prefixes via
`brew --prefix`; override with `make BREW_PREFIX=/usr/local` if needed. OpenSSL flags come
from `pkg-config openssl`.

## Usage contract (blueprint §4)

```
Usage: fingerprint [options] <input-file>

  -o, --output <path>   Write the digest to <path> instead of the console.
  -hex, --hex           Force the 64-character hexadecimal form.
  -b, --binary          Force the raw 32-byte binary form.
  -?, -h, -help         Show help and exit successfully.
```

| Flags            | Format | Destination        |
|------------------|--------|--------------------|
| *(none)*         | hex    | console (stdout)   |
| `-o <path>`      | binary | `<path>`           |
| `-hex -o <path>` | hex    | `<path>`           |
| `-b -o <path>`   | binary | console (see note) |
| `-b`             | binary | console (stdout)   |

File output details: the hex form is written with a trailing newline so it can be consumed by
tools such as `shasum -c`; the binary form is exactly 32 bytes with no padding.

> **Note on `-b -o <path>`** — blueprint §4 states that combining `-b` with `-o` forces *binary
> output to the console*. That combination therefore writes nothing to `<path>` and prints a note
> on `stderr` explaining why, keeping stdout a clean binary channel.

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
All tests passed (N assertions in 18 test cases)
```

- `tests/test_crypto.cpp` — canonical SHA-256 vectors (empty input, `"abc"`, one million `'a'`s),
  hex/binary serialisation shapes.
- `tests/test_io.cpp` — opening files, typed errors for missing/uncreatable paths, empty-file
  handling, exact byte counts written per mode.
- `tests/test_cli.cpp` — every routing row above, help flags, usage-error taxonomy, report text.
