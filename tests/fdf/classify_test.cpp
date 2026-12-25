// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file classify_test.cpp
 * @brief Tests for the categories §10 requires: duplicates, hard links, empty
 * files.
 */
#include <fdf/classify.hpp>
#include <fdf/scan.hpp>

#include "scratch.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>
#include <vector>

// MinGW-w64 ships both headers, and its chmod exists but cannot revoke read
// access the way a POSIX mode bit does — the same header-probe trap as the
// lstat exception in src/core/identity.cpp, so _WIN32 is excluded here too.
#if !defined(_WIN32) && __has_include(<sys/stat.h>) && __has_include(<unistd.h>)
#define FDF_TESTS_HAVE_POSIX_PERMISSIONS 1
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace
{
   /// The whole pipeline a tool would run: walk, funnel, classify.
   /// The owning pipeline, not the stage's report: a ClassifyReport borrows
   /// `const Entry*` from the walk, so handing one back alone leaves the caller
   /// pointing at freed memory. `Scan` owns the walk, the funnel and the
   /// classification together; the stage is read out of it by reference.
   fdf::Scan scan_for(const fdf::testing::Scratch& scratch,
                      const fdf::ClassifyOptions& options = {})
   {
      fdf::ScanOptions scan_options {};
      scan_options.classify = options;
      return fdf::scan({ scratch.root() }, scan_options);
   }
} // namespace

TEST_CASE("identical files are confirmed duplicates")
{
   const fdf::testing::Scratch scratch { "classify-dup" };
   scratch.write_bytes("a.bin", std::string(512, 'a'));
   scratch.write_bytes("b.bin", std::string(512, 'a'));

   const auto scan_report = scan_for(scratch);
   const auto& report = scan_report.classified();
   REQUIRE(report.duplicates.size() == 1);
   CHECK(report.duplicates[0].members.size() == 2);
   CHECK(report.duplicates[0].distinct_files == 2);
   CHECK(report.duplicates[0].size == 512);
   CHECK(report.hashed == 2);
   CHECK(report.bytes_read == 1024);
}

TEST_CASE("files with no twin are not reported at all")
{
   const fdf::testing::Scratch scratch { "classify-lonely" };
   scratch.write_bytes("one.bin", std::string(512, 'a'));
   scratch.write_bytes("two.bin", std::string(512, 'b'));

   const auto walked = fdf::walk(scratch.root());
   const auto funnelled = fdf::funnel(walked.entries);
   const auto report = fdf::classify(funnelled.candidates);

   CHECK(report.duplicates.empty());
   CHECK(report.hard_link_groups.empty());
   // Nothing reaches the hash at all: the funnel discarded both files at the
   // head probe, because equal size and different content is settled without
   // reading them whole. That is the point of §5's order, and this assertion is
   // where the suite proves it.
   CHECK(report.candidates_in == 0);
   CHECK(report.hashed == 0);
}

TEST_CASE("empty files are counted instead of listed")
{
   const fdf::testing::Scratch scratch { "classify-empty" };
   scratch.write_bytes("e1.bin", std::string(0, 'a'));
   scratch.write_bytes("e2.bin", std::string(0, 'a'));
   scratch.write_bytes("e3.bin", std::string(0, 'a'));
   scratch.write_bytes("real.bin", std::string(64, 'a'));
   scratch.write_bytes("real2.bin", std::string(64, 'a'));

   const auto scan_report = scan_for(scratch);
   const auto& report = scan_report.classified();
   CHECK(report.empty_files == 3);
   REQUIRE(report.duplicates.size() == 1);
   CHECK(report.hashed == 2); // the empty ones were never hashed
   CHECK(report.bytes_read == 128);
}

TEST_CASE("a hard link is its own category where identity is meaningful")
{
   const fdf::testing::Scratch scratch { "classify-hardlink" };
   scratch.write_bytes("original.bin", std::string(256, 'h'));
   std::error_code ec;
   std::filesystem::create_hard_link(
      scratch.root() / "original.bin", scratch.root() / "alias.bin", ec);
   REQUIRE_FALSE(ec);

   const auto first = fdf::identity_of(scratch.root() / "original.bin");
   const auto second = fdf::identity_of(scratch.root() / "alias.bin");
   if (!first.known || !second.known || first.inode != second.inode)
   {
      SKIP("this filesystem does not expose an identity that distinguishes "
           "files");
   }

   fdf::ClassifyOptions options {};
   options.hard_link_support = fdf::HardLinkSupport::Supported;
   const auto scan_report = scan_for(scratch, options);
   const auto& report = scan_report.classified();

   // One file, two names: nothing to reclaim, and reporting it as a duplicate
   // would be a false claim.
   CHECK(report.duplicates.empty());
   REQUIRE(report.hard_link_groups.size() == 1);
   CHECK(report.hard_link_groups[0].members.size() == 2);
   CHECK(report.hard_link_groups[0].distinct_files == 1);
   CHECK(report.hard_link_groups[0].hard_links_only);
}

