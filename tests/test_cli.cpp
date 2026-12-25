// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file test_cli.cpp
 * @brief Unit tests for argument parsing, routing rules and the failure report.
 */
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <initializer_list>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "fingerprint/cli.hpp"

namespace
{

   using fingerprint::Action;
   using fingerprint::CommandContext;
   using fingerprint::ErrorContext;
   using fingerprint::ErrorStage;
   using fingerprint::ExitCode;
   using fingerprint::FingerprintError;
   using fingerprint::OutputDestination;
   using fingerprint::OutputFormat;
   using fingerprint::parse_arguments;
   using fingerprint::shutdown_and_report;
   using fingerprint::to_error_context;
   using fingerprint::usage_string;

   /// Outcome of one parse attempt: either a context or the typed usage error.
   struct ParseResult
   {
         bool threw { false };
         CommandContext context;
         ErrorStage stage { ErrorStage::Unknown };
         ExitCode code { ExitCode::UnexpectedError };
         std::string message;
   };

   ParseResult attempt(std::initializer_list<const char*> arguments)
   {
      std::vector<char*> argv;
      argv.reserve(arguments.size());
      for (const char* argument : arguments)
      {
         argv.push_back(const_cast<char*>(argument));
      }

      ParseResult result;
      try
      {
         result.context =
            parse_arguments(static_cast<int>(argv.size()), argv.data());
      }
      catch (const FingerprintError& error)
      {
         result.threw = true;
         result.stage = error.stage();
         result.code = error.exit_code();
         result.message = error.what();
      }
      return result;
   }

   /// Captures std::cerr so the failure path can be asserted without noise.
   class CaptureCerr
   {
      public:
         CaptureCerr() : original_(std::cerr.rdbuf(buffer_.rdbuf())) {}
         ~CaptureCerr()
         {
            std::cerr.rdbuf(original_);
         }

         [[nodiscard]] std::string text() const
         {
            return buffer_.str();
         }

      private:
         std::ostringstream buffer_;
         std::streambuf* original_;
   };

} // namespace

TEST_CASE("no flags means the hex digest goes to the console")
{
   const ParseResult result { attempt({ "fp", "input.txt" }) };
   REQUIRE_FALSE(result.threw);
   CHECK(result.context.action == Action::Compute);
   CHECK(result.context.input_path == "input.txt");
   CHECK_FALSE(result.context.output_path.has_value());
   CHECK(result.context.format == OutputFormat::Hex);
   CHECK(result.context.destination == OutputDestination::Console);
}

TEST_CASE("-o alone stores the canonical binary digest in the file")
{
   const ParseResult result { attempt(
      { "fp", "-o", "digest.bin", "input.txt" }) };
   REQUIRE_FALSE(result.threw);
   REQUIRE(result.context.output_path.has_value());
   // The destination name is resolved during parsing, so every later check —
   // including main()'s "would this clobber something?" — sees the file that
   // will really be written.
   CHECK(*result.context.output_path == "digest.bin.sha256");
   CHECK(result.context.format == OutputFormat::Binary);
   CHECK(result.context.destination == OutputDestination::File);
}

TEST_CASE("the .sha256 suffix is added once and never doubled")
{
   struct Item
   {
         const char* given;
         const char* expected;
   };

   const std::vector<Item> items {
      { "digest", "digest.sha256" },
      { "digest.sha256", "digest.sha256" }, // spelled in full: must not double
      { "xyz", "xyz.sha256" },              // `-o xyz xyz.txt` → xyz.sha256
      { "sub/dir/out", "sub/dir/out.sha256" },
   };

   for (const Item& item : items)
   {
      INFO("-o " << item.given);
      const ParseResult result { attempt(
         { "fp", "-o", item.given, "input.txt" }) };
      REQUIRE_FALSE(result.threw);
      REQUIRE(result.context.output_path.has_value());
      CHECK(*result.context.output_path == item.expected);
   }
}

