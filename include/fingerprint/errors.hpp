// SPDX-License-Identifier: MIT
/**
 * @file errors.hpp
 * @brief Shared error type, failure stages and process exit codes.
 *
 * Blueprint reference: §3B (`shutdown_and_report(error_context)`), §4
 * ("Exit Code (0 for success, >0 for failure)").
 */
#ifndef FINGERPRINT_ERRORS_HPP
#define FINGERPRINT_ERRORS_HPP

#include <stdexcept>
#include <string>

namespace fingerprint {

/// Process exit codes. 0 means success; every other value is a distinct failure.
enum class ExitCode : int {
  Success = 0,          ///< Digest produced and delivered as requested.
  UsageError = 1,       ///< Malformed command line (bad flag, missing operand).
  InputError = 2,       ///< Input file cannot be opened or read.
  OutputError = 3,      ///< Output file cannot be opened or written.
  CryptoError = 4,      ///< Hashing failed (OpenSSL / provider problem).
  UnexpectedError = 5,  ///< Anything that escaped the typed error path.
};

/// Which layer of the pipeline detected the failure; drives message wording.
enum class ErrorStage : int {
  ArgumentParsing,  ///< Presentation layer: command line rejected.
  Input,            ///< Service layer: reading the input stream failed.
  Hashing,          ///< Service layer: digest computation failed.
  Output,           ///< Service layer: writing the result failed.
  Unknown,          ///< Unclassified / foreign exception.
};

/**
 * @brief Human-readable label for a failure stage, used in diagnostics.
 * @param stage The stage to name.
 * @return Lowercase label such as "usage" or "input"; never null.
 */
const char* to_string(ErrorStage stage) noexcept;

/// Typed failure carrying both a user-facing message and its exit code.
class FingerprintError : public std::runtime_error {
public:
  /// Constructs the error.
  /// @param stage Layer where the failure originated.
  /// @param code  Exit code to report for this failure.
  /// @param message User-facing, single-sentence description (no trailing period).
  FingerprintError(ErrorStage stage, ExitCode code, const std::string& message)
      : std::runtime_error(message), stage_(stage), code_(code) {}

  /// @return The layer that raised this error.
  [[nodiscard]] ErrorStage stage() const noexcept { return stage_; }

  /// @return The exit code associated with this failure.
  [[nodiscard]] ExitCode exit_code() const noexcept { return code_; }

private:
  ErrorStage stage_;
  ExitCode code_;
};

}  // namespace fingerprint

#endif  // FINGERPRINT_ERRORS_HPP
