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
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined(_WIN32)
// _setmode/_fileno/_O_BINARY: the console byte-exactness fix in main().
#include <fcntl.h>
#include <io.h>
#endif

#include "fingerprint/cli.hpp"
#include "fingerprint/crypto.hpp"
#include "fingerprint/io.hpp"

namespace
{

   using namespace fingerprint;

   /// The release this build is. Owner request, 2026-12-23: `fp --version`
   /// prints it, in the suite tools' shape ("<name> <version>", fixed
   /// product name — the version identifies the product, not the file it was
   /// invoked as). docs/PROJECT.md says the newest tag is the current
   /// release and deliberately keeps no version sentence in the docs; this
   /// constant is the one place the binary states it, and cutting a release
   /// updates it with the tag. (0.2.2 = tag v0.2.2 as of 2026-12-23.)
   constexpr std::string_view kVersion { "0.2.2" };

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
    * @brief Resolve @p p for an identity comparison ("is this the same file?").
    * @param p The path to resolve; relative or absolute, existing or not.
    * @return The fully resolved path, absolute on every standard library.
    *
    * Every "same file?" check in this file must compare two results of this
    * function, never two bare `weakly_canonical()` calls. Measured
    * 2026-12-21 (GCC 16 vs Apple clang, same source): for a *missing* path
    * with no directory component, libstdc++'s `weakly_canonical()` returns
    * the relative name untouched (`"in.sha256"`) while libc++ prepends the
    * working directory — so under libstdc++ the input `in.sha256` and the
    * destination `./in.sha256` compared unequal and matrix row T091 went red
    * on Linux CI. `absolute()` first puts both operands into the resolution
    * from the same starting point; `weakly_canonical()` then does what its
    * name says on either library. This keeps D11's requirement intact: the
    * comparison still sees resolved, post-suffix names — `absolute()` alone
    * was the version that never fired.
    */
   std::filesystem::path resolved_identity(const std::filesystem::path& p)
   {
      return std::filesystem::weakly_canonical(std::filesystem::absolute(p));
   }

