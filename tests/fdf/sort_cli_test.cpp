// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file sort_cli_test.cpp
 * @brief Tests for `--sort`: two orders, chosen because they disagree.
 */
#include "cli_runner.hpp"
#include "scratch.hpp"

#include <catch2/catch_test_macros.hpp>

#include <string>

namespace
{
   using fdf::testing::Scratch;

   /// Four copies of a 1000-byte file (3000 bytes reclaimable) and two of a
   /// 1500-byte one (1500 reclaimable). The second group holds the *larger*
   /// files, so the two orders must differ — a fixture where they agreed would
   /// prove nothing.
   void write_two_groups(const Scratch& scratch)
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

   fdf::testing::RunResult run(const Scratch& scratch,
                               const std::string& arguments)
   {
      return fdf::testing::run_tool(
         fdf::testing::tool_path("FDF_DUPES_BIN", "build/fdf-dupes"),
         scratch.root(),
         arguments,
         fdf::testing::captures_for(scratch));
   }
} // namespace

TEST_CASE(
   "sort: groupsize ranks by what deleting would reclaim, not by file size")
{
   const Scratch scratch { "sort-groupsize" };
   write_two_groups(scratch);

   const auto result = run(scratch, "--sort=groupsize .");
   CHECK(result.status == 0);
   // 3000 reclaimable beats 1500, even though those files are the smaller ones.
   CHECK(result.out.find("a0.bin") < result.out.find("b0.bin"));
}

TEST_CASE(
   "sort: filesize ranks by file size, the opposite answer on the same tree")
{
   const Scratch scratch { "sort-filesize" };
   write_two_groups(scratch);

   const auto result = run(scratch, "--sort=filesize .");
   CHECK(result.status == 0);
   CHECK(result.out.find("b0.bin") < result.out.find("a0.bin"));
}

TEST_CASE("sort: a group's copies stay adjacent whatever the order")
{
   const Scratch scratch { "sort-adjacent" };
   write_two_groups(scratch);

   const auto result = run(scratch, "--sort=filesize .");
   // A sorted report that scattered one content's copies across the file would
   // be harder to act on than an unsorted one, so adjacency is a requirement
   // and not a side effect.
   const auto last_a = result.out.find("a3.bin");
   const auto first_b = result.out.find("b0.bin");
   const auto last_b = result.out.find("b1.bin");
   const auto first_a = result.out.find("a0.bin");
   CHECK(last_a != std::string::npos);
   CHECK(first_b != std::string::npos);
   CHECK(last_b != std::string::npos);
   CHECK(first_a != std::string::npos);
   CHECK(((last_a < first_b) || (last_b < first_a)));
}

TEST_CASE("sort: a value the tool does not have is refused")
{
   const Scratch scratch { "sort-bad" };
   write_two_groups(scratch);

   const auto result = run(scratch, "--sort=alphabetical .");
   CHECK(result.status == 1);
   CHECK(result.err.find("not one of groupsize, filesize") !=
         std::string::npos);
}

TEST_CASE("sort: the space-separated spelling works too")
{
   const Scratch scratch { "sort-space" };
   write_two_groups(scratch);

   const auto result = run(scratch, "--sort groupsize .");
   CHECK(result.status == 0);
   CHECK(result.out.find("a0.bin") < result.out.find("b0.bin"));
}
