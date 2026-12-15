// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file dupes_cli_test.cpp
 * @brief Integration tests for `fdf-dupes` — the tool as a user meets it,
 * through a shell.
 */
#include "cli_runner.hpp"
#include "scratch.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

namespace
{
   using fdf::testing::RunResult;

   RunResult run(const fdf::testing::Scratch& scratch,
                 const std::string& arguments)
   {
      return fdf::testing::run_tool(
         fdf::testing::tool_path("FDF_DUPES_BIN", "build/fdf-dupes"),
         scratch.root(),
         arguments,
         fdf::testing::captures_for(scratch));
   }

   void write_pair(const fdf::testing::Scratch& scratch,
                   const std::string& name,
                   char fill)
   {
      scratch.write_bytes(name + "-a.bin", std::string(64, fill));
      scratch.write_bytes(name + "-b.bin", std::string(64, fill));
   }

   std::vector<std::string> snapshot(const std::filesystem::path& root)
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
} // namespace

TEST_CASE("help exits 0 and describes the tool")
{
   const fdf::testing::Scratch scratch { "cli-help" };
   const auto result = run(scratch, "--help");

   CHECK(result.status == 0);
   CHECK(result.out.find("Usage: fdf-dupes") != std::string::npos);
   CHECK(result.out.find("--json") != std::string::npos);
}

TEST_CASE("a missing directory is a usage error, and says so")
{
   const fdf::testing::Scratch scratch { "cli-noarg" };
   const auto result = run(scratch, "");

   CHECK(result.status == 1);
   CHECK(result.err.find("Usage: fdf-dupes") != std::string::npos);
}

TEST_CASE("an unknown option is a usage error, not a silent success")
{
   const fdf::testing::Scratch scratch { "cli-badopt" };
   write_pair(scratch, "dup", 'a');
   const auto result = run(scratch, "--nonsense .");

   CHECK(result.status == 1);
   CHECK(result.err.find("unknown option") != std::string::npos);
}

TEST_CASE("duplicates inside one tree are reported as TSV")
{
   const fdf::testing::Scratch scratch { "cli-tsv" };
   write_pair(scratch, "dup", 'a');
   scratch.write_bytes("lonely.bin", std::string(64, 'b'));

   const auto result = run(scratch, ".");
   CHECK(result.status == 0);
   CHECK(result.out.starts_with("# tool=fdf-dupes"));
   CHECK(result.out.find("duplicate\t") != std::string::npos);
   CHECK(result.out.find("dup-a.bin") != std::string::npos);
   CHECK(result.out.find("lonely.bin") == std::string::npos);
   CHECK(result.err.find("scanned") != std::string::npos);
}

TEST_CASE("--json produces JSON and --null produces NUL-terminated records")
{
   const fdf::testing::Scratch scratch { "cli-formats" };
   write_pair(scratch, "dup", 'a');

   const auto json = run(scratch, "--json .");
   CHECK(json.status == 0);
   CHECK(json.out.starts_with("{"));
   CHECK(json.out.find("\"groups\": [") != std::string::npos);

   const auto nul = run(scratch, "--null .");
   CHECK(nul.status == 0);
   CHECK(nul.out.find('\0') != std::string::npos);
}

TEST_CASE("a directory that cannot be walked is an input error")
{
   const fdf::testing::Scratch scratch { "cli-missing" };
   const auto result = run(scratch, "nowhere");

   CHECK(result.status == 2);
   CHECK(result.err.find("cannot be walked") != std::string::npos);
}

TEST_CASE("a tree with no duplicates exits 0 and reports nothing")
{
   const fdf::testing::Scratch scratch { "cli-none" };
   scratch.write_bytes("one.bin", std::string(32, 'a'));
   scratch.write_bytes("two.bin", std::string(32, 'b'));

   const auto result = run(scratch, ".");
   CHECK(result.status == 0);
   CHECK(result.out.find("duplicate\t") == std::string::npos);
   CHECK(result.out.find("# empty_files=0\n") != std::string::npos);
}

TEST_CASE("the tool changes nothing it reports on")
{
   const fdf::testing::Scratch scratch { "cli-readonly" };
   write_pair(scratch, "dup", 'a');
   scratch.write_bytes("other.bin", std::string(16, 'c'));

   // §1 promises the tool never deletes, renames, moves, links or modifies. The
   // captures live outside the tree, so the harness cannot be mistaken for a
   // change the tool made.
   const auto before = snapshot(scratch.root());
   const auto result = run(scratch, ".");
   CHECK(result.status == 0);
   CHECK(snapshot(scratch.root()) == before);
}
