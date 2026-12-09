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

      const bool want_hex = (context.format == OutputFormat::Hex);
      const std::string payload = want_hex ? digest_to_hex_string(digest) :
                                             digest_to_binary_string(digest);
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

      std::ifstream input = read_input_file(context.input_path);
      const Digest digest = calculate_fingerprint(input);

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