   /**
    * @brief Every path that @p argv_zero could denote as the running image.
    *
    * A name containing a slash denotes one specific file, so resolving it
    * against the working directory is correct. A **bare** name did not come
    * from the working directory at all — it came from a `PATH` search — so
    * canonicalising it alone names some unrelated file and leaves `-o` free to
    * point at the real image. That was measured, not theorised: with the image
    * installed as `bin/fpY.sha256`, invoked bare from another directory,
    * `fpY.sha256 -f -o <abs>/bin/fpY.sha256 in.txt` replaced an 84 KB
    * executable with 32 raw digest bytes and exited 0, because check 2 compared
    * the destination against `<cwd>/fpY.sha256` and `-f` had already silenced
    * check 3.
    *
    * So each `PATH` entry contributes a candidate and matching any one of them
    * is enough to refuse. Deliberately conservative: candidates are accepted on
    * mere existence rather than requiring the executable bit, because
    * over-refusing in a safety guard costs an error message while
    * under-refusing costs the user their program. Uses only `std::filesystem`
    * and `getenv`, so there is no platform call and both CI images behave
    * identically.
    */
   std::vector<std::filesystem::path> image_candidates(const char* argv_zero)
   {
      if (argv_zero == nullptr || std::string_view(argv_zero).empty())
      {
         return {};
      }

      const std::filesystem::path invoked { argv_zero };
      if (invoked.has_filename() && invoked != invoked.filename())
      {
         // Contains a directory separator: one unambiguous candidate.
         return { resolved_identity(invoked) };
      }

      std::vector<std::filesystem::path> candidates;
      const char* from_environment { std::getenv("PATH") };
      if (from_environment != nullptr)
      {
         // The separator is POSIX's ':' and Windows's ';'. Hard-coding ':'
         // there would split every drive-letter entry at its colon ("C:"
         // becomes a directory named "C") and the whole scan would degrade
         // to no candidates — a guard that silently stops checking. Found
         // by reading the Windows build of the matrix suite (2026-12-21);
         // no test fires it yet, because every invocation in the suite
         // carries a separator — the fix keeps the guard honest for bare
         // names on the platform that now runs the suite.
#ifdef _WIN32
         constexpr char kPathSeparator { ';' };
#else
         constexpr char kPathSeparator { ':' };
#endif
         std::string_view remaining { from_environment };
         while (not remaining.empty())
         {
            const auto separator { remaining.find(kPathSeparator) };
            // POSIX: an empty entry means the current directory.
            const std::filesystem::path directory {
               separator == std::string_view::npos ?
                  remaining :
                  remaining.substr(0, separator)
            };
            if (directory.empty())
            {
               candidates.push_back(resolved_identity(invoked));
            }
            else if (std::filesystem::symlink_status(directory / invoked)
                        .type() != std::filesystem::file_type::not_found)
            {
               candidates.push_back(resolved_identity(directory / invoked));
            }
            if (separator == std::string_view::npos)
            {
               break;
            }
            remaining.remove_prefix(separator + 1);
         }
      }

      // No usable PATH: degrade to the previous best effort rather than to no
      // check at all, so a stripped environment cannot disable the guard.
      if (candidates.empty())
      {
         candidates.push_back(resolved_identity(invoked));
      }
      return candidates;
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
    * replace its own input or its own binary. Both sides go through
    * resolved_identity() (absolute + weakly_canonical) because bare
    * `weakly_canonical()` alone is standard-library-dependent for missing
    * relative paths — see its note for the measurement that settled it.
    *
    * For check 2 a bare @p argv_zero is expanded across `PATH` first, since
    * such a name was not found in the working directory — see
    * image_candidates().
    *
    * `context.output_path` already carries the final name: `parse_arguments()`
    * applies the `.sha256` suffix rule before we get here, so every check sees
    * exactly what would be written.
    */
   void validate_destination(const CommandContext& context, char* argv_zero)
   {
      const std::filesystem::path output_resolved { resolved_identity(
         context.output_path.value()) };

      // Check 1: the digest must not replace the file it was computed from.
      if (resolved_identity(context.input_path) == output_resolved)
      {
         // D23 (matrix T095): when a symbolic link is what made two different
         // spellings land on one file, the message says so — "must be
         // different" alone reads like a false alarm when the names visibly
         // are not.
         const std::string via_link {
            (std::filesystem::is_symlink(context.input_path) ||
             std::filesystem::is_symlink(context.output_path.value())) ?
               " (one of the paths is a symbolic link)" :
               ""
         };
         throw FingerprintError(
            ErrorStage::ArgumentParsing,
            ExitCode::UsageError,
            "input and output paths must be different: '" + context.input_path +
               "' and '" + context.output_path.value() + "'" + via_link);
      }

      // Check 2: the digest must not replace this program. Bare invocations are
      // resolved against every PATH entry (see image_candidates), so a lookup
      // that did not go through the working directory can no longer hide the
      // image. What remains unprovable without a platform call is an argv[0]
      // that lies: `exec -a unrelated fp …` reports a name matching nothing,
      // and portable C++ has no way to ask which image it is running (Linux has
      // /proc/self/exe, macOS _NSGetExecutablePath). Such an invocation is
      // deliberate subterfuge by the caller rather than a mistyped flag, so it
      // is out of scope here.
      for (const auto& candidate : image_candidates(argv_zero))
      {
         if (candidate == output_resolved)
         {
            throw FingerprintError(ErrorStage::ArgumentParsing,
                                   ExitCode::UsageError,
                                   "output path '" +
                                      context.output_path.value() +
                                      "' is the executable itself; this would "
                                      "destroy the program.");
         }
      }

      // T055: a missing output directory gets its own message instead of the
      // generic write failure that would follow from opening the file — the
      // cause the user can fix is the cause the message should name.
      const std::filesystem::path parent { output_resolved.parent_path() };
      if (!parent.empty() && !std::filesystem::exists(parent))
      {
         throw FingerprintError(ErrorStage::Output,
                                ExitCode::OutputError,
                                "output directory '" + parent.string() +
                                   "' does not exist");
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
      //
      // D23 (matrix T075/T076) splits the refusal in two. A symbolic link —
      // dangling or not — is refused even with -f: -f replaces a regular file,
      // an explicit replacement request, but writing THROUGH a link lands bytes
      // at a location the user never named. A regular file or directory keeps
      // the classic rule: refused without -f, replaced with it.
      const std::filesystem::file_status destination {
         std::filesystem::symlink_status(output_resolved)
      };
      if (destination.type() == std::filesystem::file_type::symlink)
      {
         throw FingerprintError(ErrorStage::Output,
                                ExitCode::OutputError,
                                "the destination '" +
                                   context.output_path.value() +
                                   "' is a symbolic link; refusing to write "
                                   "through it (with or without -f); remove "
                                   "the link or choose another name");
      }
      if (!context.allow_overwrite &&
          destination.type() != std::filesystem::file_type::not_found)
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
      const CommandContext context { parse_arguments(argc, argv) };

      if (context.action == Action::ShowHelp)
      {
         std::cout << usage_string(context.program_name);
         std::cout.flush();
         // D24 (matrix T005-T007): the arguments that accompanied the help
         // request were ignored; printing usage in silence would teach users
         // the options did something, so the note names them.
         std::string ignored;
         for (int index { 1 }; index < argc; ++index)
         {
            if (argv[index] == nullptr ||
                is_help_flag(std::string_view(argv[index])))
            {
               continue;
            }
            if (!ignored.empty())
            {
               ignored += ", ";
            }
            ignored += "'" + std::string(argv[index]) + "'";
         }
         if (!ignored.empty())
         {
            std::cerr << "note: ignored " << ignored << " - help takes "
                      << "precedence\n";
         }
         return std::to_underlying(ExitCode::Success);
      }

      if (context.action == Action::ShowVersion)
      {
         // Matrix section V: the line goes out and nothing else happens —
         // parse_arguments stopped at the flag, so no file is touched.
         std::cout << "fp " << kVersion << '\n';
         std::cout.flush();
         return std::to_underlying(ExitCode::Success);
      }

      // D24 (matrix T078): -f with console output is accepted but means
      // nothing; saying so beats a flag that appears to have done something.
      if (context.destination == OutputDestination::Console &&
          context.allow_overwrite)
      {
         std::cerr << "note: '-f' ignored: output goes to the console\n";
      }

      if (context.output_path.has_value())
      {
         validate_destination(context, argv[0]);
      }

      // T114: a directory as input is refused with its own message; without
      // the pre-check the failure would surface as an unreadable-input error
      // whose wording hides what the input actually was.
      if (std::filesystem::is_directory(context.input_path))
      {
         throw FingerprintError(ErrorStage::Input,
                                ExitCode::InputError,
                                "input '" + context.input_path +
                                   "' is a directory");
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
   // The console contract is byte-exact (invariant 2: 64 hex characters plus
   // one trailing newline), and text-mode stdout on Windows translates '\n'
   // into "\r\n" — measured 2026-12-19, the console digest arrived with a
   // carriage return the file form did not have. The C runtime's binary mode
   // switches the translation off; on POSIX there is no such mode and no
   // translation, so both platforms keep the same bytes. Same pattern as the
   // platform branch in src/core/identity.cpp.
#if defined(_WIN32)
   _setmode(_fileno(stdout), _O_BINARY);
#endif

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
