// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by Ulrich Eisenecker.
/**
 * @file walk_test.cpp
 * @brief Tests for fdf::walk — the semantics of spec §10 and the determinism of §11.
 */
#include <fdf/walk.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>

// Availability is probed, not assumed from a platform macro. An earlier draft guarded this with
// `defined(__unix__)`, which Apple clang does **not** define on this machine — the test would have
// been skipped locally and run on the Linux CI image, so the two would silently disagree about
// whether this behaviour is covered. `__has_include` asks the toolchain the only question that matters.
#if __has_include(<sys/stat.h>) && __has_include(<unistd.h>)
#define FDF_TESTS_HAVE_POSIX_PERMISSIONS 1
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace
{
   /// Self-cleaning scratch tree. Kept under its own prefix so the `fp` suite's fixtures and these
   /// can never delete each other's directories.
   class Scratch
   {
   public:
      explicit Scratch(std::string name)
      {
         path_ = std::filesystem::temp_directory_path() / "fdf-walk-tests" / std::move(name);
         std::error_code ec;
         std::filesystem::remove_all(path_, ec);
         std::filesystem::create_directories(path_, ec);
      }
      ~Scratch()
      {
         std::error_code ec;
         std::filesystem::remove_all(path_, ec);
      }
      Scratch(const Scratch&) = delete;
      Scratch& operator=(const Scratch&) = delete;

      [[nodiscard]] const std::filesystem::path& root() const { return path_; }

      /// Create a file with the given number of bytes; content is irrelevant to the walker.
      void write(std::string relative, std::size_t bytes) const
      {
         const auto target = path_ / std::filesystem::path(relative);
         std::filesystem::create_directories(target.parent_path());
         std::ofstream out(target, std::ios::binary);
         out.write(std::string(bytes, 'x').data(), static_cast<std::streamsize>(bytes));
      }

      std::filesystem::path path_;
   };

   bool report_has(const fdf::WalkReport& report, std::string name)
   {
      return std::any_of(report.entries.begin(), report.entries.end(),
                         [&](const auto& e) { return e.path.filename() == name; });
   }

   std::size_t count_kind(const fdf::WalkReport& report, fdf::EntryKind kind)
   {
      std::size_t n = 0;
      for (const auto& entry : report.entries)
      {
         if (entry.kind == kind)
         {
            ++n;
         }
      }
      return n;
   }
} // namespace

TEST_CASE("the walker finds files at every depth and reports what kind they are")
{
   const Scratch scratch { "depths" };
   scratch.write("a.txt", 12);
   scratch.write("sub/b.txt", 3);
   scratch.write("sub/deep/c.txt", 0);

   const auto report = fdf::walk(scratch.root());
   REQUIRE(report.status == fdf::WalkStatus::Ok);

   // The root itself is reported as an entry, plus three directories and three files.
   CHECK(count_kind(report, fdf::EntryKind::Regular) == 3);
   CHECK(count_kind(report, fdf::EntryKind::Directory) == 3); // root, sub, sub/deep
   CHECK(report.visited_directories == 3);

   const bool deep_seen = std::any_of(report.entries.begin(), report.entries.end(),
                                      [](const auto& e) { return e.path.filename() == "c.txt"; });
   CHECK(deep_seen);
}

TEST_CASE("an empty file is discovered, with size zero")
{
   const Scratch scratch { "empty" };
   scratch.write("empty.txt", 0);

   const auto report = fdf::walk(scratch.root());
   const auto found = std::find_if(report.entries.begin(), report.entries.end(),
                                   [](const auto& e) { return e.path.filename() == "empty.txt"; });
   REQUIRE(found != report.entries.end());
   CHECK(found->size == 0);
   CHECK(found->kind == fdf::EntryKind::Regular);
}

TEST_CASE("recursion can be turned off, and only the top level is then reported")
{
   const Scratch scratch { "flat" };
   scratch.write("a.txt", 1);
   scratch.write("sub/b.txt", 1);

   fdf::WalkOptions options {};
   options.recursive = false;
   const auto report = fdf::walk(scratch.root(), options);

   CHECK(count_kind(report, fdf::EntryKind::Regular) == 1);
   CHECK(report.visited_directories == 1);
   CHECK(std::none_of(report.entries.begin(), report.entries.end(),
                      [](const auto& e) { return e.path.filename() == "b.txt"; }));
}

