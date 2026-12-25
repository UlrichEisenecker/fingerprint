// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file cli.cpp
 * @brief Command-line parsing, usage text and the graceful failure sequence.
 */
#include "fingerprint/cli.hpp"

#include <cctype>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

namespace fingerprint
{
   namespace
   {

      [[noreturn]] void throw_usage(const std::string& message)
      {
         throw FingerprintError(
            ErrorStage::ArgumentParsing, ExitCode::UsageError, message);
      }

      /// True when @p extension is @ref kDigestFileSuffix apart from case.
      /// D21 (matrix T052): a plain loop rather than std::equal with a
      /// predicate — the four-iterator overload arrived late in C++23 and the
      /// project's minimum toolchains (GCC 13, clang 18) do not all have it.
      bool is_digest_suffix_ignoring_case(std::string_view extension)
      {
         if (extension.size() != kDigestFileSuffix.size())
         {
            return false;
         }
         for (std::size_t index { 0 }; index < extension.size(); ++index)
         {
            const unsigned char a { static_cast<unsigned char>(
               extension[index]) };
            const unsigned char b { static_cast<unsigned char>(
               kDigestFileSuffix[index]) };
            if (std::tolower(a) != std::tolower(b))
            {
               return false;
            }
         }
         return true;
      }

      /**
       * @brief Appends @ref kDigestFileSuffix unless the name already ends with
       * it.
       *
       * So `-o digest` and `-o digest.sha256` both mean `digest.sha256`, which
       * is what makes `-o xyz xyz.txt` land on `xyz.sha256` without the user
       * having to remember whether they already typed the suffix.
       *
       * Two edges the owner ruled on (D22) are refused rather than performed:
       * a name that is exactly the suffix — in any case — and a path ending in
       * a separator. Both would silently create a hidden file (`.sha256.sha256`
       * or `somedir/.sha256`), and a sweep of many files would pile onto one
       * invisible target.
       */
      std::string with_digest_suffix(const std::string& path)
      {
         // D22 (matrix T054): a trailing separator would land the digest in a
         // hidden file inside a directory.
         if (!path.empty() && (path.back() == '/' || path.back() == '\\'))
         {
            throw_usage("refusing '" + path +
                        "': a path ending in a "
                        "separator would create the hidden file '" +
                        path + std::string(kDigestFileSuffix) +
                        "'; name the file, not the directory");
         }
         // D22 (matrix T053): the whole name being the suffix (in any case)
         // means the result is hidden and doubled; the suffix-aware helper is
         // reused because the test is the same apart from case.
         const std::string name {
            std::filesystem::path(path).filename().string()
         };
         if (is_digest_suffix_ignoring_case(name))
         {
            throw_usage("refusing '" + path +
                        "': the output name would "
                        "create the hidden file '" +
                        name + std::string(kDigestFileSuffix) +
                        "'; choose a different name");
         }
         const std::string extension {
            std::filesystem::path(path).extension().string()
         };
         // D21 (matrix T052): the "already suffixed?" comparison is
         // case-insensitive, so `digest.SHA256` is recognised and written
         // under exactly the name the user chose. There is deliberately no
         // filesystem case-sensitivity probe — no portable API exists for
         // one — and the user's name is never rewritten; a stderr note says
         // what was recognised, so the behaviour is never silent.
         if (is_digest_suffix_ignoring_case(extension))
         {
            if (extension != kDigestFileSuffix)
            {
               std::cerr << "note: treating '" << extension << "' as an "
                         << "existing '" << kDigestFileSuffix << "' suffix\n";
            }
            return path; // Spelled in full already — do not double it.
         }
         return path + std::string(kDigestFileSuffix);
      }

   } // namespace

   bool is_help_flag(std::string_view argument)
   {
      // "-?" is deliberately absent (owner ruling D26, 2026-12-22): zsh —
      // the default macOS shell — expands "?" as a glob and refuses to run
      // the command at all, so the spelling is untypable in practice. Do
      // not restore it on the strength of the blueprint's wording.
      return argument == "-h" || argument == "-help" || argument == "--help";
   }

   std::string program_name(char* argv_zero)
   {
      if (argv_zero == nullptr || std::string_view(argv_zero).empty())
      {
         return "fp"; // No usable argv[0]; fall back to the installed name.
      }
      const std::string base {
         std::filesystem::path(argv_zero).filename().string()
      };
      return base.empty() ? std::string(argv_zero) : base;
   }