TEST_CASE("without usable identity, names of one file are counted as distinct")
{
   const fdf::testing::Scratch scratch { "classify-unknown" };
   scratch.write_bytes("original.bin", std::string(256, 'u'));
   std::error_code ec;
   std::filesystem::create_hard_link(
      scratch.root() / "original.bin", scratch.root() / "alias.bin", ec);
   REQUIRE_FALSE(ec);

   // The default says nothing about the filesystem, so two names look like two
   // files. That is the honest failure direction for an audit tool: it may
   // over-report and let the owner look, never under-report and let them delete
   // something.
   const auto scan_report = scan_for(scratch);
   const auto& report = scan_report.classified();
   REQUIRE(report.duplicates.size() == 1);
   CHECK(report.duplicates[0].members.size() == 2);
   CHECK(report.duplicates[0].distinct_files == 2);
}

TEST_CASE("a hard link beside a real copy is a duplicate of two distinct files")
{
   const fdf::testing::Scratch scratch { "classify-mixed" };
   scratch.write_bytes("original.bin", std::string(128, 'm'));
   scratch.write_bytes("copy.bin", std::string(128, 'm'));
   std::error_code ec;
   std::filesystem::create_hard_link(
      scratch.root() / "original.bin", scratch.root() / "alias.bin", ec);
   REQUIRE_FALSE(ec);

   const auto first = fdf::identity_of(scratch.root() / "original.bin");
   const auto second = fdf::identity_of(scratch.root() / "alias.bin");
   if (!first.known || !second.known || first.inode != second.inode)
   {
      SKIP("this filesystem does not expose an identity that distinguishes "
           "files");
   }

   fdf::ClassifyOptions options {};
   options.hard_link_support = fdf::HardLinkSupport::Supported;
   const auto scan_report = scan_for(scratch, options);
   const auto& report = scan_report.classified();

   // Two distinct files (the copy and the original) plus a third name for one
   // of them: a real duplicate, whose distinct-file count is what an owner
   // needs to decide what to delete.
   REQUIRE(report.duplicates.size() == 1);
   CHECK(report.duplicates[0].members.size() == 3);
   CHECK(report.duplicates[0].distinct_files == 2);
   CHECK_FALSE(report.duplicates[0].hard_links_only);
}

TEST_CASE("the same tree classifies identically twice")
{
   const fdf::testing::Scratch scratch { "classify-order" };
   scratch.write_bytes("a.bin", std::string(64, 'a'));
   scratch.write_bytes("b.bin", std::string(64, 'a'));
   scratch.write_bytes("c.bin", std::string(64, 'c'));
   scratch.write_bytes("d.bin", std::string(64, 'c'));

   const auto scan_first = scan_for(scratch);
   const auto& first = scan_first.classified();
   const auto scan_second = scan_for(scratch);
   const auto& second = scan_second.classified();

   REQUIRE(first.duplicates.size() == second.duplicates.size());
   CHECK(first.hashed == second.hashed);
   CHECK(first.empty_files == second.empty_files);
   for (std::size_t i = 0; i < first.duplicates.size(); ++i)
   {
      CHECK(first.duplicates[i].digest == second.duplicates[i].digest);
      CHECK(first.duplicates[i].members.size() ==
            second.duplicates[i].members.size());
   }
}

#ifdef FDF_TESTS_HAVE_POSIX_PERMISSIONS
TEST_CASE("a file that cannot be read is counted, not fatal")
{
   if (geteuid() == 0)
   {
      SKIP("root reads anything, so the file would stay readable");
   }
   const fdf::testing::Scratch scratch { "classify-denied" };
   scratch.write_bytes("a.bin", std::string(32, 'a'));
   scratch.write_bytes("b.bin", std::string(32, 'a'));
   scratch.write_bytes("denied.bin", std::string(32, 'c'));
   chmod((scratch.root() / "denied.bin").c_str(), 0);

   const auto walked = fdf::walk(scratch.root());
   const auto funnelled = fdf::funnel(walked.entries);
   const auto report = fdf::classify(funnelled.candidates);
   chmod((scratch.root() / "denied.bin").c_str(), 0644);

   // The unreadable file never survives the funnel — it is counted there and
   // dropped before hashing, which is the cheapest place to lose it. The
   // readable pair still stands, and the run continues.
   CHECK(funnelled.unreadable == 1);
   CHECK(report.unreadable == 0);
   CHECK(report.duplicates.size() == 1);
}

TEST_CASE(
   "a file that becomes unreadable before hashing is counted by the classifier")
{
   // Reachable in a real run when a file changes between the two stages — the
   // tree is only assumed quiescent (§5), not guaranteed. Feeding the
   // classifier a candidate it cannot read exercises that path directly, which
   // the pipeline above cannot arrange on its own.
   const fdf::testing::Scratch scratch { "classify-race" };
   scratch.write_bytes("gone.bin", std::string(32, 'a'));

   fdf::Entry entry {};
   entry.path = scratch.root() / "gone.bin";
   entry.kind = fdf::EntryKind::Regular;
   entry.size = 32;

   fdf::CandidateClass candidate {};
   candidate.size = 32;
   candidate.members.push_back(&entry);

#if defined(FDF_TESTS_HAVE_POSIX_PERMISSIONS)
   if (geteuid() != 0)
   {
      chmod(entry.path.c_str(), 0);
      const auto report = fdf::classify({ candidate });
      chmod(entry.path.c_str(), 0644);
      CHECK(report.unreadable == 1);
      CHECK(report.hashed == 0);
      CHECK(report.duplicates.empty());
   }
#else
   // Without a way to revoke read access the honest assertion is the trivial
   // one.
   CHECK(fdf::classify({ candidate }).hashed == 1);
#endif
}
#endif
