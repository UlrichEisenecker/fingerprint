// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file test_support.hpp
 * @brief Fixtures shared by the tests: a self-cleaning scratch directory,
 * whole-file read/write helpers, and the plumbing for driving `build/fp` as a
 * subprocess.
 *
 * One definition of each — these were duplicated the moment a second test file
 * needed them. Everything is `inline`, because this header has more than one
 * translation unit. Anything here must stay portable: CI runs it on libc++ and
 * libstdc++.
 */
#ifndef FINGERPRINT_TEST_SUPPORT_HPP
#define FINGERPRINT_TEST_SUPPORT_HPP

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>

namespace fingerprint::testing
{

   /**
    * @brief Self-cleaning scratch directory under the system temp folder.
    *
    * The directory is removed on construction (so a crashed earlier run cannot
    * leave stale files behind) and again on destruction.
    */
   class TempDir
   {
      public:
         explicit TempDir(std::string_view name)
             : directory_(std::filesystem::temp_directory_path() /
                          "fingerprint-tests" / std::string(name))
         {
            std::error_code ignored;
            std::filesystem::remove_all(directory_, ignored);
            std::filesystem::create_directories(directory_);
         }

         TempDir(const TempDir&) = delete;
         TempDir& operator=(const TempDir&) = delete;

         ~TempDir()
         {
            std::error_code ignored;
            std::filesystem::remove_all(directory_, ignored);
         }

         [[nodiscard]] const std::filesystem::path& path() const noexcept
         {
            return directory_;
         }

         [[nodiscard]] std::filesystem::path file(std::string_view name) const
         {
            return directory_ / std::string(name);
         }

      private:
         std::filesystem::path directory_;
   };

   /// Writes @p text to @p path, truncating it; fails the test if that is not
   /// possible.
   inline void write_text_file(const std::filesystem::path& path,
                               std::string_view text)
   {
      std::ofstream stream(path, std::ios::binary | std::ios::trunc);
      REQUIRE(stream.is_open());
      stream.write(text.data(), static_cast<std::streamsize>(text.size()));
      REQUIRE(stream.good());
   }

   /// Returns the whole file as a string; fails the test if it cannot be read.
   inline std::string read_whole_file(const std::filesystem::path& path)
   {
      std::ifstream stream(path, std::ios::binary);
      REQUIRE(stream.is_open());
      std::ostringstream buffer;
      buffer << stream.rdbuf();
      return buffer.str();
   }

   /**
    * @brief The executable under test: `$FINGERPRINT_BIN` if set, else the
    * build product.
    *
    * `make test` runs from the repository root, so the relative default
    * resolves there. The variable is named after the project rather than the
    * binary because it points at whichever build of this program a run should
    * exercise.
    */
   inline std::filesystem::path program_path()
   {
      const char* override { std::getenv("FINGERPRINT_BIN") };
      if (override != nullptr && *override != '\0')
      {
         return std::filesystem::weakly_canonical(override);
      }
      return std::filesystem::weakly_canonical("build/fp");
   }

   /**
    * @brief Quote one word for the shell that will actually run it.
    *
    * On POSIX the shell is `/bin/sh` and single quotes need no escaping
    * inside them, so an embedded quote closes the string and reopens as
    * `'\''`. On Windows `std::system()` hands the line to `cmd.exe`, which
    * treats single quotes as literal characters (measured 2026-12-19: every
    * subprocess case failed with a "Die Syntax für den Dateinamen … ist
    * falsch" message), so the word goes in double quotes instead, with
    * embedded quotes and percent signs escaped the way cmd.exe wants.
    * Paths with spaces work in both dialects; neither dialect is a subset
    * of the other, which is why this is one function with two branches
    * and not a shared quoting trick.
    */
   inline std::string shell_quote(std::string_view text)
   {
#ifdef _WIN32
      // Forward slashes, no quoting. The line this feeds reaches sh through
      // cmd.exe (see system_line below), and measured 2026-12-19: backslash
      // paths do not survive that chain (C:\tmp\x arrived as C:tmpx),
      // while forward-slash paths do, unquoted and untouched. Windows
      // accepts both separators everywhere these paths are used, so the
      // conversion is free; the temp directories and log names the tests
      // build contain no spaces, so no quoting is needed either.
      std::string converted { text };
      for (char& character : converted)
      {
         if (character == '\\')
         {
            character = '/';
         }
      }
      return converted;
#else
      std::string quoted { "'" };
      for (const char character : text)
      {
         if (character == '\'')
         {
            quoted += R"(''')";
         }
         else
         {
            quoted += character;
         }
      }
      return quoted + "'";
#endif
   }

   /// Outcome of one subprocess run. `status` is the raw `std::system()` value,
   /// which is implementation-defined — tests therefore assert only zero versus
   /// non-zero instead of decoding an exit code (that would need
   /// `<sys/wait.h>`). To learn *which* refusal fired, match @c error against
   /// the message text.
   struct RunResult
   {
         int status;
         std::string output;
         std::string error;
   };