TEST_CASE("hidden entries are included by default and counted when they are excluded")
{
   const Scratch scratch { "hidden" };
   scratch.write("visible.txt", 1);
   scratch.write(".secret.txt", 1);
   scratch.write(".hidden_dir/inside.txt", 1);

   const auto included = fdf::walk(scratch.root());
   CHECK(report_has(included, ".secret.txt"));
   CHECK(report_has(included, "inside.txt"));
   CHECK(included.hidden_entries == 0);

   fdf::WalkOptions options {};
   options.include_hidden = false;
   const auto excluded = fdf::walk(scratch.root(), options);
   CHECK(excluded.hidden_entries > 0);
   CHECK(std::none_of(excluded.entries.begin(), excluded.entries.end(),
                      [](const auto& e) { return e.path.filename() == ".secret.txt"; }));
   CHECK(std::none_of(excluded.entries.begin(), excluded.entries.end(),
                      [](const auto& e) { return e.path.filename() == "inside.txt"; }));
}

TEST_CASE("a symlink is reported as a link, never followed")
{
   const Scratch scratch { "links" };
   scratch.write("target.txt", 7);
   std::filesystem::create_symlink(scratch.root() / "target.txt",
                                   scratch.root() / "link.txt");

   const auto report = fdf::walk(scratch.root());
   CHECK(count_kind(report, fdf::EntryKind::Symlink) == 1);
   CHECK(count_kind(report, fdf::EntryKind::Regular) == 1); // target.txt, counted once
}

TEST_CASE("a symlinked directory is an entry and never a door")
{
   const Scratch scratch { "loop" };
   scratch.write("inner/a.txt", 1);
   std::filesystem::create_directory(scratch.root() / "inner");
   std::filesystem::create_symlink(scratch.root(), scratch.root() / "inner" / "up");

   const auto report = fdf::walk(scratch.root());

   // Without the never-follow rule this walks forever; bounding the directory count proves it
   // terminated rather than merely failing to crash.
   CHECK(report.visited_directories == 2);
   CHECK(count_kind(report, fdf::EntryKind::Symlink) == 1);
}

TEST_CASE("a broken symlink is its own category")
{
   const Scratch scratch { "broken" };
   std::filesystem::create_symlink(scratch.root() / "nowhere.txt", scratch.root() / "dangling");

   const auto report = fdf::walk(scratch.root());
   CHECK(count_kind(report, fdf::EntryKind::BrokenSymlink) == 1);
   CHECK(count_kind(report, fdf::EntryKind::Symlink) == 0);
}

TEST_CASE("symlink reporting can only be suppressed explicitly")
{
   const Scratch scratch { "suppress" };
   scratch.write("target.txt", 1);
   std::filesystem::create_symlink(scratch.root() / "target.txt",
                                   scratch.root() / "link.txt");
   std::filesystem::create_symlink(scratch.root() / "nowhere", scratch.root() / "dangling");

   fdf::WalkOptions options {};
   options.suppress_symlink_report = true;
   const auto report = fdf::walk(scratch.root(), options);

   CHECK(count_kind(report, fdf::EntryKind::Symlink) == 0);
   CHECK(count_kind(report, fdf::EntryKind::BrokenSymlink) == 0);
}

#ifdef FDF_TESTS_HAVE_POSIX_PERMISSIONS
TEST_CASE("an unreadable directory is counted, not fatal")
{
   if (geteuid() == 0)
   {
      SKIP("root ignores permission bits, so the directory would stay readable");
   }
   const Scratch scratch { "denied" };
   scratch.write("visible.txt", 1);
   scratch.write("denied/inside.txt", 1);
   chmod((scratch.root() / "denied").c_str(), 0);

   const auto report = fdf::walk(scratch.root());
   chmod((scratch.root() / "denied").c_str(), 0755); // restore, or removal fails

   CHECK(report.status == fdf::WalkStatus::Ok);
   CHECK(report.unreadable_directories == 1);
   CHECK(report_has(report, "visible.txt"));
}
#endif

TEST_CASE("two walks of an unchanged tree produce identical output order")
{
   const Scratch scratch { "order" };
   scratch.write("z.txt", 1);
   scratch.write("a.txt", 1);
   scratch.write("sub/m.txt", 1);
   scratch.write("sub/b.txt", 1);

   const auto first = fdf::walk(scratch.root());
   const auto second = fdf::walk(scratch.root());

   REQUIRE(first.entries.size() == second.entries.size());
   CHECK(std::equal(first.entries.begin(), first.entries.end(), second.entries.begin(),
                    [](const auto& a, const auto& b) { return a.path == b.path; }));
}

TEST_CASE("a root that is missing or not a directory is reported, not thrown")
{
   const Scratch scratch { "badroot" };
   scratch.write("file.txt", 1);

   const auto missing = fdf::walk(scratch.root() / "nowhere");
   CHECK(missing.status == fdf::WalkStatus::RootMissing);

   const auto not_a_dir = fdf::walk(scratch.root() / "file.txt");
   CHECK(not_a_dir.status == fdf::WalkStatus::RootNotADirectory);
}
