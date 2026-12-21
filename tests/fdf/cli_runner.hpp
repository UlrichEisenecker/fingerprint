// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file cli_runner.hpp
 * @brief Shared plumbing for driving the suite's tools from tests.
 *
 * Shared because two tools now have CLI tests, and two copies of a harness
 * drift. The first version ran the tool inside the tree it was scanning, and
 * the test that asserts the tool changes nothing then failed on files the
 * harness itself had written.
 */
#ifndef FDF_TESTS_CLI_RUNNER_HPP
#define FDF_TESTS_CLI_RUNNER_HPP

#include "scratch.hpp"

#include <algorithm>
#include <vector>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

namespace fdf
{
   namespace testing
   {
      /// Quote one word for the shell that will actually run it: `/bin/sh`
      /// on POSIX, `cmd.exe` under `std::system()` on Windows — where single
      /// quotes are literal characters, so the word goes in double quotes
      /// instead. The `fingerprint::testing::shell_quote` in
      /// tests/test_support.hpp carries the same two branches and the full
      /// rationale; the two headers cannot share one definition without one
      /// depending on the other's namespace, and a third copy would drift.
      inline std::string shell_quote(std::string_view word)
      {
#ifdef _WIN32
         // Forward slashes, no quoting: the line reaches sh through cmd.exe,
         // and measured 2026-12-19 backslash paths do not survive that
         // chain (C:\tmp\x arrived as C:tmpx) while forward-slash paths do,
         // unquoted and untouched. Windows accepts both separators here, so
         // the conversion is free. The full rationale lives in
         // fingerprint::testing::shell_quote in tests/test_support.hpp.
         std::string converted { word };
         for (char& character : converted)
         {
            if (character == '\\')
            {
               character = '/';
            }
         }
         return converted;
#else
         std::string out { "'" };
         for (const char character : word)
         {
            if (character == '\'')
            {
               out += "'\\''";
            }
            else
            {
               out.push_back(character);
            }
         }
         out += "'";
         return out;
#endif
      }

      /// Locate a tool, preferring an explicit override so a relocated build
      /// still works.
      inline std::filesystem::path tool_path(const char* environment_variable,
                                             const std::string& fallback)
      {
         const char* override_path = std::getenv(environment_variable);
         if (override_path != nullptr && *override_path != '\0')
         {
            return std::filesystem::weakly_canonical(override_path);
         }
         return std::filesystem::weakly_canonical(fallback);
      }

      /// Every path under `root` with its size, sorted — enough to prove a run
      /// changed nothing.
      inline std::vector<std::string>
      snapshot_of(const std::filesystem::path& root)
      {
         std::vector<std::string> names {};
         for (const auto& entry :
              std::filesystem::recursive_directory_iterator(root))
         {
            names.push_back(
               entry.path().filename().string() + ":" +
               std::to_string(entry.is_regular_file() ?
                                 std::filesystem::file_size(entry.path()) :
                                 0));
         }
         std::sort(names.begin(), names.end());
         return names;
      }

      /// A directory beside the tree for a test's own captured output — never
      /// inside a tree the tool under test is expected to leave untouched.
      inline std::filesystem::path captures_for(const Scratch& scratch)
      {
         return scratch.root().parent_path() /
                (scratch.root().filename().string() + "-captures");
      }

      struct RunResult
      {
            int status { -1 };
            std::string out {};
            std::string err {};
      };

      /// Run `tool` with `arguments` in `work_dir`, capturing all three streams
      /// in `captures`.
      ///
      /// The command strings are POSIX shell syntax, and `std::system()`
      /// hands them to `cmd.exe` on Windows — where even an `sh -c "…"`
      /// wrapper is not enough, because cmd.exe parses the quotes before
      /// sh sees them. There the line is written to a script file and
      /// invoked as `sh <script>`, so sh parses exactly what the test
      /// wrote. The full reasoning and the measured failure live in
      /// `fingerprint::testing::system_line` in tests/test_support.hpp;
      /// the two headers cannot share one definition without one depending
      /// on the other's namespace.
      inline std::string system_line(const std::string& line,
                                     const std::filesystem::path& script_path)
      {
#ifdef _WIN32
         {
            std::ofstream script { script_path,
                                   std::ios::binary | std::ios::trunc };
            script << line << '\n';
         }
         return "sh " + script_path.string();
#else
         (void)script_path;
         return line;
#endif
      }

      /// The exit code comes back through a file rather than the wait status,
      /// so the test does not depend on how that status is encoded.
      inline RunResult run_tool(const std::filesystem::path& tool,
                                const std::filesystem::path& work_dir,
                                const std::string& arguments,
                                const std::filesystem::path& captures)
      {
         std::error_code ec;
         std::filesystem::remove_all(captures, ec);
         std::filesystem::create_directories(captures, ec);

         const std::string command =
            "cd " + shell_quote(work_dir.string()) + " && " +
            shell_quote(tool.string()) + " " + arguments + " > " +
            shell_quote((captures / "stdout.log").string()) + " 2> " +
            shell_quote((captures / "stderr.log").string()) + "; echo $? > " +
            shell_quote((captures / "status.log").string());
         const std::string invocation { system_line(
            command, captures / "run-script.sh") };
         std::system(invocation.c_str());

         const auto read = [](const std::filesystem::path& name)
         {
            std::ifstream in { name, std::ios::binary };
            return std::string { std::istreambuf_iterator<char> { in }, {} };
         };
         RunResult result {};
         const auto status = read(captures / "status.log");
         result.status = status.empty() ? -1 : std::stoi(status);
         result.out = read(captures / "stdout.log");
         result.err = read(captures / "stderr.log");
         std::filesystem::remove_all(captures, ec);
         return result;
      }
   } // namespace testing
} // namespace fdf

#endif // FDF_TESTS_CLI_RUNNER_HPP
