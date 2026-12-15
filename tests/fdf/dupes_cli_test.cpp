// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file dupes_cli_test.cpp
 * @brief Integration tests for `fdf-dupes` — the tool as a user meets it,
 * through a shell.
 */
#include "scratch.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace
{
   /// Quote one word for `/bin/sh`, as the `fp` suite does: single quotes need
   /// no escaping inside.
   std::string shell_quote(const std::string& word)
   {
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
   }

   std::filesystem::path tool_path()
   {
      const char* override_path = std::getenv("FDF_DUPES_BIN");
      if (override_path != nullptr && *override_path != '\0')
      {
         return std::filesystem::weakly_canonical(override_path);
      }
      return std::filesystem::weakly_canonical("build/fdf-dupes");
   }

   struct RunResult
   {
         int status { -1 };
         std::string out {};
         std::string err {};
   };

   /// Run the tool inside `scratch`, capturing all three streams. The exit code
   /// comes back through a file rather than from the wait status, so the test
   /// does not depend on how that status is encoded.
   RunResult run_tool(const fdf::testing::Scratch& scratch,
                      const std::string& arguments)
   {
      const auto root = scratch.root();
      // Captured files live *beside* the tree, never inside it. The first
      // version of this helper wrote them into the scanned directory, and the
      // test that asserts the tool changes nothing then failed because the
      // harness itself had added three files — an instrument that falsifies the
      // reading it is meant to take.
      const auto captures =
         root.parent_path() / (root.filename().string() + "-captures");
      std::error_code ec;
      std::filesystem::remove_all(captures, ec);
      std::filesystem::create_directories(captures, ec);

      const std::string command =
         "cd " + shell_quote(root.string()) + " && " +
         shell_quote(tool_path().string()) + " " + arguments + " > " +
         shell_quote((captures / "stdout.log").string()) + " 2> " +
         shell_quote((captures / "stderr.log").string()) + "; echo $? > " +
         shell_quote((captures / "status.log").string());
      std::system(command.c_str());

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

   void write_pair(const fdf::testing::Scratch& scratch,
                   const std::string& name,
                   char fill)
   {
      scratch.write_bytes(name + "-a.bin", std::string(64, fill));
      scratch.write_bytes(name + "-b.bin", std::string(64, fill));
   }
} // namespace

TEST_CASE("help exits 0 and describes the tool")
{
   const fdf::testing::Scratch scratch { "cli-help" };
   const auto result = run_tool(scratch, "--help");

   CHECK(result.status == 0);
   CHECK(result.out.find("Usage: fdf-dupes") != std::string::npos);
   CHECK(result.out.find("--json") != std::string::npos);
}

TEST_CASE("a missing directory is a usage error, and says so")
{
   const fdf::testing::Scratch scratch { "cli-noarg" };
   const auto result = run_tool(scratch, "");

   CHECK(result.status == 1);
   CHECK(result.err.find("Usage: fdf-dupes") != std::string::npos);
}

TEST_CASE("an unknown option is a usage error, not a silent success")
{
   const fdf::testing::Scratch scratch { "cli-badopt" };
   write_pair(scratch, "dup", 'a');
   const auto result = run_tool(scratch, "--nonsense .");

   CHECK(result.status == 1);
   CHECK(result.err.find("unknown option") != std::string::npos);
}

TEST_CASE("duplicates inside one tree are reported as TSV")
{
   const fdf::testing::Scratch scratch { "cli-tsv" };
   write_pair(scratch, "dup", 'a');
   scratch.write_bytes("lonely.bin", std::string(64, 'b'));

   const auto result = run_tool(scratch, ".");
   CHECK(result.status == 0);
   CHECK(result.out.starts_with("# tool=fdf-dupes"));
   CHECK(result.out.find("duplicate\t") != std::string::npos);
   CHECK(result.out.find("dup-a.bin") != std::string::npos);
   CHECK(result.out.find("lonely.bin") ==
         std::string::npos); // not a duplicate, not reported
   // Progress went to stderr, where it cannot corrupt a piped report.
   CHECK(result.err.find("scanned") != std::string::npos);
}

TEST_CASE("--json produces JSON and --null produces NUL-terminated records")
{
   const fdf::testing::Scratch scratch { "cli-formats" };
   write_pair(scratch, "dup", 'a');

   const auto json = run_tool(scratch, "--json .");
   CHECK(json.status == 0);
   CHECK(json.out.starts_with("{"));
   CHECK(json.out.find("\"groups\": [") != std::string::npos);

   const auto nul = run_tool(scratch, "--null .");
   CHECK(nul.status == 0);
   CHECK(nul.out.find('\0') != std::string::npos);
}

TEST_CASE("a directory that cannot be walked is an input error")
{
   const fdf::testing::Scratch scratch { "cli-missing" };
   const auto result = run_tool(scratch, "nowhere");

   CHECK(result.status == 2);
   CHECK(result.err.find("cannot be walked") != std::string::npos);
}

TEST_CASE("a tree with no duplicates exits 0 and reports nothing")
{
   const fdf::testing::Scratch scratch { "cli-none" };
   scratch.write_bytes("one.bin", std::string(32, 'a'));
   scratch.write_bytes("two.bin", std::string(32, 'b'));

   const auto result = run_tool(scratch, ".");
   CHECK(result.status == 0);
   CHECK(result.out.find("duplicate\t") == std::string::npos);
   CHECK(result.out.find("# empty_files=0\n") != std::string::npos);
}

TEST_CASE("the tool changes nothing it reports on")
{
   const fdf::testing::Scratch scratch { "cli-readonly" };
   write_pair(scratch, "dup", 'a');
   scratch.write_bytes("other.bin", std::string(16, 'c'));

   // Snapshot the tree, run the tool, compare. §1 promises the tool never
   // deletes, renames, moves, links or modifies — a promise worth a test rather
   // than a comment, because the whole point of the tool is that a human
   // decides what happens next.
   const auto snapshot = [](const std::filesystem::path& root)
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
   };
   const auto before = snapshot(scratch.root());
   const auto result = run_tool(scratch, ".");
   CHECK(result.status == 0);
   CHECK(snapshot(scratch.root()) == before);
}
