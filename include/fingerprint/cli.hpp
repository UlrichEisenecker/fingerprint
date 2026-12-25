// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file cli.hpp
 * @brief Command-line contract: parsing, usage text and graceful failure
 *        (Presentation layer, blueprint §2 / §3B / §4).
 */
#ifndef FINGERPRINT_CLI_HPP
#define FINGERPRINT_CLI_HPP

#include <optional>
#include <string>
#include <string_view>

#include "fingerprint/errors.hpp"

namespace fingerprint
{

   /// Byte layout of the delivered digest.
   enum class OutputFormat : int
   {
      Hex,    ///< 64 printable hexadecimal characters.
      Binary, ///< Raw 32 bytes.
   };

   /// Where the digest is delivered.
   ///
   /// Console delivery is always hexadecimal: raw bytes on a terminal are
   /// useless, so `parse_arguments()` rejects any request that would send
   /// binary data to stdout.
   enum class OutputDestination : int
   {
      Console, ///< stdout; hexadecimal form only.
      File,    ///< The path given with `-o`; either format.
   };

   /// What @c main() has to do after parsing.
   enum class Action : int
   {
      Compute,     ///< A complete, valid request.
      ShowHelp,    ///< A help flag was requested; print usage and exit
                   ///< successfully. (`-?` was removed by D26; `-h`, `-help`
                   ///< and `--help` remain.)
      ShowVersion, ///< `--version` was requested; print the product name
                   ///< and its version, and exit successfully.
   };

   /**
    * @brief Suffix every digest file gets, unless the name already ends with
    * it.
    *
    * `.sha256` names the algorithm rather than the tool, which is the
    * convention sidecar checksum files follow and what `shasum -a 256 -c` style
    * tooling expects to find next to a file.
    */
   inline constexpr std::string_view kDigestFileSuffix { ".sha256" };

   /// Structured result of interpreting the command line (blueprint §3B).
   struct CommandContext
   {
         Action action { Action::Compute }; ///< Requested top-level action.
         std::string program_name { "fp" }; ///< Name used in help text;
                                            ///< `parse_arguments()` replaces it
                                            ///< with the `argv[0]` basename.
         std::string input_path;            ///< Operand: file to fingerprint.
         std::optional<std::string> output_path; ///< `-o <path>`, if supplied.
         OutputFormat format {
            OutputFormat::Hex
         }; ///< Effective byte layout (hex if console).
         OutputDestination destination {
            OutputDestination::Console
         }; ///< Effective sink.
         bool allow_overwrite {
            false
         }; ///< `-f`/`--force`: replace an existing
            ///< destination file instead of refusing.
   };

   /// Everything @ref shutdown_and_report needs to report one failure.
   struct ErrorContext
   {
         ErrorStage stage { ErrorStage::Unknown }; ///< Layer that failed.
         ExitCode code {
            ExitCode::UnexpectedError
         }; ///< Exit code to return from `main()`.
         std::string message; ///< User-facing description of the failure.
         /// Name to quote in the "Try ..." hint, so it matches what the user
         /// typed rather than a name they may not have installed. Declared last
         /// on purpose: existing callers initialise this struct positionally
         /// (`{ stage, code, message }`), and a member inserted before
         /// `message` would silently soak up the diagnostic text.
         std::string program_name { "fp" };
   };

   /**
    * @brief The name diagnostics should use: @p argv_zero without its
    * directory.
    *
    * Exposed because `main()` needs it for failures raised before or during
    * parsing, when no `CommandContext` exists yet — one definition rather than
    * a second "basename of argv[0]" that could drift.
    *
    * @param argv_zero The raw `argv[0]`, which may be null or empty.
    * @return The final path component of @p argv_zero, or the installed name
    * `fp` when it carries nothing usable.
    */
   [[nodiscard]] std::string program_name(char* argv_zero);

   /**
    * @brief Adapts a thrown `FingerprintError` into the shape
    * `shutdown_and_report` expects.
    * @param error The caught error.
    * @return An equivalent `ErrorContext` (stage, exit code and message
    * preserved).
    */
   [[nodiscard]] ErrorContext to_error_context(const FingerprintError& error);

   /**
    * @brief Interprets the command line and resolves the effective output
    * routing.
    *
    * Recognised options: `-?` / `-h` / `-help` / `--help`, `-o <path>` /
    * `--output <path>`, `-hex` / `--hex`, `-b` / `--binary`, `-f` / `--force`.
    * Exactly one operand (the input file) is required. Routing:
    *
    * | Flags         | Format | Destination |
    * |---------------|--------|-------------|
    * | *(none)*      | hex    | console     |
    * | `-hex`        | hex    | console     |
    * | `-o <path>`   | binary | `<path>`    |
    * | `-b -o`       | binary | `<path>`    |
    * | `-hex -o`     | hex    | `<path>`     |
    *
    * Console output is hexadecimal by construction: raw bytes on a terminal are
    * unreadable, so `-b` selects the binary format only for file destinations
    * and is rejected as a usage error without `-o`.
    *
    * The destination name is resolved here, not in `main()`: unless the final
    * path component already ends with `kDigestFileSuffix`, that suffix is
    * appended — `-o digest` writes `digest.sha256`, and `-o digest.sha256` is
    * accepted as the same destination rather than doubled. Whatever this
    * returns in `output_path` is exactly the name that will be written.
    *
    * @note This function only interprets flags; it does not touch the
    * filesystem. Refusals about existing files belong to `main()`'s destination
    * validation, so parsing stays testable without side effects.
    *
    * @param argc Argument count from `main()`.
    * @param argv Argument vector from `main()`; `argv[0]` is used in messages.
    * @return A fully resolved `CommandContext`.
    * @throws FingerprintError with `ErrorStage::ArgumentParsing` and
    *         `ExitCode::UsageError` for unknown flags, missing operands, extra
    *         operands, conflicting format flags, or `-b` without `-o` (binary
    * output to the console is not supported).
    */
   [[nodiscard]] CommandContext parse_arguments(int argc, char* argv[]);

   /**
    * @brief True for any of the four help spellings: `-?`, `-h`, `-help`,
    * `--help`.
    * @param argument One command-line argument.
    * @return true when @p argument requests help; false otherwise.
    *
    * Public since D24: help wins wherever it appears on the line, and the
    * note `main()` prints about the arguments a help request caused to be
    * ignored must recognise the help spellings to leave them out of it.
    */
   [[nodiscard]] bool is_help_flag(std::string_view argument);

   /**
    * @brief Builds the usage/help text describing flags, routing and exit
    * codes.
    * @param program_name Program name to show in the synopsis (usually
    * `argv[0]`'s basename).
    * @return The complete help text, newline-terminated (blueprint §4
    * contract).
    */
   [[nodiscard]] std::string usage_string(const std::string& program_name);

   /**
    * @brief The graceful failure sequence: report, then hand back an exit code.
    *
    * Prints `fingerprint: <stage>: <message>` to `std::cerr`, followed by a
    * hint to run with `-help` when the failure was a usage error. Never throws.
    *
    * @param context Description of the failure.
    * @return The integer exit code for `main()` (always > 0).
    */
   int shutdown_and_report(const ErrorContext& context) noexcept;

} // namespace fingerprint

#endif // FINGERPRINT_CLI_HPP
