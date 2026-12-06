> **Editorial note, added 2026-12-06 — not part of the original blueprint text below.** This file is a
> historical requirements document: it is the artefact produced by the design dialog published in
> `../docs/HISTORY.md`. It is *not* agent operating instructions — those live in `../AGENTS.md` at the
> repository root. It has been moved twice on 2026-12-06: from `workflows/AGENTS.md` to
> `workflows/BLUEPRINT.md`, so that tools which load a nested `AGENTS.md` per directory cannot mistake
> superseded requirements for live ones and prose mentions of "the AGENTS.md" are unambiguous; then into
> `blueprint/`, so the folder no longer shadows the GitHub Actions directory `.github/workflows/`. The
> original first line below is kept verbatim, including its own spelling of the old name.
>
> Two amendments have been made to the text below since implementation began, and both are recorded here
> rather than left behind as stale requirements or explanatory comments: §4's binary-to-console override
> was dropped on 2026-12-05 once console output became hexadecimal-only (commit `199a138`), and the target
> language was raised from "C++20 baseline, migration path to C++23" to **C++23** on 2026-12-06 now that
> the migration is complete. Per-feature compiler gaps are tracked in `../docs/CPP23-COMPATIBILITY.md`.

📄 AGENT.md: Project Blueprint for "fingerprint" Utility

Project Name: fingerprint Goal: To create a command-line tool that takes a file path and produces a unique, collision-resistant cryptographic fingerprint (SHA-256 digest) of its contents.

Target Environment: Local development machine supporting Unix-like tooling (make, standard libraries). Target Language: Modern C++ (C++23; see the editorial note above). Version Control: Local Git repository $\rightarrow$ Synchronization $\rightarrow$ GitHub.

⚙️ 1. Technical Stack & Dependencies (The Toolchain)

Component Purpose Proposed Tool/Standard Rationale
Build System Compiling and linking targets. Makefile Required for target machine compatibility.
Language Core implementation. C++23 Modern standard; compiler support verified per docs/CPP23-COMPATIBILITY.md.
Hashing Generating the unique key. OpenSSL Library (or vetted equivalent) Provides battle-tested, high-performance SHA-256 implementation.
CLI Parsing Handling command-line arguments (-?, -o, etc.). [To be selected/specified in implementation phase] Must be robust against unexpected input.
Testing Verification of correctness. Catch2 Modern, header-only framework for unit testing.
Documentation API documentation. Doxygen Generates professional documentation from source code comments.

🧱 2. Architectural Layers (Separation of Concerns)

The system must be strictly layered to ensure testability and maintainability.

1. Presentation Layer (CLI): Handles user intent (parsing flags, printing to stdout/std::cerr).
2. Orchestration Layer (main()): The transaction boundary. Coordinates the sequence and manages the overall success/failure state via try/catch.
3. Service Layer (I/O & Crypto): Pure functions that perform specific, low-level tasks.

🧩 3. Function Contracts & Signatures (The API)

A. Core Computational Functions (The Pure Logic)
Function Responsibility Input Output Notes
calculate_fingerprint() Computes the hash of the input stream. std::istream& (Open, Read-Only) 32-byte array/vector (The canonical digest). Throws on read error.
digest_to_hex_string() Serializes the digest for human readability. 32-byte digest array. std::string (64-character hexadecimal representation). Converts binary digest to printable string.
read_input_file(path) OS interaction: Opens file, prepares stream. const std::string& path Returns an open std::istream&. Throws if file cannot be opened/read.
write_output_file(path, content, mode) OS interaction: Writes the result. const std::string& path, Content, Mode Success/Failure. Mode dictates whether Content is 32-byte binary or 64-char hex string.

B. Orchestration & Control Functions
Function Responsibility Input Output Notes
main() The Transaction Boundary. argc, argv Exit Code (0 for success, $>0$ for failure). Must wrap all calls in try/catch.
parse_arguments() Interprets user intent. argc, argv Structured CommandContext object. Handles -? and -help immediately.
shutdown_and_report(error_context) The graceful failure sequence. ErrorContext object. Prints user-friendly message to std::cerr and returns the appropriate non-zero exit code.

🧭 4. Operational Flow & Default Behavior (The User Contract)

The flow is strictly controlled by the user's flags.

• Default Behavior (No flags):
  • Console Output: Prints the 64-character Hex String to stdout. (Intuitive for quick checks).
  • File Output (-o): Writes the 32-byte Binary Digest to the file. (Most efficient, canonical storage).
• Explicit Overrides:
  • To force Hex Output to File: Use -hex flag with -o.
  • Binary output requires a file destination (-o); console output is always hexadecimal.


