// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file summary_cli_test.cpp
 * @brief Tests for `--summary`: totals, and the honesty about what they leave
 * out.
 */
#include "cli_runner.hpp"
#include "scratch.hpp"

#include <catch2/catch_test_macros.hpp>

#include <string>

namespace
{
   using fdf::testing::RunResult;
   using fdf::testing::Scratch;

   /// Four copies of a 1000-byte file and two of a 1500-byte one: 6 files, 2
   /// groups, 7000 bytes occupied, and 3×1000 + 1×1500 = 4500 reclaimable
   /// keeping one copy of each.
   void write_known_tree(const Scratch& scratch)
   {
      for (int i = 0; i < 4; ++i)
      {
         scratch.write("a" + std::to_string(i) + ".bin", 1000, 'a');
      }
      for (int i = 0; i < 2; ++i)
      {
         scratch.write("b" + std::to_string(i) + ".bin", 1500, 'b');
      }
   }

   RunResult run_dupes(const Scratch& scratch, const std::string& arguments)
   {
      return fdf::testing::run_tool(
         fdf::testing::tool_path("FDF_DUPES_BIN", "build/fdf-dupes"),
         scratch.root(),
         arguments,
         fdf::testing::captures_for(scratch));
   }
} // namespace

TEST_CASE("summary: the numbers are exact, not rounded into vagueness")
{
   const Scratch scratch { "summary-numbers" };
   write_known_tree(scratch);

   const auto result = run_dupes(scratch, "--summary .");
   CHECK(result.status == 0);
   CHECK(result.out.find(
            "groups=2 files=6 occupied_bytes=7000 reclaimable_bytes=4500") !=
         std::string::npos);
}

TEST_CASE(
   "summary: reclaimable is stated as the total minus one file per group")
{
   const Scratch scratch { "summary-meaning" };
   write_known_tree(scratch);

   const auto result = run_dupes(scratch, "--summary .");
   // The owner's point: without this sentence a reader cannot tell what the
   // totals omit, and a number they cannot interpret is worse than none.
   CHECK(result.out.find("minus one file per group") != std::string::npos);
}

TEST_CASE("summary: it says in so many words that nothing is listed")
{
   const Scratch scratch { "summary-honest" };
   write_known_tree(scratch);

   const auto result = run_dupes(scratch, "--summary .");
   CHECK(result.out.find("no duplicate files are listed in this mode") !=
         std::string::npos);
   CHECK(result.out.find("a0.bin") == std::string::npos); // and indeed none are
   CHECK(result.out.find("category\tdigest") == std::string::npos);
}

TEST_CASE("summary: JSON carries the same numbers and admits the omission")
{
   const Scratch scratch { "summary-json" };
   write_known_tree(scratch);

   const auto result = run_dupes(scratch, "--summary --json .");
   CHECK(result.status == 0);
   CHECK(result.out.find("\"files_listed\": false") != std::string::npos);
   CHECK(result.out.find("\"occupied_bytes\": 7000") != std::string::npos);
   CHECK(result.out.find("\"reclaimable_bytes\": 4500") != std::string::npos);
}

TEST_CASE("summary: fdf-diff counts each side, and lists nothing either")
{
   const Scratch first { "summary-diff-a" };
   const Scratch second { "summary-diff-b" };
   first.write("shared.bin", 32, 's');
   second.write("shared.bin", 32, 's');
   first.write("onlyA.bin", 32, 'a');
   second.write("onlyB.bin", 32, 'b');

   const auto tool = fdf::testing::tool_path("FDF_DIFF_BIN", "build/fdf-diff");
   const std::string arguments =
      fdf::testing::shell_quote(first.root().string()) + " " +
      fdf::testing::shell_quote(second.root().string());
   const auto with_flag =
      fdf::testing::run_tool(tool,
                             first.root(),
                             "--summary " + arguments,
                             fdf::testing::captures_for(first));
   CHECK(with_flag.status == 0);
   CHECK(with_flag.out.find("files=4 both=2 only_first=1 only_second=1") !=
         std::string::npos);
   CHECK(with_flag.out.find("no files are listed in this mode") !=
         std::string::npos);

   const auto plain = fdf::testing::run_tool(
      tool, first.root(), arguments, fdf::testing::captures_for(first));
   CHECK(plain.out.find("files=4") ==
         std::string::npos); // the flag is what produces the summary
}

TEST_CASE("fdf-diff refuses the sort order that does not exist for it")
{
   const Scratch first { "summary-diff-sort-a" };
   const Scratch second { "summary-diff-sort-b" };
   first.write("a.bin", 16, 'a');
   second.write("b.bin", 16, 'b');

   const auto tool = fdf::testing::tool_path("FDF_DIFF_BIN", "build/fdf-diff");
   const std::string arguments =
      fdf::testing::shell_quote(first.root().string()) + " " +
      fdf::testing::shell_quote(second.root().string());
   const auto result =
      fdf::testing::run_tool(tool,
                             first.root(),
                             "--sort=groupsize " + arguments,
                             fdf::testing::captures_for(first));

   // Accepting the flag and ignoring it would be the quiet kind of wrong: a
   // user would sort and see no change, with nothing to say why.
   CHECK(result.status == 1);
   CHECK(result.err.find("does not apply") != std::string::npos);
   CHECK(result.err.find("filesize") != std::string::npos);
}
