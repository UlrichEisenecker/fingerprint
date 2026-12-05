// SPDX-License-Identifier: MIT
/**
 * @file main.cpp
 * @brief Orchestration layer: the transaction boundary of one fingerprint run
 *        (blueprint §2 / §3B).
 */
#include <exception>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>

#include "fingerprint/cli.hpp"
#include "fingerprint/crypto.hpp"
#include "fingerprint/io.hpp"

namespace {

using namespace fingerprint;

/// Delivers @p digest to the destination/format resolved by the parser.
void deliver(const CommandContext& context, const Digest& digest) {
  const bool want_hex = (context.format == OutputFormat::Hex);

  if (context.destination == OutputDestination::File) {
    const std::string payload = want_hex ? digest_to_hex_string(digest) : digest_to_binary_string(digest);
    write_output_file(*context.output_path, payload, want_hex ? OutputMode::Hex : OutputMode::Binary);
    return;
  }

  if (want_hex) {
    std::cout << digest_to_hex_string(digest) << '\n';
  } else {
    const std::string raw = digest_to_binary_string(digest);
    std::cout.write(raw.data(), static_cast<std::streamsize>(raw.size()));
  }
  std::cout.flush();
}

/// Runs the happy path; every failure is signalled by a thrown FingerprintError.
int run(int argc, char* argv[]) {
  const CommandContext context = parse_arguments(argc, argv);

  if (context.action == Action::ShowHelp) {
    std::cout << usage_string(context.program_name);
    std::cout.flush();
    return std::to_underlying(ExitCode::Success);
  }

  std::ifstream input = read_input_file(context.input_path);
  const Digest digest = calculate_fingerprint(input);

  if (context.binary_console_requested) {
    // Blueprint §4 routes `-b -o <path>` to the console; say why the file stays untouched.
    std::cerr << "fingerprint: note: '-b' overrides '-o'; binary digest written to stdout, '"
              << *context.output_path << "' not written\n";
  }

  deliver(context, digest);
  return std::to_underlying(ExitCode::Success);
}

}  // namespace

/**
 * @brief Entry point: parse, compute, deliver — or report gracefully.
 * @param argc Argument count.
 * @param argv Argument vector forwarded verbatim to `parse_arguments`.
 * @return 0 on success, otherwise a value from `fingerprint::ExitCode`.
 */
int main(int argc, char* argv[]) {
  try {
    return run(argc, argv);
  } catch (const FingerprintError& error) {
    return shutdown_and_report(to_error_context(error));
  } catch (const std::exception& exception) {
    return shutdown_and_report(
        ErrorContext{ErrorStage::Unknown, ExitCode::UnexpectedError, exception.what()});
  } catch (...) {
    return shutdown_and_report(ErrorContext{ErrorStage::Unknown, ExitCode::UnexpectedError, "unknown failure"});
  }
}
