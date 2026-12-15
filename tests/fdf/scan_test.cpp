// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file scan_test.cpp
 * @brief Tests for the owning pipeline — including the two things it exists to
 * guarantee.
 */
#include <fdf/render.hpp>
#include <fdf/scan.hpp>

#include "scratch.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>

namespace
{
   void write_pair(const fdf::testing::Scratch& scratch,
                   const std::string& name,
                   char fill)
   {
      scratch.write_bytes(name + "-a.bin", std::string(64, fill));
      scratch.write_bytes(name + "-b.bin", std::string(64, fill));
   }
} // namespace

TEST_CASE("a scan agrees with the stages it wraps")
{
   const fdf::testing::Scratch scratch { "scan-equivalence" };
   write_pair(scratch, "dup", 'a');
   scratch.write_bytes("lonely.bin", std::string(64, 'b'));

   const auto scanned = fdf::scan({ scratch.root() });

   // The same pipeline, spelled out, with every stage kept alive as it must be.
   const auto walked = fdf::walk(scratch.root());
   const auto funnelled = fdf::funnel(walked.entries);
   const auto classified = fdf::classify(funnelled.candidates);

   CHECK(scanned.ok());
   CHECK(scanned.walked().entries.size() == walked.entries.size());
   CHECK(scanned.funnelled().candidates.size() == funnelled.candidates.size());
   REQUIRE(scanned.classified().duplicates.size() ==
           classified.duplicates.size());
   CHECK(scanned.classified().duplicates[0].digest ==
         classified.duplicates[0].digest);
}

TEST_CASE("two roots are pooled into one classification")
{
   const fdf::testing::Scratch first { "scan-two-roots-a" };
   const fdf::testing::Scratch second { "scan-two-roots-b" };
   // The same content in both roots: a duplicate only shows up if the two are
   // scanned together.
   first.write_bytes("shared.bin", std::string(128, 'x'));
   second.write_bytes("shared.bin", std::string(128, 'x'));

   const auto scanned = fdf::scan({ first.root(), second.root() });

   REQUIRE(scanned.classified().duplicates.size() == 1);
   CHECK(scanned.classified().duplicates[0].members.size() == 2);
   CHECK(scanned.walked().visited_directories == 2);
}

TEST_CASE("a root that is not there does not stop the others")
{
   const fdf::testing::Scratch scratch { "scan-bad-root" };
   write_pair(scratch, "dup", 'a');

   const auto scanned =
      fdf::scan({ scratch.root(), scratch.root() / "nowhere" });

   // The unusable root is recorded rather than thrown, and the good one is
   // still scanned — a tool that aborts on the first bad argument would report
   // nothing at all about the rest.
   CHECK_FALSE(scanned.ok());
   REQUIRE(scanned.classified().duplicates.size() == 1);
   CHECK(scanned.classified().duplicates[0].members.size() == 2);
}

TEST_CASE("the scan can be rendered, which is the whole point of owning it")
{
   const fdf::testing::Scratch scratch { "scan-render" };
   write_pair(scratch, "dup", 'a');

   const auto scanned = fdf::scan({ scratch.root() });
   const auto text = fdf::render(scanned.classified());

   CHECK(text.starts_with("# tool=fdf-dupes"));
   CHECK(text.find("duplicate\t") != std::string::npos);
   // A real path, not the garbage a borrowed report produced once.
   CHECK(text.find("dup-a.bin") != std::string::npos);
}

TEST_CASE("each entry remembers which root it came from")
{
   const fdf::testing::Scratch first { "scan-root-index-a" };
   const fdf::testing::Scratch second { "scan-root-index-b" };
   first.write_bytes("a.bin", std::string(8, 'a'));
   second.write_bytes("b.bin", std::string(8, 'b'));

   const auto scanned = fdf::scan({ first.root(), second.root() });

   // Without this, §2's two-root tools could not tell which side of a
   // comparison a file stands on.
   std::size_t from_first = 0;
   std::size_t from_second = 0;
   for (const auto& entry : scanned.walked().entries)
   {
      from_first += entry.root == 0 ? 1 : 0;
      from_second += entry.root == 1 ? 1 : 0;
   }
   CHECK(from_first > 0);
   CHECK(from_second > 0);
}

TEST_CASE("groups_spanning_roots keeps only classes touching both roots")
{
   const fdf::testing::Scratch first { "scan-spanning-a" };
   const fdf::testing::Scratch second { "scan-spanning-b" };
   first.write_bytes("shared.bin", std::string(64, 'x'));
   second.write_bytes("shared.bin", std::string(64, 'x'));
   // A duplicate confined to the first root: a real duplicate, but not what
   // fdf-shared reports.
   first.write_bytes("dupA1.bin", std::string(64, 'y'));
   first.write_bytes("dupA2.bin", std::string(64, 'y'));

   const auto scanned = fdf::scan({ first.root(), second.root() });
   const auto& all = scanned.classified();
   const auto spanning = fdf::groups_spanning_roots(all);

   REQUIRE(all.duplicates.size() == 2); // the tool sees both classes...
   REQUIRE(spanning.size() == 1); // ...and reports only the one that crosses
   CHECK(spanning[0].members.size() == 2);
   CHECK(spanning[0].members[0]->root != spanning[0].members[1]->root);
}
