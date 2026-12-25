// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file test_output_destination.cpp
 * @brief Integration tests for destination naming: the `.sha256` suffix rule
 * and the refusal to replace an existing file without `-f`.
 *
 * Before this behaviour existed, `fp -o some_existing_file input.txt` exited 0
 * and left 32 raw bytes where a user's file had been — measured, not
 * hypothetical. These cases pin the opposite contract: nothing that already
 * exists is replaced unless asked for twice (once by name, once by flag).
 */
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <filesystem>
#include <string>

#include "test_support.hpp"

namespace
{

   using fingerprint::testing::copy_program;
   using fingerprint::testing::read_whole_file;
   using fingerprint::testing::run_in;
   using fingerprint::testing::RunResult;
   using fingerprint::testing::TempDir;
   using fingerprint::testing::write_text_file;

} // namespace

TEST_CASE("a bare -o name gains the .sha256 suffix")
{
   const TempDir scratch("suffix-appended");
   copy_program(scratch, "fpSuffix");
   write_text_file(scratch.file("in.txt"), "hello fingerprint\n");

   const RunResult result { run_in(scratch.path(),
                                   "./fpSuffix -hex -o digest in.txt") };

   INFO("stderr: " << result.error);
   CHECK(result.status == 0);
   CHECK(std::filesystem::exists(scratch.file("digest.sha256")));
   CHECK_FALSE(std::filesystem::exists(scratch.file("digest")));
}

TEST_CASE("an -o name that already ends in .sha256 is not doubled")
{
   const TempDir scratch("suffix-idempotent");
   copy_program(scratch, "fpFull");
   write_text_file(scratch.file("in.txt"), "hello fingerprint\n");

   // Both spellings must land on the same destination — that is what lets `-o
   // xyz` and `-o xyz.sha256` be interchangeable.
   const RunResult first { run_in(scratch.path(),
                                  "./fpFull -hex -o digest in.txt") };
   CHECK(first.status == 0);

   const RunResult second { run_in(
      scratch.path(), "./fpFull -hex -f -o digest.sha256 in.txt") };
   INFO("stderr: " << second.error);
   CHECK(second.status == 0);
   CHECK(std::filesystem::exists(scratch.file("digest.sha256")));
   CHECK_FALSE(std::filesystem::exists(scratch.file("digest.sha256.sha256")));
}

TEST_CASE("a suffix spelled in other case is recognised, with a note")
{
   // D21 / matrix T052: the "already suffixed?" comparison is
   // case-insensitive, the chosen name is written as-is, and the stderr
   // note keeps the recognition from being silent.
   const TempDir scratch("suffix-case");
   copy_program(scratch, "fpCase");
   write_text_file(scratch.file("in.txt"), "hello fingerprint\n");

   const RunResult result { run_in(scratch.path(),
                                   "./fpCase -hex -o digest.SHA256 in.txt") };

   INFO("stderr: " << result.error);
   CHECK(result.status == 0);
   CHECK(std::filesystem::exists(scratch.file("digest.SHA256")));
   CHECK_FALSE(std::filesystem::exists(scratch.file("digest.SHA256.sha256")));
   CHECK_THAT(result.error,
              Catch::Matchers::ContainsSubstring("treating '.SHA256'"));
}

TEST_CASE("a bare .sha256 output name is refused, not doubled")
{
   // D22 / matrix T053: the result would be the hidden file
   // ".sha256.sha256"; an error beats a hidden pile-on (owner's wording).
   const TempDir scratch("suffix-hidden");
   copy_program(scratch, "fpHidden");
   write_text_file(scratch.file("in.txt"), "hello fingerprint\n");

   const RunResult result { run_in(scratch.path(),
                                   "./fpHidden -hex -o .sha256 in.txt") };

   INFO("stderr: " << result.error);
   // run_in yields the raw std::system() status by design (test_support.hpp),
   // so the check is "refused", not "refused with code 1"; the matrix suite
   // pins the exact code separately.
   CHECK(result.status != 0);
   CHECK_THAT(result.error, Catch::Matchers::ContainsSubstring("hidden file"));
   CHECK_FALSE(std::filesystem::exists(scratch.file(".sha256.sha256")));
}

TEST_CASE("an -o path ending in a separator is refused")
{
   // D22 / matrix T054: same reasoning as the bare-suffix case — the digest
   // would land in a hidden file inside the directory.
   const TempDir scratch("suffix-separator");
   copy_program(scratch, "fpSep");
   write_text_file(scratch.file("in.txt"), "hello fingerprint\n");
   std::filesystem::create_directory(scratch.path() / "sub");

   const RunResult result { run_in(scratch.path(),
                                   "./fpSep -hex -o sub/ in.txt") };

   INFO("stderr: " << result.error);
   CHECK(result.status != 0);
   CHECK_THAT(result.error, Catch::Matchers::ContainsSubstring("separator"));
   CHECK_FALSE(std::filesystem::exists(scratch.path() / "sub" / ".sha256"));
}

