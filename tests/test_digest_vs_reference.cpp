// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file test_digest_vs_reference.cpp
 * @brief End-to-end agreement between `fp` and the platform's own SHA-256 tool.
 *
 * The unit tests pin our output to canonical NIST vectors; that proves we match
 * the standard but not that we agree with the tool a user will check us
 * against. These cases close that gap by running both programs over real files
 * — including ones chosen to exercise paths the NIST vectors do not: empty
 * input, content larger than the read chunk, bytes that are not text, and file
 * names with spaces and non-ASCII characters.
 *
 * The reference tool is probed at run time (`sha256sum` on Linux,
 * `/sbin/sha256sum` or `shasum -a 256` on macOS). If a machine has none, the
 * case skips rather than fails: an absent comparison tool is not a defect in
 * this program.
 */
#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>
#include <vector>

#include "test_support.hpp"

namespace
{

   using fingerprint::testing::copy_program;
   using fingerprint::testing::read_whole_file;
   using fingerprint::testing::reference_sha256_command;
   using fingerprint::testing::reference_sha256_of;
   using fingerprint::testing::run_in;
   using fingerprint::testing::RunResult;
   using fingerprint::testing::TempDir;

   /// One file to compare, and how to build it.
   struct Case
   {
         const char* name;    ///< File name, deliberately awkward in places.
         std::string content; ///< Exact bytes to write.
         const char* why;     ///< What this case is really testing.
   };

} // namespace

TEST_CASE("fp agrees with the platform's SHA-256 tool over real files")
{
   const std::vector<Case> cases {
      { "empty.bin",
        "",
        "zero-length input: the boundary every hasher gets wrong" },
      { "hello.txt",
        "hello fingerprint\n",
        "the everyday case, one short block" },
      { "one MiB of a.txt",
        std::string(1024U * 1024U, 'a'),
        "larger than the read chunk: exercises the streaming loop and its "
        "final partial "
        "read" },
      { "binary bytes.bin",
        std::string("\0\x01\xff\x7f\0\n\r", 7) + std::string(5000U, '\xff'),
        "NULs, high bytes and newlines: nothing may be treated as text" },
      { "name with spaces & ünicode.txt",
        "unicode in the path must not disturb hashing\n",
        "path handling through the shell, not digest behaviour" },
   };

   const TempDir scratch("digest-vs-reference");
   copy_program(scratch, "fpRef");

   if (reference_sha256_command().empty())
   {
      SKIP(
         "no sha256sum or shasum on this machine — nothing to compare against");
   }

   for (const Case& current : cases)
   {
      INFO(current.why);
      const std::filesystem::path file { scratch.file(current.name) };
      fingerprint::testing::write_text_file(file, current.content);

      // Console form: what a user sees when they just run the tool.
      const RunResult ours { run_in(
         scratch.path(),
         "./fpRef " +
            fingerprint::testing::shell_quote(std::string(current.name))) };
      REQUIRE(ours.status == 0);
      INFO("stderr: " << ours.error);

      const std::string reference { reference_sha256_of(scratch, file) };
      REQUIRE_FALSE(reference.empty());

      // Trim the trailing newline our console form adds before comparing.
      std::string mine { ours.output };
      while (!mine.empty() && (mine.back() == '\n' || mine.back() == '\r'))
      {
         mine.pop_back();
      }
      CHECK(mine == reference);

      // File form must agree with the console form, or `-o` would be a second,
      // independently wrong implementation of the same answer.
      const RunResult written { run_in(
         scratch.path(),
         "./fpRef -hex -f -o sidecar " +
            fingerprint::testing::shell_quote(std::string(current.name))) };
      REQUIRE(written.status == 0);
      CHECK(read_whole_file(scratch.file("sidecar.sha256")) == mine + "\n");
   }
}