   ErrorContext to_error_context(const FingerprintError& error)
   {
      return ErrorContext { error.stage(), error.exit_code(), error.what() };
   }

   CommandContext parse_arguments(int argc, char* argv[])
   {
      CommandContext context;
      context.program_name = program_name((argc > 0) ? argv[0] : nullptr);
      bool format_requested { false };
      bool binary_requested { false };

      // D24: help wins wherever it appears. The prescan makes "immediately"
      // literal — a usage error later on the line (say a -b/-hex collision)
      // no longer pre-empts the help request. Everything else on the line is
      // ignored, and run() says so on stderr, because silence would teach
      // users the options did something. One consequence worth knowing: `-o
      // --help` is a help request, not an output file named "--help".
      for (int index { 1 }; index < argc; ++index)
      {
         if (argv[index] != nullptr &&
             is_help_flag(std::string_view(argv[index])))
         {
            context.action = Action::ShowHelp;
            return context;
         }
      }

      for (int index { 1 }; index < argc; ++index)
      {
         const std::string argument { (argv[index] == nullptr) ?
                                         std::string() :
                                         std::string(argv[index]) };

         // Owner request, 2026-12-23: --version, the suite tools' spelling
         // and semantics — the line goes out from run() and parsing stops
         // here, so nothing after it on the command line is ever read. The
         // help pre-scan above stays help-only (D24): --version is NOT
         // pre-scanned, so a bad option before it still errors first
         // (matrix section V).
         if (argument == "--version")
         {
            context.action = Action::ShowVersion;
            return context;
         }

         if (argument == "-o" || argument == "--output")
         {
            if (index + 1 >= argc)
            {
               throw_usage("option '" + argument + "' requires a file path");
            }
            const std::string path { (argv[index + 1] == nullptr) ?
                                        std::string() :
                                        std::string(argv[index + 1]) };
            if (path.empty())
            {
               throw_usage("option '" + argument +
                           "' requires a non-empty file path");
            }
            // D20 (matrix T038): a second -o is an error, not a silent
            // "last one wins" — two destinations can only mean one was
            // meant and quietly lost.
            if (context.output_path.has_value())
            {
               throw_usage("only one output file may be specified: '" +
                           context.output_path.value() + "' and '" + path +
                           "'");
            }
            // D20 (matrix T039): a value starting with '-' is refused, because
            // the parser cannot tell it apart from an option. The message
            // offers the workaround that works; quoting is deliberately not
            // suggested — the shell strips quotes before fp ever sees them.
            if (path.front() == '-')
            {
               throw_usage(
                  "the value of '" + argument +
                  "' must not begin with '-'; name such a file as './" +
                  path.substr(1) + "'");
            }
            context.output_path = path;
            ++index;
            continue;
         }

         if (argument == "-f" || argument == "--force")
         {
            context.allow_overwrite = true;
            continue;
         }

         if (argument == "-hex" || argument == "--hex")
         {
            if (format_requested && context.format == OutputFormat::Binary)
            {
               throw_usage("options '-b' and '-hex' are mutually exclusive");
            }
            context.format = OutputFormat::Hex;
            format_requested = true;
            continue;
         }

         if (argument == "-b" || argument == "--binary")
         {
            if (format_requested && context.format == OutputFormat::Hex)
            {
               throw_usage("options '-b' and '-hex' are mutually exclusive");
            }
            context.format = OutputFormat::Binary;
            format_requested = true;
            binary_requested = true;
            continue;
         }

         if (argument.empty())
         {
            throw_usage("unexpected empty operand");
         }
         if (argument == "-")
         {
            throw_usage("standard input is not supported; pass a file path");
         }
         if (argument.front() == '-')
         {
            throw_usage("unknown option '" + argument + "'");
         }

         if (!context.input_path.empty())
         {
            // T116: the shell splits an unquoted name containing spaces into
            // two operands, and the second one lands here. Naming the quoting
            // cause helps; fp cannot enforce quoting itself — the shell strips
            // the quotes before fp ever sees the argument (D20).
            throw_usage("unexpected extra operand '" + argument +
                        "'; if a file name contains spaces, the shell needs "
                        "it quoted");
         }
         context.input_path = argument;
      }

      if (context.input_path.empty())
      {
         throw_usage("no input file given");
      }

      // Resolve the effective routing. Console delivery is hexadecimal by
      // construction: raw bytes on a terminal are unreadable, so a binary
      // request without a file destination is rejected here.
      if (!context.output_path.has_value())
      {
         context.destination = OutputDestination::Console;
         if (binary_requested)
         {
            throw_usage("binary output requires '-o <path>': console output is "
                        "always hexadecimal");
         }
      }
      else
      {
         // `-o` alone stores the canonical 32-byte digest; `-hex -o` stores the
         // printable form.
         context.format =
            format_requested ? context.format : OutputFormat::Binary;
         context.destination = OutputDestination::File;

         // Resolve the name that will actually be written, so every later check
         // — including main()'s "is this an existing file?" — sees the same
         // path the user will end up with.
         context.output_path = with_digest_suffix(context.output_path.value());
      }

      return context;
   }