TEST_CASE("console output gets no suffix and overwriting is off unless asked")
{
   const ParseResult plain { attempt({ "fp", "input.txt" }) };
   REQUIRE_FALSE(plain.threw);
   CHECK_FALSE(plain.context.output_path.has_value());
   CHECK_FALSE(plain.context.allow_overwrite);

   const ParseResult forced { attempt({ "fp", "-f", "-o", "d", "input.txt" }) };
   REQUIRE_FALSE(forced.threw);
   CHECK(forced.context.allow_overwrite);

   const ParseResult long_form { attempt(
      { "fp", "--force", "-o", "d", "input.txt" }) };
   REQUIRE_FALSE(long_form.threw);
   CHECK(long_form.context.allow_overwrite);
}

TEST_CASE("-hex with -o forces the hexadecimal form into the file")
{
   const ParseResult result { attempt(
      { "fp", "-hex", "-o", "digest.txt", "input.txt" }) };
   REQUIRE_FALSE(result.threw);
   CHECK(result.context.format == OutputFormat::Hex);
   CHECK(result.context.destination == OutputDestination::File);
}

TEST_CASE("-b with -o writes the binary digest to the file")
{
   const ParseResult result { attempt(
      { "fp", "-b", "-o", "digest.bin", "input.txt" }) };
   REQUIRE_FALSE(result.threw);
   CHECK(result.context.format == OutputFormat::Binary);
   CHECK(result.context.destination == OutputDestination::File);
}

TEST_CASE(
   "binary output to the console is rejected in every spelling and order")
{
   const std::initializer_list<const char*> requests[] {
      { "fp", "-b", "input.txt" },
      { "fp", "--binary", "input.txt" },
      { "fp", "input.txt", "-b" },
   };

   for (const auto& request : requests)
   {
      const ParseResult result { attempt(request) };
      REQUIRE(result.threw);
      CHECK(result.stage == ErrorStage::ArgumentParsing);
      CHECK(result.code == ExitCode::UsageError);
      CHECK_THAT(result.message,
                 Catch::Matchers::ContainsSubstring(
                    "binary output requires '-o <path>'"));
   }
}

TEST_CASE("long-form options behave like their short counterparts")
{
   const ParseResult result { attempt(
      { "fp", "--binary", "--output", "digest.bin", "input.txt" }) };
   REQUIRE_FALSE(result.threw);
   CHECK(result.context.format == OutputFormat::Binary);
   CHECK(*result.context.output_path == "digest.bin.sha256");
}

TEST_CASE("help flags are honoured immediately and successfully")
{
   // "-?" removed by owner ruling D26 (2026-12-22): zsh expands it as a
   // glob and refuses to run the command, so the spelling is untypable.
   for (const char* flag : { "-h", "-help", "--help" })
   {
      const ParseResult result { attempt({ "fp", flag }) };
      REQUIRE_FALSE(result.threw);
      CHECK(result.context.action == Action::ShowHelp);
   }
}

TEST_CASE("usage errors are typed, and each names the offending input")
{
   struct Case
   {
         std::initializer_list<const char*> arguments;
         std::string expected_fragment;
   };
   const Case cases[] {
      { { "fp" }, "no input file given" },
      { { "fp", "--bogus", "input.txt" }, "unknown option '--bogus'" },
      { { "fp", "-o" }, "requires a file path" },
      { { "fp", "one.txt", "two.txt" }, "unexpected extra operand 'two.txt'" },
      { { "fp", "-b", "-hex", "input.txt" }, "mutually exclusive" },
      { { "fp", "-" }, "standard input is not supported" },
      // D20 / matrix T038+T039: a second -o and a dash-initial -o value are
      // both usage errors — see docs/TEST-MATRIX.md.
      { { "fp", "-o", "a", "-o", "b", "input.txt" },
        "only one output file may be specified" },
      { { "fp", "-o", "-x", "input.txt" }, "must not begin with '-'" },
      // T116: the extra-operand message names the quoting cause.
      { { "fp", "one.txt", "two.txt" }, "shell needs it quoted" },
   };

   for (const Case& item : cases)
   {
      const ParseResult result { attempt(item.arguments) };
      INFO("arguments: " << (item.arguments.size() > 1 ?
                                *(item.arguments.end() - 1) :
                                "?"));
      REQUIRE(result.threw);
      CHECK(result.stage == ErrorStage::ArgumentParsing);
      CHECK(result.code == ExitCode::UsageError);
      CHECK_THAT(result.message,
                 Catch::Matchers::ContainsSubstring(item.expected_fragment));
   }
}

