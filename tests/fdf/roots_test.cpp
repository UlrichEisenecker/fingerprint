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

TEST_CASE("the probe answers what the volume's case behaviour is (D30)")
{
   // The owner's read-only case-flip probe, exercised directly. The answer
   // is platform truth, not a constant: a case-insensitive volume resolves
   // the flipped name to the same file (Insensitive, settled by identity
   // numbers where the platform gives them, by size and head otherwise);
   // a case-sensitive one — Linux's ext4 in CI — cannot, and the probe must
   // say Sensitive. The first version of this test asserted Insensitive
   // outright and turned CI's Linux job red; the premise is now checked on
   // the volume itself, so the test pins the contract on every platform.
   const Scratch scratch { "roots-probe" };
   scratch.write_bytes("Probe.TXT", std::string(64, 'p'));

   std::string flipped_text { scratch.root().parent_path().string() + "/" +
                              scratch.root().filename().string() +
                              "/PROBE.TXT" };
   std::error_code ec {};
   const auto flipped_status = std::filesystem::status(flipped_text, ec);
   const bool flip_resolves =
      !ec && flipped_status.type() == std::filesystem::file_type::regular;

   const auto answer = fdf::probe_case_behaviour(scratch.root());
   CHECK(answer == (flip_resolves ? fdf::CaseBehaviour::Insensitive :
                                    fdf::CaseBehaviour::Sensitive));
}

TEST_CASE("the probe answers Unknown for a directory with nothing to probe")
{
   // No regular file means no case-flipped name to stat: Unknown, never a
   // guess — the tools turn Unknown into a warning, not a refusal.
   const Scratch scratch { "roots-probe-empty" };

   CHECK(fdf::probe_case_behaviour(scratch.root()) ==
         fdf::CaseBehaviour::Unknown);
}

TEST_CASE("compare_roots needs no probe when the exact verdict is not "
          "Disjoint")
{
   const Scratch first { "roots-compare-a" };
   const Scratch second { "roots-compare-b" };
   first.write_bytes("a.bin", std::string(8, 'a'));
   second.write("inner/x.bin", 8);

   const auto identical = fdf::compare_roots(first.root(), first.root());
   CHECK(identical.overlap == fdf::RootOverlap::Identical);
   CHECK(identical.casing == fdf::CaseBehaviour::NotNeeded);

   const auto nested = fdf::compare_roots(first.root(), first.root() / "inner");
   CHECK(nested.overlap == fdf::RootOverlap::SecondInsideFirst);
   CHECK(nested.casing == fdf::CaseBehaviour::NotNeeded);

   const auto disjoint = fdf::compare_roots(first.root(), second.root());
   CHECK(disjoint.overlap == fdf::RootOverlap::Disjoint);
   CHECK(disjoint.casing == fdf::CaseBehaviour::NotNeeded);
}

TEST_CASE("case-differing spellings of one directory are refused on any "
          "platform the flip resolves (D30)")
{
   // On macOS the expansion canonicalises the spelling and the exact test
   // fires; on a lexical-expansion platform the probe fires. Either way the
   // owner-visible answer is the same refusal. Skipped where the flipped
   // spelling does not resolve at all (a genuinely case-sensitive volume).
   const Scratch scratch { "roots-case-variant" };
   scratch.write_bytes("a.bin", std::string(8, 'a'));

   std::string flipped_text { scratch.root().parent_path().string() + "/" +
                              scratch.root().filename().string() };
   for (char& character : flipped_text)
   {
      if (character >= 'a' && character <= 'z')
      {
         character = static_cast<char>(character - 'a' + 'A');
      }
   }
   const std::filesystem::path flipped { flipped_text };
   std::error_code ec {};
   if (!std::filesystem::is_directory(flipped, ec) || ec)
   {
      return; // case-sensitive volume or no variant: nothing to pin here
   }

   const auto comparison = fdf::compare_roots(scratch.root(), flipped);
   CHECK(comparison.overlap == fdf::RootOverlap::Identical);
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