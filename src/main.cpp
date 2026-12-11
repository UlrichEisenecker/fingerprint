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
         std::cout << to_string(digest) << '\n';
         std::cout.flush();
         return;
      }

      const bool want_hex { (context.format == OutputFormat::Hex) };
      const std::string payload { want_hex ? to_string(digest) :
                                             digest_to_binary_string(digest) };
      write_output_file(*context.output_path,
                        payload,
                        want_hex ? OutputMode::Hex : OutputMode::Binary);
   }

   /**
    * @brief Refuses a destination file that must not be written without asking.
    *
    * Three refusals, in the order they are cheapest to test. The first two
    * compare by **resolved identity**, not text: `absolute()` keeps `"."`
    * segments and never follows symlinks, so `"./fp"` and `"fp"` name one file
    * yet compare unequal, as do `/var/...` and `/private/var/...` on macOS.
    * `weakly_canonical()` normalises the path and resolves its existing prefix,
    * which is what makes these checks fire in practice — an earlier version
    * that compared `absolute()` results never fired at all, and a run could
    * replace its own input or its own binary.
    *
    * `context.output_path` already carries the final name: `parse_arguments()`
    * applies the `.sha256` suffix rule before we get here, so every check sees
    * exactly what would be written.
    */
   void validate_destination(const CommandContext& context, char* argv_zero)
   {
      const std::filesystem::path output_resolved {
         std::filesystem::weakly_canonical(context.output_path.value())
      };

      // Check 1: the digest must not replace the file it was computed from.
      if (std::filesystem::weakly_canonical(context.input_path) ==
          output_resolved)
      {
         throw FingerprintError(ErrorStage::ArgumentParsing,
                                ExitCode::UsageError,
                                "input and output paths must be different: '" +
                                   context.input_path + "' and '" +
                                   context.output_path.value() + "'");
      }

      // Check 2: the digest must not replace this program. Known limit, stated
      // rather than hidden: argv[0] is whatever the caller typed, so a bare
      // PATH lookup ("fp", no slash) resolves against the working directory and
      // can name some other file. Locating our own image portably would need a
      // platform call; until that exists this check is best effort for relative
      // and absolute invocations.
      if (output_resolved == std::filesystem::weakly_canonical(argv_zero))
      {
         throw FingerprintError(ErrorStage::ArgumentParsing,
                                ExitCode::UsageError,
                                "output path '" + context.output_path.value() +
                                   "' is the executable itself; this would "
                                   "destroy the program.");
      }

      // Check 3: never replace an existing file silently. A digest sidecar is
      // written next to data the user cares about, and `-o` pointing at the
      // wrong name used to destroy that file with no warning (measured: exit 0,
      // 32 raw bytes where a text file had been). symlink_status rather than
      // exists so a dangling symlink counts as "something is there" too —
      // writing through it would create a file the user never named. Exit code
      // 3, not 1: the command line is well formed and the remedy is a flag,
      // which keeps "your flags are wrong" distinguishable from "the filesystem
      // says no" for scripts.
      //
      // Residual race: another process could create this name between the check
      // and the write. Closing that needs O_EXCL at open time — a platform
      // call, deliberately not taken on for a single-user CLI.
      if (!context.allow_overwrite &&
          std::filesystem::symlink_status(output_resolved).type() !=
             std::filesystem::file_type::not_found)
      {
         throw FingerprintError(ErrorStage::Output,
                                ExitCode::OutputError,
                                "refusing to overwrite the existing file '" +
                                   context.output_path.value() +
                                   "' (pass -f or --force to replace it)");
      }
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

      if (context.output_path.has_value())
      {
         validate_destination(context, argv[0]);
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
   // Resolved before the work starts: an error can be raised during parsing,
   // when no CommandContext exists yet, and the hint must still name the
   // command the user ran.
   const std::string invoked_as { program_name((argc > 0) ? argv[0] :
                                                            nullptr) };

   try
   {
      return run(argc, argv);
   }
   catch (const FingerprintError& error)
   {
      ErrorContext context { to_error_context(error) };
      context.program_name = invoked_as;
      return shutdown_and_report(context);
   }
   catch (const std::exception& exception)
   {
      ErrorContext context { ErrorStage::Unknown,
                             ExitCode::UnexpectedError,
                             exception.what() };
      context.program_name = invoked_as;
      return shutdown_and_report(context);
   }
   catch (...)
   {
      ErrorContext context { ErrorStage::Unknown,
                             ExitCode::UnexpectedError,
                             "unknown failure" };
      context.program_name = invoked_as;
      return shutdown_and_report(context);
   }
}