TEST_CASE("an existing destination file is refused and left untouched")
{
   const TempDir scratch("clobber-refused");
   copy_program(scratch, "fpClobber");
   write_text_file(scratch.file("in.txt"), "hello fingerprint\n");
   // The name the resolved destination will actually have.
   write_text_file(scratch.file("notes.sha256"), "a file worth keeping\n");

   const RunResult result { run_in(scratch.path(),
                                   "./fpClobber -hex -o notes in.txt") };

   INFO("stderr: " << result.error);
   CHECK(result.status != 0);
   CHECK_THAT(result.error,
              Catch::Matchers::ContainsSubstring("refusing to overwrite"));
   CHECK(read_whole_file(scratch.file("notes.sha256")) ==
         "a file worth keeping\n");
}

TEST_CASE("-f replaces an existing destination file")
{
   const TempDir scratch("clobber-forced");
   copy_program(scratch, "fpForce");
   write_text_file(scratch.file("in.txt"), "hello fingerprint\n");
   write_text_file(scratch.file("notes.sha256"), "stale content\n");

   const RunResult result { run_in(scratch.path(),
                                   "./fpForce -hex -f -o notes in.txt") };

   INFO("stderr: " << result.error);
   CHECK(result.status == 0);
   // 64 hex characters plus the trailing newline, not the old content.
   CHECK(read_whole_file(scratch.file("notes.sha256")).size() == 65U);
}

TEST_CASE(
   "a dangling symlink at the destination is treated as an existing file")
{
   const TempDir scratch("clobber-dangling-symlink");
   copy_program(scratch, "fpLink");
   write_text_file(scratch.file("in.txt"), "hello fingerprint\n");

   // Creating a symlink needs a privilege this process may not have
   // (Windows: developer mode or admin, measured 2026-12-19); where the
   // platform refuses, the case skips instead of failing — the same probe
   // pattern as the hard-link and symlink cases in the suite's tests.
   std::error_code ignored;
   std::filesystem::create_symlink(
      "nowhere", scratch.file("ghost.sha256"), ignored);
   if (ignored)
   {
      SKIP("this platform refuses to create symlinks for this process");
   }

   // Writing through it would create a file the user never named, so "nothing
   // here" must not be decided by following the link. Since D23 (matrix T075)
   // the message also names the destination as a symbolic link, so the check
   // pins that wording rather than the older "refusing to overwrite".
   const RunResult result { run_in(scratch.path(),
                                   "./fpLink -hex -o ghost in.txt") };

   INFO("stderr: " << result.error);
   CHECK(result.status != 0);
   CHECK_THAT(result.error,
              Catch::Matchers::ContainsSubstring("symbolic link"));
}

TEST_CASE("a missing output directory is named as such")
{
   // T055: the fixable cause gets its own message instead of the generic
   // write failure that would follow from opening the file.
   const TempDir scratch("missing-outdir");
   copy_program(scratch, "fpNoDir");
   write_text_file(scratch.file("in.txt"), "hello fingerprint\n");

   const RunResult result { run_in(scratch.path(),
                                   "./fpNoDir -hex -o nodir/out in.txt") };

   INFO("stderr: " << result.error);
   CHECK(result.status != 0);
   CHECK_THAT(result.error,
              Catch::Matchers::ContainsSubstring("does not exist"));
}

TEST_CASE("a directory as input is refused by name")
{
   // T114: without the pre-check the failure surfaces as a generic
   // unreadable-input error whose wording hides what the input was.
   const TempDir scratch("dir-as-input");
   copy_program(scratch, "fpDirIn");
   std::filesystem::create_directory(scratch.file("subdir"));

   const RunResult result { run_in(scratch.path(), "./fpDirIn subdir") };

   INFO("stderr: " << result.error);
   CHECK(result.status != 0);
   CHECK_THAT(result.error,
              Catch::Matchers::ContainsSubstring("is a directory"));
}

TEST_CASE("console output is unaffected by the suffix and overwrite rules")
{
   const TempDir scratch("suffix-console-untouched");
   copy_program(scratch, "fpConsole");
   write_text_file(scratch.file("in.txt"), "hello fingerprint\n");

   // No destination flag means no file is created, so neither the suffix rule
   // nor the overwrite guard can come into play — and the input must survive
   // untouched.
   const RunResult result { run_in(scratch.path(), "./fpConsole in.txt") };

   INFO("stderr: " << result.error);
   CHECK(result.status == 0);
   CHECK_FALSE(result.output.empty());
   CHECK(read_whole_file(scratch.file("in.txt")) == "hello fingerprint\n");
   CHECK_FALSE(std::filesystem::exists(scratch.file("in.txt.sha256")));
}
