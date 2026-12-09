// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file errors.hpp
 * @brief Shared error type, failure stages and process exit codes.
 *
 * Blueprint reference: §3B (`shutdown_and_report(error_context)`), §4
 * ("Exit Code (0 for success, >0 for failure)").
 *
 * Requires C++23; this header also enforces that for the whole project.
 */
#ifndef FINGERPRINT_ERRORS_HPP
#define FINGERPRINT_ERRORS_HPP

#include <stdexcept>
#include <string>
#include <version> // feature-test macros, checked by the gate below

// Project-wide language gate (single source of truth for the C++23
// requirement). Every header includes this one, so an old toolchain fails here
// with a readable message instead of dozens of confusing diagnostics further
// down.
//
// The floor is 202100L rather than 202302L on purpose, and it was wrong at
// 202110L: measured values of __cplusplus in -std=c++23 mode are 202100L for
// GCC 13.3.0 (ubuntu-24.04 runner, 2026-12-06) and 202302L for Apple clang
// 17/21, Homebrew clang 23.1.5 and GCC 16.2.0. C++20 mode reports 202002L
// everywhere, so 202100L accepts every compiler that claims C++23 and rejects
// everything older — including our own stated minimum, GCC 13, which a 202110L
// floor excluded. All measurements: docs/CPP23-COMPATIBILITY.md (F1).
#if !defined(__cplusplus) || __cplusplus < 202100L
#error                                                                         \
   "fingerprint requires C++23: build with -std=c++23 (or newer). See docs/CPP23-COMPATIBILITY.md."
#endif

// A date cannot identify a standard, so the second check asks for the library
// facility this project actually requires rather than trusting a year. This is
// what would have caught the wrong floor above: GCC 13 has std::to_underlying
// but reports an early C++2b date value.
#if !defined(__cpp_lib_to_underlying)
#error                                                                         \
   "fingerprint requires std::to_underlying from a C++23 standard library. See docs/CPP23-COMPATIBILITY.md."
#endif

namespace fingerprint
{

   /// Process exit codes. 0 means success; every other value is a distinct
   /// failure.
   enum class ExitCode : int
   {
      Success = 0,     ///< Digest produced and delivered as requested.
      UsageError = 1,  ///< Malformed command line (bad flag, missing operand).
      InputError = 2,  ///< Input file cannot be opened or read.
      OutputError = 3, ///< Output file cannot be opened or written.
      CryptoError = 4, ///< Hashing failed (OpenSSL / provider problem).
      UnexpectedError = 5, ///< Anything that escaped the typed error path.
   };

   /// Which layer of the pipeline detected the failure; drives message wording.
   enum class ErrorStage : int
   {
      ArgumentParsing, ///< Presentation layer: command line rejected.
      Input,           ///< Service layer: reading the input stream failed.
      Hashing,         ///< Service layer: digest computation failed.
      Output,          ///< Service layer: writing the result failed.
      Unknown,         ///< Unclassified / foreign exception.
   };

   /**
    * @brief Human-readable label for a failure stage, used in diagnostics.
    * @param stage The stage to name.
    * @return Lowercase label such as "usage" or "input"; never null.
    */
   const char* to_string(ErrorStage stage) noexcept;

   /// Typed failure carrying both a user-facing message and its exit code.
   class FingerprintError : public std::runtime_error
   {
      public:
         /// Constructs the error.
         /// @param stage Layer where the failure originated.
         /// @param code  Exit code to report for this failure.
         /// @param message User-facing, single-sentence description (no
         /// trailing period).
         FingerprintError(ErrorStage stage,
                          ExitCode code,
                          const std::string& message)
             : std::runtime_error(message), stage_(stage), code_(code)
         {
         }

         /// @return The layer that raised this error.
         [[nodiscard]] ErrorStage stage() const noexcept
         {
            return stage_;
         }

         /// @return The exit code associated with this failure.
         [[nodiscard]] ExitCode exit_code() const noexcept
         {
            return code_;
         }

      private:
         ErrorStage stage_;
         ExitCode code_;
   };

} // namespace fingerprint

#endif // FINGERPRINT_ERRORS_HPP
