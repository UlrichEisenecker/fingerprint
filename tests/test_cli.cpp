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
         bool threw = false;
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
   const ParseResult result = attempt({ "fingerprint", "input.txt" });
   REQUIRE_FALSE(result.threw);
   CHECK(result.context.action == Action::Compute);
   CHECK(result.context.input_path == "input.txt");
   CHECK_FALSE(result.context.output_path.has_value());
   CHECK(result.context.format == OutputFormat::Hex);
   CHECK(result.context.destination == OutputDestination::Console);
}

TEST_CASE("-o alone stores the canonical binary digest in the file")
{
   const ParseResult result =
      attempt({ "fingerprint", "-o", "digest.bin", "input.txt" });
   REQUIRE_FALSE(result.threw);
   REQUIRE(result.context.output_path.has_value());
   CHECK(*result.context.output_path == "digest.bin");
   CHECK(result.context.format == OutputFormat::Binary);
   CHECK(result.context.destination == OutputDestination::File);
}

TEST_CASE("-hex with -o forces the hexadecimal form into the file")
{
   const ParseResult result =
      attempt({ "fingerprint", "-hex", "-o", "digest.txt", "input.txt" });
   REQUIRE_FALSE(result.threw);
   CHECK(result.context.format == OutputFormat::Hex);
   CHECK(result.context.destination == OutputDestination::File);
}

TEST_CASE("-b with -o writes the binary digest to the file")
{
   const ParseResult result =
      attempt({ "fingerprint", "-b", "-o", "digest.bin", "input.txt" });
   REQUIRE_FALSE(result.threw);
   CHECK(result.context.format == OutputFormat::Binary);
   CHECK(result.context.destination == OutputDestination::File);
}

TEST_CASE(
   "binary output to the console is rejected in every spelling and order")
{
   const std::initializer_list<const char*> requests[] = {
      { "fingerprint", "-b", "input.txt" },
      { "fingerprint", "--binary", "input.txt" },
      { "fingerprint", "input.txt", "-b" },
   };

   for (const auto& request : requests)
   {
      const ParseResult result = attempt(request);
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
   const ParseResult result = attempt(
      { "fingerprint", "--binary", "--output", "digest.bin", "input.txt" });
   REQUIRE_FALSE(result.threw);
   CHECK(result.context.format == OutputFormat::Binary);
   CHECK(*result.context.output_path == "digest.bin");
}

TEST_CASE("help flags are honoured immediately and successfully")
{
   for (const char* flag : { "-?", "-h", "-help", "--help" })
   {
      const ParseResult result = attempt({ "fingerprint", flag });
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
   const Case cases[] = {
      { { "fingerprint" }, "no input file given" },
      { { "fingerprint", "--bogus", "input.txt" }, "unknown option '--bogus'" },
      { { "fingerprint", "-o" }, "requires a file path" },
      { { "fingerprint", "one.txt", "two.txt" },
        "unexpected extra operand 'two.txt'" },
      { { "fingerprint", "-b", "-hex", "input.txt" }, "mutually exclusive" },
      { { "fingerprint", "-" }, "standard input is not supported" },
   };

   for (const Case& item : cases)
   {
      const ParseResult result = attempt(item.arguments);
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

TEST_CASE("usage_string documents the flags and the routing matrix")
{
   const std::string usage = usage_string("fingerprint");
   CHECK_THAT(usage,
              Catch::Matchers::ContainsSubstring(
                 "Usage: fingerprint [options] <input-file>"));
   for (const char* fragment : { "-o, --output",
                                 "-hex, --hex",
                                 "-b, --binary",
                                 "-?, -h, -help",
                                 "rejected: binary output needs a file",
                                 "Exit codes" })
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
   CHECK_THAT(captured.text(),
              Catch::Matchers::ContainsSubstring(
                 "fingerprint: usage: no input file given"));
   CHECK_THAT(captured.text(),
              Catch::Matchers::ContainsSubstring("Try 'fingerprint -help'"));

   const ErrorContext input_error { ErrorStage::Input,
                                    ExitCode::InputError,
                                    "cannot open 'x'" };
   CHECK(shutdown_and_report(input_error) ==
         std::to_underlying(ExitCode::InputError));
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
