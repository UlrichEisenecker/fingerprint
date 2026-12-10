// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file main.cpp
 * @brief Orchestration layer: the transaction boundary of one fingerprint run
 *        (blueprint §2 / §3B).
 *
 * C++23 dependency: std::to_underlying for exit statuses
 * (docs/CPP23-COMPATIBILITY.md).
 */
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>

#include "fingerprint/cli.hpp"
#include "fingerprint/crypto.hpp"
#include "fingerprint/io.hpp"

namespace
{

   using namespace fingerprint;

   /**
    * @brief Delivers @p digest to the destination and format resolved by the
    * parser.
    *
    * There is deliberately no binary-to-console path: `parse_arguments()`
    * rejects such a request, so the console branch can assume the hexadecimal
    * form.
    */
   void deliver(const CommandContext& context, const Digest& digest)
   {
      if (context.destination == OutputDestination::Console)
      {
         std::cout << digest_to_hex_string(digest) << '\n';
         std::cout.flush();
         return;
      }

      const bool want_hex { (context.format == OutputFormat::Hex) };
      const std::string payload { want_hex ? digest_to_hex_string(digest) :
                                             digest_to_binary_string(digest) };
      write_output_file(*context.output_path,
                        payload,
                        want_hex ? OutputMode::Hex : OutputMode::Binary);
   }

   /// Runs the happy path; every failure is signalled by a thrown
   /// FingerprintError.
   int run(int argc, char* argv[])
   {
      const CommandContext context = parse_arguments(argc, argv);

      if (context.action == Action::ShowHelp)
      {
         std::cout << usage_string(context.program_name);
         std::cout.flush();
         return std::to_underlying(ExitCode::Success);
      }

      // Refuse to write the digest over a file that matters: the input itself,
      // or this executable. Comparison is by resolved identity, not text —
      // absolute() keeps "." segments and never follows symlinks, so
      // "./fingerprint" and "fingerprint" name one file yet compare unequal, as
      // do /var and /private/var on macOS. weakly_canonical() normalises the
      // path and resolves its existing prefix, which is what makes both checks
      // fire in practice. Only relevant when a destination file was requested.
      if (context.output_path.has_value())
      {
         const std::filesystem::path exe_resolved =
            std::filesystem::weakly_canonical(argv[0]);
         const std::filesystem::path input_resolved {
            std::filesystem::weakly_canonical(context.input_path)
         };
         const std::filesystem::path output_resolved {
            std::filesystem::weakly_canonical(context.output_path.value())
         };

         // Check 1: the digest must not replace the file it was computed from.
         if (input_resolved == output_resolved)
         {
            throw FingerprintError(
               ErrorStage::ArgumentParsing,
               ExitCode::UsageError,
               "input and output paths must be different: '" +
                  context.input_path + "' and '" + context.output_path.value() +
                  "'");
         }

         // Check 2: the digest must not replace this program. Known limit,
         // stated rather than hidden: argv[0] is whatever the caller typed, so
         // a bare PATH lookup ("fingerprint", no slash) resolves against the
         // working directory and can name some other file. Locating our own
         // image portably would need a platform call; until that exists this
         // check is best effort for relative and absolute invocations.
         if (output_resolved == exe_resolved)
         {
            throw FingerprintError(ErrorStage::ArgumentParsing,
                                   ExitCode::UsageError,
                                   "output path '" +
                                      context.output_path.value() +
                                      "' is the executable itself; this would "
                                      "destroy the program.");
         }
      }

      std::ifstream input { read_input_file(context.input_path) };
      const Digest digest { calculate_fingerprint(input) };

      deliver(context, digest);
      return std::to_underlying(ExitCode::Success);
   }

} // namespace

/**
 * @brief Entry point: parse, compute, deliver — or report gracefully.
 * @param argc Argument count.
 * @param argv Argument vector forwarded verbatim to `parse_arguments`.
 * @return 0 on success, otherwise a value from `fingerprint::ExitCode`.
 */
int main(int argc, char* argv[])
{
   try
   {
      return run(argc, argv);
   }
   catch (const FingerprintError& error)
   {
      return shutdown_and_report(to_error_context(error));
   }
   catch (const std::exception& exception)
   {
      return shutdown_and_report(ErrorContext {
         ErrorStage::Unknown, ExitCode::UnexpectedError, exception.what() });
   }
   catch (...)
   {
      return shutdown_and_report(ErrorContext {
         ErrorStage::Unknown, ExitCode::UnexpectedError, "unknown failure" });
   }
}