   std::string usage_string(const std::string& program_name_value)
   {
      const std::string name { program_name_value.empty() ?
                                  std::string("fp") :
                                  program_name_value };
      std::string usage;
      usage += "Usage: " + name + " [options] <input-file>\n\n";
      usage += "Computes a SHA-256 fingerprint of <input-file>.\n\n";
      usage += "Options:\n";
      usage +=
         "  -o, --output <path>   Write the digest to <path>.sha256 instead\n";
      usage +=
         "                        of the console (a trailing .sha256 in\n";
      usage +=
         "                        <path> is used as given, not doubled).\n";
      usage +=
         "  -hex, --hex           Force the 64-character hexadecimal form.\n";
      usage += "  -b, --binary          Force the raw 32-byte binary form "
               "(requires -o).\n";
      usage +=
         "  -f, --force           Replace an existing destination file;\n";
      usage +=
         "                        without it an existing file is refused.\n";
      usage +=
         "  -h, -help, --help     Show this help and exit successfully.\n";
      usage += "  --version              the version\n\n";
      usage += "Output routing (default: hex digest on stdout):\n";
      usage += "  <no flags>            hex   -> console\n";
      usage += "  -hex                  hex   -> console\n";
      usage += "  -o <path>             binary-> <path>.sha256\n";
      usage += "  -b -o <path>          binary-> <path>.sha256\n";
      usage += "  -hex -o <path>        hex   -> <path>.sha256\n";
      usage +=
         "  -b (without -o)       rejected: binary output needs a file\n\n";
      // Owner review, 2026-12-23: the old two-sentence recital said twice
      // what the -o/-f entries above already say, and named exit codes the
      // owner had already ruled out of the help (2026-12-22). One sentence,
      // the owner's — with the distributive SINGULAR he asked for the same
      // day: fp has exactly one output, so "an output file", not "output
      // files". The guards themselves are unchanged — this is the manual,
      // not the contract (README "Exit codes" and docs/TEST-MATRIX.md own
      // that). Same reasoning as the exit-code table's removal: a
      // compressed duplicate of a documented fact is the copy that drifts.
      usage += "The program itself or the file to be fingerprinted\n";
      usage += "cannot be specified as an output file.\n";
      return usage;
   }

   int shutdown_and_report(const ErrorContext& context) noexcept
   {
      try
      {
         // The name comes from the caller, so a user who typed `fp` is told to
         // try `fp --help`; hardcoding the project name here would suggest a
         // command they may not have installed. The spelling aligned with the
         // suite tools' `--help` at the 2026-12-25 merge (owner decision,
         // open task 9 / D31): `fp` accepts `-h`, `-help` and `--help`, so
         // only the hint's wording changed, never the interface.
         const std::string program { context.program_name.empty() ?
                                        std::string("fp") :
                                        context.program_name };
         std::cerr << program << ": " << to_string(context.stage) << ": "
                   << context.message << '\n';
         if (context.code == ExitCode::UsageError)
         {
            std::cerr << "Try '" << program
                      << " --help' for more information.\n";
         }
         std::cerr.flush();
      }
      catch (...)
      {
         // Diagnostics must never fail the shutdown path.
      }

      // C++23 dependency: std::to_underlying maps a scoped enum to its
      // underlying integer for the process exit status. Support is recorded in
      // docs/CPP23-COMPATIBILITY.md.
      const int code { std::to_underlying(context.code) };
      return (code == std::to_underlying(ExitCode::Success)) ?
                std::to_underlying(ExitCode::UnexpectedError) :
                code;
   }

} // namespace fingerprint
