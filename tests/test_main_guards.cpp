// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file test_main_guards.cpp
 * @brief Integration tests for the two destination guards in `main`.
 *
 * These drive the real executable as a subprocess rather than calling into the
 * library, because both guards compare *resolved* paths and only mean anything
 * end to end. They are regression coverage for a bug that unit-level checks
 * could not have caught: comparing `std::filesystem::absolute()` results left
 * `./fingerprint` unequal to `fingerprint` (the `.` segment is never collapsed)
 * and `/var/...` unequal to `/private/var/...` on macOS, so the guard never
 * fired and a run could overwrite its own binary.
 *
 * Every case runs against a copy of the executable in a scratch directory — the
 * guards are precisely about destroying files, so they must never be tested on
 * the real build product or on user data.
 */
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>

#include "test_support.hpp"

namespace
{

   using fingerprint::testing::read_whole_file;
   using fingerprint::testing::TempDir;
   using fingerprint::testing::write_text_file;

   /// The executable under test: `$FINGERPRINT_BIN` if set, else the build
   /// product. `make test` runs from the repository root, so the relative
   /// default resolves there.
   std::filesystem::path program_path()
   {
      const char* override = std::getenv("FINGERPRINT_BIN");
      if (override != nullptr && *override != '\0')
      {
         return std::filesystem::weakly_canonical(override);
      }
      return std::filesystem::weakly_canonical("build/fingerprint");
   }

   /// Quote one word for `/bin/sh`: single quotes need no escaping inside them,
   /// so an embedded quote closes the string and reopens as `'\''`.
   std::string shell_quote(std::string_view text)
   {
      std::string quoted = "'";
      for (const char character : text)
      {
         if (character == '\'')
         {
            quoted += R"(''')";
         }
         else
         {
            quoted += character;
         }
      }
      return quoted + "'";
   }

   /// Outcome of one subprocess run. `status` is the raw `std::system()` value,
   /// which is implementation-defined — tests therefore assert only zero versus
   /// non-zero instead of decoding an exit code (that would need
   /// `<sys/wait.h>`).
   struct RunResult
   {
         int status;
         std::string output;
         std::string error;
   };

   /**
    * @brief Runs @p command with @p dir as its working directory.
    *
    * The `cd` happens inside the shell, so the test process keeps its own
    * working directory — several cases depend on relative paths resolving
    * against the scratch directory without disturbing other tests.
    */
   RunResult run_in(const std::filesystem::path& dir,
                    const std::string& command)
   {
      const std::string line =
         "cd " + shell_quote(dir.string()) + " && ( " + command + " ) > " +
         shell_quote((dir / "stdout.log").string()) + " 2> " +
         shell_quote((dir / "stderr.log").string());

      const int status { std::system(line.c_str()) };
      return RunResult { status,
                         read_whole_file(dir / "stdout.log"),
                         read_whole_file(dir / "stderr.log") };
   }

   /**
    * @brief Copies the executable into @p scratch under a new name.
    *
    * Mode bits are transferred explicitly. `std::filesystem::copy_file` has no
    * "preserve permissions" option — that enumerator belongs to Boost, not to
    * the standard — and whether an implementation carries the mode over anyway
    * is not something this test should lean on: a non-runnable copy would let
    * every guard case below pass for entirely the wrong reason.
    */
   std::filesystem::path copy_program(const TempDir& scratch,
                                      std::string_view name)
   {
      const std::filesystem::path source = program_path();
      INFO("executable under test: " << source.string());
      REQUIRE(std::filesystem::is_regular_file(source));

      std::error_code ignored;
      const std::filesystem::perms mode {
         std::filesystem::status(source, ignored).permissions()
      };
      REQUIRE_FALSE(ignored);

      const std::filesystem::path target { scratch.file(name) };
      std::filesystem::copy_file(
         source,
         target,
         std::filesystem::copy_options::overwrite_existing,
         ignored);
      REQUIRE_FALSE(ignored);

      std::filesystem::permissions(
         target, mode, std::filesystem::perm_options::replace, ignored);
      REQUIRE_FALSE(ignored);
      return target;
   }

} // namespace

/// How the test spells argv[0] while invoking the copied program.
enum class ProgramSpelling
{
   Relative, ///< invoked as `./fpSelf`
   Absolute  ///< invoked with its resolved absolute path
};

/**
 * @brief One case of the self-overwrite guard: destination names this program.
 *
 * The destination is always spelled `fpSelf` (relative to the scratch working
 * directory); only argv[0] varies, because that is what the guard has to see
 * through. Both spellings matter — with identical spellings any comparison
 * reports equality, so a broken guard would still pass.
 *
 * The image's bytes are compared before and after: a run that prints a refusal
 * yet destroys the file anyway must fail here, not merely exit non-zero.
 */
void require_self_overwrite_refused(std::string_view name,
                                    ProgramSpelling spelling)
{
   const TempDir scratch(name);
   const std::filesystem::path copy { copy_program(scratch, "fpSelf") };
   write_text_file(scratch.file("in.txt"), "hello fingerprint\n");

   const std::string before { read_whole_file(copy) };
   REQUIRE(before.size() > 1024U); // a real image, not an empty stub

   const std::string program { spelling == ProgramSpelling::Relative ?
                                  "./fpSelf" :
                                  shell_quote(copy.string()) };
   const RunResult result { run_in(scratch.path(),
                                   program + " -o fpSelf in.txt") };

   CHECK(result.status != 0);
   CHECK_THAT(result.error,
              Catch::Matchers::ContainsSubstring("the executable itself"));
   CHECK(read_whole_file(copy) == before);
}

TEST_CASE("the program refuses to write its digest over itself")
{
   // "./fpSelf" and "fpSelf": one file, two spellings. absolute() yields
   // "<dir>/./fpSelf" against "<dir>/fpSelf" and calls them different, which is
   // exactly how the original guard let a run overwrite its own binary.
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
   write_text_file(scratch.file("in.txt"), "hello fingerprint\n");
   std::filesystem::create_directory(scratch.file("nest"));

   // "nest/../in.txt" and "in.txt" name the same file; prefixing the working
   // directory without normalising leaves "<dir>/nest/../in.txt" unequal to
   // "<dir>/in.txt", so an absolute-only comparison lets the digest replace its
   // own input.
   const RunResult result { run_in(scratch.path(),
                                   "./fpIn -o nest/../in.txt in.txt") };

   CHECK(result.status != 0);
   CHECK_THAT(result.error,
              Catch::Matchers::ContainsSubstring("must be different"));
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
   // program. `-hex` makes the payload comparable with the console form.
   const RunResult hex { run_in(scratch.path(),
                                "./fpOk -hex -o digest.txt in.txt") };
   CHECK(hex.status == 0);
   CHECK(read_whole_file(scratch.file("digest.txt")) == console.output);

   // The default file form stays the raw 32 bytes, so the guards have not
   // quietly altered output routing either.
   const RunResult binary { run_in(scratch.path(),
                                   "./fpOk -o digest.bin in.txt") };
   CHECK(binary.status == 0);
   CHECK(read_whole_file(scratch.file("digest.bin")).size() == 32U);
}
