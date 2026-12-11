// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file test_main_guards.cpp
 * @brief Integration tests for the destination guards in `main`.
 *
 * These drive the real executable as a subprocess rather than calling into the
 * library, because both identity guards compare *resolved* paths and only mean
 * anything end to end. They are regression coverage for a bug that unit-level
 * checks could not have caught: comparing `std::filesystem::absolute()` results
 * left `./fp` unequal to `fp` (the `.` segment is never collapsed) and
 * `/var/...` unequal to `/private/var/...` on macOS, so the guard never fired
 * and a run could overwrite its own binary.
 *
 * Every case runs against a copy of the executable in a scratch directory — the
 * guards are precisely about destroying files, so they must never be tested on
 * the real build product or on user data.
 *
 * Note how the `.sha256` suffix rule shapes these tests: `-o fpSelf` now writes
 * `fpSelf.sha256`, which is a different file from the program. To exercise an
 * identity guard at all, the test names the file so that the **resolved**
 * destination — after suffixing — is the file in question. That is also what
 * makes the ordering meaningful: the guards must see the final name, not what
 * the user typed.
 */
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <filesystem>
#include <string>
#include <string_view>

#include "test_support.hpp"

namespace
{

   using fingerprint::testing::copy_program;
   using fingerprint::testing::read_whole_file;
   using fingerprint::testing::run_in;
   using fingerprint::testing::RunResult;
   using fingerprint::testing::shell_quote;
   using fingerprint::testing::TempDir;
   using fingerprint::testing::write_text_file;

} // namespace

/// How the test spells argv[0] while invoking the copied program.
enum class ProgramSpelling
{
   Relative, ///< invoked as `./fpSelf.sha256`
   Absolute  ///< invoked with its resolved absolute path
};

/**
 * @brief One case of the self-overwrite guard: destination names this program.
 *
 * The copy is named `fpSelf.sha256` and the flag `-o fpSelf`, because that is
 * the pair whose resolved destination is the executable itself (`-o fpSelf`
 * alone would land on a different file). argv[0] spelling varies, which is what
 * the guard has to see through — with identical spellings any comparison
 * reports equality, so a broken guard would still pass.
 *
 * The image's bytes are compared before and after: a run that prints a refusal
 * yet destroys the file anyway must fail here, not merely exit non-zero.
 */
void require_self_overwrite_refused(std::string_view name,
                                    ProgramSpelling spelling)
{
   const TempDir scratch(name);
   const std::filesystem::path copy { copy_program(scratch, "fpSelf.sha256") };
   write_text_file(scratch.file("in.txt"), "hello fingerprint\n");

   const std::string before { read_whole_file(copy) };
   REQUIRE(before.size() > 1024U); // a real image, not an empty stub

   const std::string program { spelling == ProgramSpelling::Relative ?
                                  "./fpSelf.sha256" :
                                  shell_quote(copy.string()) };
   const RunResult result { run_in(scratch.path(),
                                   program + " -o fpSelf in.txt") };

   INFO("stderr: " << result.error);
   CHECK(result.status != 0);
   CHECK_THAT(result.error,
              Catch::Matchers::ContainsSubstring("the executable itself"));
   CHECK(read_whole_file(copy) == before);
}

TEST_CASE("the program refuses to write its digest over itself")
{
   // "./fpSelf.sha256" and the resolved `-o fpSelf` → "fpSelf.sha256": one
   // file, two spellings. absolute() yields "<dir>/./fpSelf.sha256" against
   // "<dir>/fpSelf.sha256" and calls them different, which is exactly how the
   // original guard let a run overwrite its own binary.
   require_self_overwrite_refused("guard-self-relative",
                                  ProgramSpelling::Relative);
}

TEST_CASE("the self-overwrite guard also fires for an absolute argv[0]")
{
   require_self_overwrite_refused("guard-self-absolute",
                                  ProgramSpelling::Absolute);
}

TEST_CASE("the program refuses to overwrite its input however it is spelled")
{
   const TempDir scratch("guard-input-identity");
   copy_program(scratch, "fpIn");
   // Named so that `-o in` resolves to the input file itself.
   write_text_file(scratch.file("in.txt.sha256"), "hello fingerprint\n");
   std::filesystem::create_directory(scratch.file("nest"));

   // "nest/../in.txt.sha256" and "in.txt.sha256" name the same file; prefixing
   // the working directory without normalising leaves
   // "<dir>/nest/../in.txt.sha256" unequal to "<dir>/in.txt.sha256", so an
   // absolute-only comparison would let the digest replace its own input.
   const RunResult result { run_in(scratch.path(),
                                   "./fpIn -o nest/../in.txt in.txt.sha256") };

   INFO("stderr: " << result.error);
   CHECK(result.status != 0);
   CHECK_THAT(result.error,
              Catch::Matchers::ContainsSubstring("must be different"));
   CHECK(read_whole_file(scratch.file("in.txt.sha256")) ==
         "hello fingerprint\n");
}

TEST_CASE(
   "the suffix rule keeps a plain -o away from the input and the program")
{
   // Worth pinning down: with `-o` taking a bare name, the resolved destination
   // can never be an existing file that lacks the .sha256 extension — so the
   // two identity guards are not the only thing standing between a typo and
   // data loss.
   const TempDir scratch("guards-suffix-defaults-safe");
   copy_program(scratch, "fpSafe");
   write_text_file(scratch.file("in.txt"), "hello fingerprint\n");

   const RunResult result { run_in(scratch.path(),
                                   "./fpSafe -o in.txt in.txt") };

   INFO("stderr: " << result.error);
   CHECK(result.status == 0); // different file now, so this is a legitimate run
   CHECK(std::filesystem::exists(scratch.file("in.txt.sha256")));
   CHECK(read_whole_file(scratch.file("in.txt")) == "hello fingerprint\n");
}

TEST_CASE("legitimate console and file output are not blocked by the guards")
{
   const TempDir scratch("guards-allow-legit-runs");
   copy_program(scratch, "fpOk");
   write_text_file(scratch.file("in.txt"), "hello fingerprint\n");

   // Guards must not become a reason to refuse ordinary work: console output
   // still succeeds ...
   const RunResult console { run_in(scratch.path(), "./fpOk in.txt") };
   CHECK(console.status == 0);
   CHECK_FALSE(console.output.empty());
   INFO("console stderr: " << console.error);
   CHECK(console.error.empty());

   // ... and so does a destination file that is neither the input nor the
   // program.
   // `-hex` makes the payload comparable with the console form.
   const RunResult hex { run_in(scratch.path(),
                                "./fpOk -hex -o digest in.txt") };
   CHECK(hex.status == 0);
   INFO("stderr: " << hex.error);
   CHECK(read_whole_file(scratch.file("digest.sha256")) == console.output);

   // The default file form stays the raw 32 bytes, so the guards have not
   // quietly altered output routing either. A fresh name: reusing `digest`
   // would trip the overwrite guard rather than test anything about routing.
   const RunResult binary { run_in(scratch.path(), "./fpOk -b -o raw in.txt") };
   CHECK(binary.status == 0);
   INFO("stderr: " << binary.error);
   CHECK(read_whole_file(scratch.file("raw.sha256")).size() == 32U);
}