   /**
    * @brief The shell invocation that runs @p line on this platform, writing
    * the script to @p script_path on Windows.
    *
    * The command strings the tests build are POSIX shell syntax — `./prog`
    * to invoke a program, `&&`, redirections, `""` for an empty argument —
    * and `std::system()` hands them to `/bin/sh` on POSIX but to `cmd.exe`
    * on Windows. Wrapping the line in `sh -c "…"` is not enough there:
    * cmd.exe parses the quotes before sh sees them, so an embedded `""`
    * loses its emptiness and the redirections can land in the wrong quoting
    * state (measured 2026-12-21: the matrix suite's empty-argument rows
    * produced no capture files at all). The reliable shape is a script
    * file: the line is written verbatim to @p script_path and invoked as
    * `sh <script_path>`, so sh parses exactly what the test wrote and no
    * quote layer exists to eat anything. Git for Windows ships `sh` on the
    * PATH; where none exists the line runs unchanged and the case fails
    * loudly rather than silently passing. Unix and the CI images take the
    * first branch and are untouched.
    */
   inline std::string system_line(const std::string& line,
                                  const std::filesystem::path& script_path)
   {
#ifdef _WIN32
      {
         std::ofstream script { script_path,
                                std::ios::binary | std::ios::trunc };
         REQUIRE(script.is_open());
         script << line << '\n';
      }
      return "sh " + script_path.string();
#else
      (void)script_path;
      return line;
#endif
   }

   /**
    * @brief Runs @p command with @p dir as its working directory.
    *
    * The `cd` happens inside the shell, so the test process keeps its own
    * working directory — several cases depend on relative paths resolving
    * against the scratch directory without disturbing other tests. stdout and
    * stderr go to files in @p dir: letting them reach the terminal would
    * interleave with Catch2's report.
    */
   inline RunResult run_in(const std::filesystem::path& dir,
                           const std::string& command)
   {
      const std::string line { "cd " + shell_quote(dir.string()) + " && ( " +
                               command + " ) > " +
                               shell_quote((dir / "stdout.log").string()) +
                               " 2> " +
                               shell_quote((dir / "stderr.log").string()) };

      const std::string invocation { system_line(line, dir / "run-script.sh") };
      const int status { std::system(invocation.c_str()) };
      std::error_code ignored;
      std::filesystem::remove(dir / "run-script.sh", ignored);
      return RunResult { status,
                         read_whole_file(dir / "stdout.log"),
                         read_whole_file(dir / "stderr.log") };
   }

   /**
    * @brief Copies the executable into @p scratch under a new name.
    *
    * Mode bits are transferred explicitly. `std::filesystem::copy_file` has no
    * "preserve permissions" option — that enumerator belongs to Boost, not to
    * the standard — and whether an implementation carries the mode over anyway
    * is not something a test should lean on: a non-runnable copy would let
    * every guard case pass for entirely the wrong reason.
    */
   inline std::filesystem::path copy_program(const TempDir& scratch,
                                             std::string_view name)
   {
      const std::filesystem::path source { program_path() };
      INFO("executable under test: " << source.string());
      REQUIRE(std::filesystem::is_regular_file(source));

      std::error_code ignored;
      const std::filesystem::perms mode {
         std::filesystem::status(source, ignored).permissions()
      };
      REQUIRE_FALSE(ignored);

      const std::filesystem::path target { scratch.file(name) };
      std::filesystem::copy_file(
         source,
         target,
         std::filesystem::copy_options::overwrite_existing,
         ignored);
      REQUIRE_FALSE(ignored);

      std::filesystem::permissions(
         target, mode, std::filesystem::perm_options::replace, ignored);
      REQUIRE_FALSE(ignored);
      return target;
   }

   /**
    * @brief The platform's reference SHA-256 tool, or an empty string if there
    * is none.
    *
    * Linux runners provide `sha256sum`; base macOS has `/sbin/sha256sum` and
    * `/usr/bin/shasum`. Probing at run time rather than assuming by platform
    * keeps the comparison tests meaningful on both CI images and honest on a
    * machine with neither.
    *
    * Two details are load-bearing. Probe **only the program word**, never the
    * whole command line: `command -v 'shasum -a 256'` searches for a file
    * literally named "shasum -a 256" and always fails, which would make the
    * documented fallback unreachable and turn a real comparison into a silent
    * skip. And redirect the probe's output: `command -v` prints the path it
    * found on success, so an unredirected probe leaks one line per call onto
    * the terminal in the middle of Catch2's report.
    */
   inline std::string reference_sha256_command()
   {
      // Program to look up, and the arguments that select SHA-256 for it.
      struct Candidate
      {
            const char* program;
            const char* arguments;
      };

      for (const Candidate candidate : { Candidate { "sha256sum", "" },
                                         Candidate { "/sbin/sha256sum", "" },
                                         Candidate { "shasum", " -a 256" } })
      {
         const std::string probe {
            "command -v " + shell_quote(candidate.program) + " > /dev/null 2>&1"
         };
         if (std::system(probe.c_str()) == 0)
         {
            return std::string { candidate.program } + candidate.arguments;
         }
      }
      return {};
   }

   /// Prints the reference tool's 64 hex characters for @p file, or an empty
   /// string when no reference tool exists. Both tools print `<digest> <path>`,
   /// so only the first field is kept; running in @p scratch keeps the path
   /// argument short and the same on every platform.
   inline std::string reference_sha256_of(const TempDir& scratch,
                                          const std::filesystem::path& file)
   {
      const std::string tool { reference_sha256_command() };
      if (tool.empty())
      {
         return {};
      }

      const RunResult result { run_in(
         scratch.path(), tool + " " + shell_quote(file.filename().string())) };
      if (result.status != 0)
      {
         return {};
      }
      return result.output.substr(0, result.output.find_first_of(" \t\n"));
   }

} // namespace fingerprint::testing

#endif // FINGERPRINT_TEST_SUPPORT_HPP
