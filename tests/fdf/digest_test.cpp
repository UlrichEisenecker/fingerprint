// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file digest_test.cpp
 * @brief Tests for the head-probe digest — spec §5's "never hash first" starts
 * here.
 */
#include <fdf/digest.hpp>

#include "scratch.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>

TEST_CASE("identical content produces an identical digest, and different "
          "content a different one")
{
   const fdf::testing::Scratch scratch { "digest-content" };
   scratch.write_bytes("a.txt", std::string(64, 'a'));
   scratch.write_bytes("b.txt", std::string(64, 'b'));
   scratch.write_bytes("c.txt", std::string(64, 'c'));
   // Overwrite b with a's bytes so the two really are identical; c stays
   // different, which is the half of the assertion that would pass even if the
   // digest were constant. overwrite_copy, not copy_file: MinGW-w64's
   // overwrite_existing reports "File exists" and copies nothing (see the
   // helper's comment in scratch.hpp).
   scratch.overwrite_copy("a.txt", "b.txt");

   const auto a = fdf::head_digest(scratch.root() / "a.txt", 4096);
   const auto b = fdf::head_digest(scratch.root() / "b.txt", 4096);
   const auto c = fdf::head_digest(scratch.root() / "c.txt", 4096);

   REQUIRE(a.has_value());
   REQUIRE(b.has_value());
   REQUIRE(c.has_value());
   CHECK(a->digest == b->digest);
   CHECK_FALSE(a->digest == c->digest);
}

TEST_CASE("the probe reads only what it was told to")
{
   const fdf::testing::Scratch scratch { "digest-prefix" };
   scratch.write("one.bin", 8192);
   scratch.write("two.bin", 8192);
   // overwrite_copy, not copy_file: MinGW-w64's overwrite_existing reports
   // "File exists" and copies nothing (see the helper's comment in
   // scratch.hpp).
   scratch.overwrite_copy("one.bin", "two.bin");

   // Truncate the second file's tail: identical heads, different files. This is
   // exactly the case the probe cannot settle, and why §5 continues with a full
   // digest instead of trusting it.
   std::filesystem::resize_file(scratch.root() / "two.bin", 4096);

   const auto head = fdf::head_digest(scratch.root() / "one.bin", 2048);
   const auto other = fdf::head_digest(scratch.root() / "two.bin", 2048);
   REQUIRE(head.has_value());
   REQUIRE(other.has_value());
   CHECK(head->digest == other->digest);
}

TEST_CASE("the reported cost is what was read, not what was asked for")
{
   const fdf::testing::Scratch scratch { "digest-cost" };
   scratch.write_bytes("short.bin", std::string(100, 'a'));
   scratch.write_bytes("long.bin", std::string(100, 'a'));

   // A window larger than the file costs the file, not the window. Were the
   // counter a restatement of the request, comparing two windows over one tree
   // would compare nothing — which is the only use this number has, so it has
   // to be the number of bytes that actually moved.
   const auto asked_for_more =
      fdf::head_digest(scratch.root() / "short.bin", 1 << 20);
   REQUIRE(asked_for_more.has_value());
   CHECK(asked_for_more->bytes_read == 100);

   const auto capped = fdf::head_digest(scratch.root() / "long.bin", 40);
   REQUIRE(capped.has_value());
   CHECK(capped->bytes_read == 40);

   const auto nothing = fdf::head_digest(scratch.root() / "long.bin", 0);
   REQUIRE(nothing.has_value());
   CHECK(nothing->bytes_read == 0);
}

TEST_CASE("reading more than the file holds is not an error")
{
   const fdf::testing::Scratch scratch { "digest-short" };
   scratch.write("small.txt", 16);

   const auto digest = fdf::head_digest(scratch.root() / "small.txt", 1 << 20);
   CHECK(digest.has_value());
}

TEST_CASE(
   "a file that cannot be read yields nothing rather than a wrong digest")
{
   const fdf::testing::Scratch scratch { "digest-missing" };

   CHECK_FALSE(
      fdf::head_digest(scratch.root() / "nowhere.txt", 4096).has_value());
}
