// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file funnel_test.cpp
 * @brief Tests for the §5 funnel: the order of its stages is the behaviour
 * being pinned here.
 */
#include <fdf/funnel.hpp>
#include <fdf/scan.hpp>

#include "scratch.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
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
   /// Run the funnel over the scratch tree's regular files, as a tool would.
   /// The owning pipeline, not the stage's report: a report borrows `const
   /// Entry*` from the walk, so handing one back alone leaves the caller
   /// pointing at freed memory. `Scan` owns the walk, the funnel and the
   /// classification together; the stage is read out of it by reference.
   fdf::Scan scan_for(const fdf::testing::Scratch& scratch,
                      const fdf::FunnelOptions& options = {})
   {
      fdf::ScanOptions scan_options {};
      scan_options.funnel = options;
      return fdf::scan({ scratch.root() }, scan_options);
   }

   std::size_t member_count(const fdf::FunnelReport& report,
                            std::size_t which = 0)
   {
      return which < report.candidates.size() ?
                report.candidates[which].members.size() :
                0;
   }
} // namespace

TEST_CASE("two files of equal size and content are candidates")
{
   const fdf::testing::Scratch scratch { "funnel-identical" };
   scratch.write_bytes("a.txt", std::string(128, 'a'));
   scratch.write_bytes("b.txt", std::string(128, 'a'));

   const auto scan_report = scan_for(scratch);
   const auto& report = scan_report.funnelled();
   REQUIRE(report.candidates.size() == 1);
   CHECK(member_count(report) == 2);
   CHECK(report.candidates[0].size == 128);
}

TEST_CASE("equal size but different content is pruned by the head probe")
{
   const fdf::testing::Scratch scratch { "funnel-differ" };
   scratch.write_bytes("one.bin", std::string(4096, 'a'));
   scratch.write_bytes("two.bin", std::string(4096, 'b'));

   const auto scan_report = scan_for(scratch);
   const auto& report = scan_report.funnelled();
   CHECK(report.after_size == 2); // both survived the size stage
   CHECK(
      report.candidates.empty()); // their heads differ, so neither is a suspect
   CHECK(report.after_head == 0);
}

TEST_CASE("different sizes are never candidates together, at no cost in I/O")
{
   const fdf::testing::Scratch scratch { "funnel-sizes" };
   scratch.write_bytes("small.txt", std::string(10, 'a'));
   scratch.write_bytes("large.txt", std::string(1000, 'b'));

   const auto scan_report = scan_for(scratch);
   const auto& report = scan_report.funnelled();
   CHECK(report.size_classes == 2);
   CHECK(report.after_size == 0);
   CHECK(report.candidates.empty());
}

TEST_CASE("a file with no partner is pruned before anything is read")
{
   const fdf::testing::Scratch scratch { "funnel-singleton" };
   scratch.write("lonely.txt", 64);
   scratch.write("lonely2.txt", 65);

   const auto scan_report = scan_for(scratch);
   const auto& report = scan_report.funnelled();
   CHECK(report.entries_in == 2);
   CHECK(report.after_size == 0);
   CHECK(report.unreadable == 0);
}

TEST_CASE(
   "the probe cannot settle a shared prefix, and says so by passing it on")
{
   const fdf::testing::Scratch scratch { "funnel-prefix" };
   const std::string prefix(1024, 'p');
   scratch.write_bytes("first.bin", prefix + std::string(4096, 'a'));
   scratch.write_bytes("second.bin", prefix + std::string(4096, 'b'));

   fdf::FunnelOptions options {};
   options.head_bytes = 1024; // exactly the shared part
   const auto scan_report = scan_for(scratch, options);
   const auto& report = scan_report.funnelled();

   // Inside the window the two are indistinguishable, so both survive as
   // candidates. Deciding them is the full digest's job (§5) — which is why
   // this test exists and why the funnel stops short of it.
   REQUIRE(report.candidates.size() == 1);
   CHECK(member_count(report) == 2);
   CHECK(report.candidates[0].size == 5120);
}