TEST_CASE("the help flag wins wherever it appears and ignores the rest")
{
   // D24 / matrix T005-T007: a help request is not pre-empted by a colliding
   // pair (-hex -b) that a normal parse would throw on — the prescan sees the
   // help flag first. The stderr note naming the ignored arguments is asserted
   // by the matrix suite, which drives the real executable.
   const ParseResult binary_then_help { attempt({ "fp", "-b", "--help" }) };
   REQUIRE_FALSE(binary_then_help.threw);
   CHECK(binary_then_help.context.action == Action::ShowHelp);

   const ParseResult output_then_help { attempt(
      { "fp", "-b", "-o", "existing.bin", "--help" }) };
   REQUIRE_FALSE(output_then_help.threw);
   CHECK(output_then_help.context.action == Action::ShowHelp);

   const ParseResult colliding_pair_then_help { attempt(
      { "fp", "input.txt", "-hex", "-b", "--help" }) };
   REQUIRE_FALSE(colliding_pair_then_help.threw);
   CHECK(colliding_pair_then_help.context.action == Action::ShowHelp);
}

TEST_CASE("usage_string documents the flags and the routing matrix")
{
   const std::string usage { usage_string("fp") };
   CHECK_THAT(
      usage,
      Catch::Matchers::ContainsSubstring("Usage: fp [options] <input-file>"));
   for (const char* fragment : { "-o, --output",
                                 "-hex, --hex",
                                 "-b, --binary",
                                 "-f, --force",
                                 "-h, -help, --help",
                                 "rejected: binary output needs a file",
                                 ".sha256" })
   {
      CHECK_THAT(usage, Catch::Matchers::ContainsSubstring(fragment));
   }
}

TEST_CASE(
   "shutdown_and_report prints a prefixed message and returns the exit code")
{
   CaptureCerr captured;

   const ErrorContext usage_error { ErrorStage::ArgumentParsing,
                                    ExitCode::UsageError,
                                    "no input file given" };
   CHECK(shutdown_and_report(usage_error) ==
         std::to_underlying(ExitCode::UsageError));
   // The default names the installed binary, so someone who typed `fp` is told
   // to try `fp --help`, not a command they may not have. The `--help`
   // spelling is the 2026-12-25 alignment with the suite tools (D31).
   CHECK_THAT(
      captured.text(),
      Catch::Matchers::ContainsSubstring("fp: usage: no input file given"));
   CHECK_THAT(captured.text(),
              Catch::Matchers::ContainsSubstring("Try 'fp --help'"));

   const ErrorContext input_error { ErrorStage::Input,
                                    ExitCode::InputError,
                                    "cannot open 'x'" };
   CHECK(shutdown_and_report(input_error) ==
         std::to_underlying(ExitCode::InputError));
}

TEST_CASE("a caller-supplied program name is what the hint repeats")
{
   CaptureCerr captured;

   // A copy of the binary under another name must not send the user off to run
   // a command they never typed.
   const ErrorContext context { ErrorStage::ArgumentParsing,
                                ExitCode::UsageError,
                                "no input file given",
                                "fp-copy" };
   CHECK(shutdown_and_report(context) ==
         std::to_underlying(ExitCode::UsageError));
   CHECK_THAT(captured.text(),
              Catch::Matchers::ContainsSubstring("fp-copy: usage:"));
   CHECK_THAT(captured.text(),
              Catch::Matchers::ContainsSubstring("Try 'fp-copy --help'"));
}

TEST_CASE("to_error_context preserves stage, code and message")
{
   const FingerprintError error(
      ErrorStage::Hashing, ExitCode::CryptoError, "could not hash the input");
   const ErrorContext context { to_error_context(error) };
   CHECK(context.stage == ErrorStage::Hashing);
   CHECK(context.code == ExitCode::CryptoError);
   CHECK(context.message == "could not hash the input");
}
