// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file roots_test.cpp
 * @brief Tests for the two-root overlap check — the pair of roots the
 * two-root tools refuse before scanning (owner ruling, 2026-12-24).
 */
#include <fdf/roots.hpp>

#include "scratch.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <system_error>

namespace
{
   using fdf::testing::Scratch;
} // namespace

TEST_CASE("two unrelated directories are disjoint")
{
   const Scratch first { "roots-disjoint-a" };
   const Scratch second { "roots-disjoint-b" };

   CHECK(fdf::classify_root_overlap(first.root(), second.root()) ==
         fdf::RootOverlap::Disjoint);
}

TEST_CASE("a sibling whose name starts with the other's is NOT inside it")
{
   // The containment test is component-wise, never a string prefix: "…/a"
   // is a prefix of "…/ab" as text, and the check must not fall for it.
   const Scratch outer { "roots-sibling" };
   const auto root_a = outer.root() / "a";
   const auto root_ab = outer.root() / "ab";
   std::filesystem::create_directories(root_a);
   std::filesystem::create_directories(root_ab);

   CHECK(fdf::classify_root_overlap(root_a, root_ab) ==
         fdf::RootOverlap::Disjoint);
   CHECK(fdf::classify_root_overlap(root_ab, root_a) ==
         fdf::RootOverlap::Disjoint);
}

TEST_CASE("the same directory given twice is Identical")
{
   const Scratch scratch { "roots-identical" };

   CHECK(fdf::classify_root_overlap(scratch.root(), scratch.root()) ==
         fdf::RootOverlap::Identical);
}

TEST_CASE("dot segments do not hide that the roots are the same")
{
   const Scratch scratch { "roots-dots" };
   // The directory must exist: weakly_canonical() resolves what is there and
   // appends a missing tail verbatim, so "sub/.." only collapses once "sub"
   // does. Production is unaffected either way — a root that does not exist
   // never reaches the comparison; the walk's "does not exist" line does.
   std::filesystem::create_directories(scratch.root() / "sub");

   CHECK(fdf::classify_root_overlap(scratch.root(), scratch.root() / ".") ==
         fdf::RootOverlap::Identical);
   CHECK(fdf::classify_root_overlap(scratch.root() / "sub" / "..",
                                    scratch.root()) ==
         fdf::RootOverlap::Identical);
}

TEST_CASE("a subdirectory is detected in either order")
{
   const Scratch outer { "roots-nested" };
   const auto inner = outer.root() / "inner";
   std::filesystem::create_directories(inner);

   // The inner root is the SECOND argument here, so the second lies within
   // the first; swapping the arguments swaps the answer.
   CHECK(fdf::classify_root_overlap(outer.root(), inner) ==
         fdf::RootOverlap::SecondInsideFirst);
   CHECK(fdf::classify_root_overlap(inner, outer.root()) ==
         fdf::RootOverlap::FirstInsideSecond);
}

TEST_CASE("a relative spelling of the inner root is still inside")
{
   const Scratch outer { "roots-relative" };
   const auto inner = outer.root() / "inner";
   std::filesystem::create_directories(inner);

   // Same directory as the test above, reached through a relative path:
   // expansion must make the two spellings meet.
   const auto relative_inner =
      std::filesystem::relative(inner, std::filesystem::current_path());
   CHECK(fdf::classify_root_overlap(outer.root(), relative_inner) ==
         fdf::RootOverlap::SecondInsideFirst);
}

TEST_CASE("a symlinked root is seen through the link")
{
   const Scratch outer { "roots-symlink" };
   const auto link =
      outer.root().parent_path() / (outer.root().filename().string() + "-link");
   std::error_code ec {};
   std::filesystem::create_directory_symlink(outer.root(), link, ec);
   if (ec)
   {
      // Symlink creation needs a privilege this process may not have
      // (Windows without developer mode); skip rather than fail.
      return;
   }

   CHECK(fdf::classify_root_overlap(outer.root(), link) ==
         fdf::RootOverlap::Identical);
   std::filesystem::remove(link, ec);
}