TEST_CASE("empty files are candidates like any other")
{
   const fdf::testing::Scratch scratch { "funnel-empty" };
   scratch.write("e1.txt", 0);
   scratch.write("e2.txt", 0);

   const auto scan_report = scan_for(scratch);
   const auto& report = scan_report.funnelled();
   REQUIRE(report.candidates.size() == 1);
   CHECK(member_count(report) == 2);
   CHECK(report.candidates[0].size == 0);
}

TEST_CASE("a symlink is never a candidate")
{
   const fdf::testing::Scratch scratch { "funnel-symlink" };
   scratch.write_bytes("target.txt", std::string(64, 't'));
   scratch.write_bytes("twin.txt", std::string(64, 't'));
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

   const auto scan_report = scan_for(scratch);
   const auto& report = scan_report.funnelled();
   CHECK(report.entries_in == 2); // the link is not counted as an input
   REQUIRE(report.candidates.size() == 1);
   CHECK(member_count(report) == 2);
}

TEST_CASE("two runs over an unchanged tree produce identical candidates")
{
   const fdf::testing::Scratch scratch { "funnel-determinism" };
   scratch.write_bytes("a.txt", std::string(256, 'a'));
   scratch.write_bytes("b.txt", std::string(256, 'a'));
   scratch.write_bytes("c.txt", std::string(256, 'b'));

   const auto scan_first = scan_for(scratch);
   const auto& first = scan_first.funnelled();
   const auto scan_second = scan_for(scratch);
   const auto& second = scan_second.funnelled();

   REQUIRE(first.candidates.size() == second.candidates.size());
   CHECK(first.after_head == second.after_head);
   if (!first.candidates.empty())
   {
      CHECK(first.candidates[0].size == second.candidates[0].size);
      CHECK(first.candidates[0].head == second.candidates[0].head);
      CHECK(first.candidates[0].members.size() ==
            second.candidates[0].members.size());
   }
}

#ifdef FDF_TESTS_HAVE_POSIX_PERMISSIONS
TEST_CASE("an unreadable file is counted, not fatal")
{
   if (geteuid() == 0)
   {
      SKIP("root reads anything, so the file would stay readable");
   }
   const fdf::testing::Scratch scratch { "funnel-denied" };
   scratch.write_bytes("a.txt", std::string(128, 'a'));
   scratch.write_bytes("b.txt", std::string(128, 'a'));
   scratch.write_bytes("denied.txt", std::string(128, 'c'));
   chmod((scratch.root() / "denied.txt").c_str(), 0);

   const auto scan_report = scan_for(scratch);
   const auto& report = scan_report.funnelled();
   chmod((scratch.root() / "denied.txt").c_str(), 0644);

   CHECK(report.unreadable == 1);
   // Owner ruling, 2026-12-24: counted AND listed.
   REQUIRE(report.unreadables.size() == 1);
   CHECK(report.unreadables[0].path == scratch.root() / "denied.txt");
   CHECK(report.candidates.size() == 1); // the two readable ones still stand
}
#endif

TEST_CASE(
   "the funnel reports what the probe cost, and charges only for what it read")
{
   const fdf::testing::Scratch scratch { "funnel-cost" };
   scratch.write_bytes("a.bin", std::string(100, 'a'));
   scratch.write_bytes("b.bin", std::string(100, 'a'));
   scratch.write_bytes("lonely.bin",
                       std::string(101, 'b')); // unique size: pruned unread

   fdf::FunnelOptions options {};
   options.head_bytes = 100;
   const auto scan_report = scan_for(scratch, options);
   const auto& report = scan_report.funnelled();

   // Two files share a size class and are both probed; the third never is,
   // because §5 prunes it before reading anything. This count is the evidence
   // the order is worth its keep, and the number to compare against a different
   // window over the same tree.
   CHECK(report.entries_in == 3);
   CHECK(report.after_size == 2);
   CHECK(report.bytes_read == 200);
}
