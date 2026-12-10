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
      Compute,  ///< A complete, valid request.
      ShowHelp, ///< `-?` / `-help` was requested; print usage and exit
                ///< successfully.
   };

   /// Structured result of interpreting the command line (blueprint §3B).
   struct CommandContext
   {
         Action action = Action::Compute; ///< Requested top-level action.
         std::string program_name {
            "fingerprint"
         }; ///< `argv[0]` basename, for help text.
         std::string input_path; ///< Operand: file to fingerprint.
         std::optional<std::string> output_path; ///< `-o <path>`, if supplied.
         OutputFormat format {
            OutputFormat::Hex
         }; ///< Effective byte layout (hex if console).
         OutputDestination destination {
            OutputDestination::Console
         }; ///< Effective sink.
   };

   /// Everything @ref shutdown_and_report needs to report one failure.
   struct ErrorContext
   {
         ErrorStage stage = ErrorStage::Unknown; ///< Layer that failed.
         ExitCode code {
            ExitCode::UnexpectedError
         }; ///< Exit code to return from `main()`.
         std::string message; ///< User-facing description of the failure.
   };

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
    * `--output <path>`, `-hex` / `--hex`, `-b` / `--binary`. Exactly one
    * operand (the input file) is required. Routing:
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
