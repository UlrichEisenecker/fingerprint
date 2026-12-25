// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file identity_test.cpp
 * @brief Tests for the identity capability module — spec §3's "degrade to
 * unknown, never guess".
 */
#include <fdf/identity.hpp>

#include "scratch.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>

// The module degrades to unknown where it cannot read an identity (spec
// §3), and that includes MinGW-w64, which ships no lstat (finding F8 in
// docs/CPP23-COMPATIBILITY.md, measured 2026-12-17). The cases below that
// need a known identity probe for it and skip where the platform cannot
// provide one — an environment fact, not a regression (TESTING.md).
TEST_CASE("the identity of a file that exists is known and usable")
{
   const fdf::testing::Scratch scratch { "identity-known" };
   scratch.write("a.txt", 5);

   const auto identity = fdf::identity_of(scratch.root() / "a.txt");
   if (!identity.known)
   {
      SKIP("this platform exposes no file identity (no lstat)");
   }
   CHECK(identity.inode != 0);
}

TEST_CASE("a path that does not exist yields unknown, never a guess")
{
   const fdf::testing::Scratch scratch { "identity-missing" };

   const auto identity = fdf::identity_of(scratch.root() / "nowhere.txt");
   CHECK_FALSE(identity.known);
   // The fields stay at zero precisely so that no caller can mistake them for
   // an identity.
   CHECK(identity.inode == 0);
   CHECK(identity.device == 0);
}

TEST_CASE("two hard links share one identity, and two files do not")
{
   const fdf::testing::Scratch scratch { "identity-links" };
   scratch.write("original.txt", 5);
   scratch.write("separate.txt", 5);

   std::error_code ec;
   std::filesystem::create_hard_link(
      scratch.root() / "original.txt", scratch.root() / "hardlink.txt", ec);
   REQUIRE_FALSE(ec);

   const auto original = fdf::identity_of(scratch.root() / "original.txt");
   const auto link = fdf::identity_of(scratch.root() / "hardlink.txt");
   const auto separate = fdf::identity_of(scratch.root() / "separate.txt");

   if (!original.known || !link.known)
   {
      SKIP("this platform exposes no file identity (no lstat)");
   }
   REQUIRE(original.known);
   REQUIRE(link.known);
   CHECK(link.device == original.device);
   CHECK(link.inode == original.inode);
   CHECK(separate.inode != original.inode);
}

TEST_CASE("a symlink reports its own identity, not its target's")
{
   const fdf::testing::Scratch scratch { "identity-symlink" };
   scratch.write("target.txt", 5);
   // Symlink creation needs a privilege this process may not have (Windows:
   // developer mode or admin); where the platform refuses, the case skips —
   // the same probe pattern as the hard-link cases in classify_test.cpp.
   std::error_code ec;
   std::filesystem::create_symlink(
      scratch.root() / "target.txt", scratch.root() / "link.txt", ec);
   if (ec)
   {
      SKIP("this platform refuses to create symlinks for this process");
   }

   const auto target = fdf::identity_of(scratch.root() / "target.txt");
   const auto link = fdf::identity_of(scratch.root() / "link.txt");

   if (!target.known || !link.known)
   {
      SKIP("this platform exposes no file identity (no lstat)");
   }

   // Both known, both different: the module uses lstat, so a link is never
   // silently resolved into the file it points at (§10 relies on that
   // distinction).
   CHECK(target.known);
   CHECK(link.known);
   CHECK(link.inode != target.inode);
}

TEST_CASE("hard-link support is not guessed for a root that is not there")
{
   const fdf::testing::Scratch scratch { "support-missing" };

   CHECK(fdf::hard_link_support(scratch.root() / "nowhere") ==
         fdf::HardLinkSupport::Unknown);
}

TEST_CASE("an ordinary local filesystem is never reported incapable")
{
   const fdf::testing::Scratch scratch { "support-local" };

   // Which value exactly depends on the host's filesystem — APFS here, possibly
   // an overlay on CI — so the portable contract is the one that matters: an
   // ordinary directory is not told it is broken. The name-to-answer mapping
   // itself is inspected, not unit-testable across platforms.
   const auto support = fdf::hard_link_support(scratch.root());
   CHECK(support != fdf::HardLinkSupport::Unsupported);
}
