// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file test_cli_matrix.cpp
 * @brief The option matrix of docs/TEST-MATRIX.md, executed.
 *
 * One row of the table is one case here: the row's id appears in the INFO, so
 * a failure names the T-number to look up. The table is the specification;
 * this file is the proof, and the two were written against each other — when
 * the review found the table's own errors (T096, T134) the table was fixed in
 * the same commit that made the behaviour match.
 *
 * Three deliberate departures from a naive one-row-per-TEST_CASE mapping:
 * - Exit codes are checked EXACTLY here (the targeted tests only assert
 *   "refused" versus "succeeded"); `exit_code_of` decodes the raw
 *   std::system() value per platform, because test_support.hpp documents the
 *   status as raw by design.
 * - Rows that need a symbolic link live in their own test case and skip
 *   together where the platform refuses to create links (Windows without dev
 *   mode), so one SKIP cannot silently swallow unrelated rows.
 * - The permission row (T111) is POSIX-only for the same reason.
 */
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#ifndef _WIN32
#include <sys/stat.h>
#endif

#include "test_support.hpp"

namespace
{

   using fingerprint::testing::copy_program;
   using fingerprint::testing::read_whole_file;
   using fingerprint::testing::run_in;
   using fingerprint::testing::RunResult;
   using fingerprint::testing::TempDir;
   using fingerprint::testing::write_text_file;

   /// The standard input for every row: "abc", whose SHA-256 is a
   /// well-known vector, verified with the platform tool on 2026-12-21.
   constexpr std::string_view kInputText { "abc" };
   constexpr std::string_view kInputHex {
      "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
   };
   constexpr std::string_view kEmptyHex {
      "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"
   };

   /// Decodes the raw std::system() status into fp's exit code. On POSIX the
   /// status is the wait-style encoding; on Windows system() yields the exit
   /// code directly.
   int exit_code_of(int status)
   {
#ifdef _WIN32
      return status;
#else
      return (status >> 8) & 0xFF;
#endif
   }

   struct Row
   {
         char section { ' ' };     ///< Table section, for grouping.
         std::string_view id;      ///< Matrix row id, e.g. "T038".
         std::string command;      ///< Arguments after the program.
         int expected_exit { 0 };  ///< Exact fp exit code.
         std::string out_fragment; ///< "" = stdout not asserted.
         std::string err_fragment; ///< "" = stderr not asserted.
         bool exact_out { false }; ///< stdout == digest + newline.
         std::function<void(TempDir&)>
            setup; ///< Optional per-row scratch work.
         std::function<void(const TempDir&)>
            post; ///< Optional state assertions.
   };

   Row make_row(char section,
                std::string_view id,
                std::string command,
                int expected_exit,
                std::string out_fragment = "",
                std::string err_fragment = "")
   {
      Row row;
      row.section = section;
      row.id = id;
      row.command = std::move(command);
      row.expected_exit = expected_exit;
      row.out_fragment = std::move(out_fragment);
      row.err_fragment = std::move(err_fragment);
      return row;
   }

   void write_link(const TempDir& scratch,
                   const std::string& link,
                   const std::string& target)
   {
      std::error_code ignored;
      std::filesystem::create_symlink(target, scratch.file(link), ignored);
   }

   /// The whole table. Kept as data, not as test-case boilerplate, so a row
   /// can be found by its T-number in both documents.
   std::vector<Row> rows()
   {
      std::vector<Row> table;

      // ---- A: help wins wherever it appears -------------------------------
      table.push_back(make_row('A', "T001", "--help", 0, "Usage"));
      // T002's contract changed by owner ruling (D26, 2026-12-22): "-?" was
      // removed from every tool — zsh expands the "?" as a glob and refuses
      // to run the command, so the spelling cannot be typed unquoted.
      table.push_back(
         make_row('A', "T002", "-?", 1, "", "unknown option '-?'"));
      table.push_back(make_row('A', "T003", "-h", 0, "Usage"));
      table.push_back(make_row('A', "T004", "-help", 0, "Usage"));
      table.push_back(
         make_row('A', "T005", "-b --help", 0, "Usage", "ignored"));
      {
         Row row { make_row(
            'A', "T006", "-b -o existing.bin --help", 0, "Usage", "ignored") };
         row.setup = [](TempDir& scratch)
         { write_text_file(scratch.file("existing.bin"), "keep me\n"); };
         row.post = [](const TempDir& scratch)
         {
            CHECK(read_whole_file(scratch.file("existing.bin")) == "keep me\n");
         };
         table.push_back(std::move(row));
      }
      table.push_back(
         make_row('A', "T007", "in.txt -hex -b --help", 0, "Usage", "ignored"));

      // ---- B: usage errors at parse time -----------------------------------
      table.push_back(make_row('B', "T010", "", 1, "", "no input file given"));
      table.push_back(
         make_row('B', "T011", "-o out", 1, "", "no input file given"));
      table.push_back(
         make_row('B', "T012", "-o", 1, "", "requires a file path"));
      table.push_back(
         make_row('B', "T013", "-o \"\" in.txt", 1, "", "non-empty file path"));
      table.push_back(
         make_row('B', "T014", "\"\"", 1, "", "unexpected empty operand"));
      table.push_back(
         make_row('B', "T015", "-", 1, "", "standard input is not supported"));
      table.push_back(
         make_row('B', "T016", "-x in.txt", 1, "", "unknown option '-x'"));
      table.push_back(make_row(
         'B', "T017", "--nope in.txt", 1, "", "unknown option '--nope'"));
      table.push_back(make_row('B',
                               "T018",
                               "in.txt two.txt",
                               1,
                               "",
                               "unexpected extra operand 'two.txt'"));
      table.push_back(
         make_row('B', "T019", "-hex -b in.txt", 1, "", "mutually exclusive"));
      table.push_back(
         make_row('B', "T020", "-b -hex in.txt", 1, "", "mutually exclusive"));
      table.push_back(
         make_row('B', "T021", "-b in.txt", 1, "", "binary output requires"));
      table.push_back(
         make_row('B', "T022", "-b", 1, "", "no input file given"));

      // ---- C: format routing ------------------------------------------------
      {
         Row row { make_row('C', "T030", "in.txt", 0) };
         row.exact_out = true;
         table.push_back(std::move(row));
      }
      {
         Row row { make_row('C', "T031", "-hex in.txt", 0) };
         row.exact_out = true;
         table.push_back(std::move(row));
      }
      table.push_back(
         []
         {
            Row row { make_row('C', "T032", "-o out in.txt", 0) };
            row.post = [](const TempDir& scratch)
            {
               CHECK(std::filesystem::exists(scratch.file("out.sha256")));
               CHECK(read_whole_file(scratch.file("out.sha256")).size() == 32U);
            };
            return row;
         }());
      {
         Row row { make_row('C', "T033", "-hex -o out in.txt", 0) };
         row.post = [](const TempDir& scratch)
         {
            CHECK(read_whole_file(scratch.file("out.sha256")) ==
                  std::string(kInputHex) + "\n");
         };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row('C', "T034", "-b -o out in.txt", 0) };
         row.post = [](const TempDir& scratch)
         { CHECK(read_whole_file(scratch.file("out.sha256")).size() == 32U); };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row('C', "T035", "--output out --hex in.txt", 0) };
         row.post = [](const TempDir& scratch)
         {
            CHECK(read_whole_file(scratch.file("out.sha256")) ==
                  std::string(kInputHex) + "\n");
         };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row('C', "T036", "-hex -hex in.txt", 0) };
         row.exact_out = true;
         table.push_back(std::move(row));
      }
      {
         Row row { make_row('C', "T037", "-b -b -o out in.txt", 0) };
         row.post = [](const TempDir& scratch)
         { CHECK(read_whole_file(scratch.file("out.sha256")).size() == 32U); };
         table.push_back(std::move(row));
      }
      table.push_back(make_row(
         'C', "T038", "-o a -o b in.txt", 1, "", "only one output file"));
      table.push_back(make_row(
         'C', "T039", "-o -x in.txt", 1, "", "must not begin with '-'"));

      // ---- D: destination naming (D13) --------------------------------------
      {
         Row row { make_row('D', "T050", "-o digest in.txt", 0) };
         row.post = [](const TempDir& scratch)
         {
            CHECK(std::filesystem::exists(scratch.file("digest.sha256")));
            CHECK_FALSE(std::filesystem::exists(scratch.file("digest")));
         };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row('D', "T051", "-hex -o digest.sha256 in.txt", 0) };
         row.post = [](const TempDir& scratch)
         {
            CHECK(std::filesystem::exists(scratch.file("digest.sha256")));
            CHECK_FALSE(
               std::filesystem::exists(scratch.file("digest.sha256.sha256")));
         };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row('D',
                            "T052",
                            "-hex -o digest.SHA256 in.txt",
                            0,
                            "",
                            "treating '.SHA256'") };
         row.post = [](const TempDir& scratch)
         {
            CHECK(std::filesystem::exists(scratch.file("digest.SHA256")));
            CHECK_FALSE(
               std::filesystem::exists(scratch.file("digest.SHA256.sha256")));
         };
         table.push_back(std::move(row));
      }
      table.push_back(
         make_row('D', "T053", "-hex -o .sha256 in.txt", 1, "", "hidden file"));
      {
         Row row { make_row(
            'D', "T054", "-hex -o sub/ in.txt", 1, "", "separator") };
         row.setup = [](TempDir& scratch)
         { std::filesystem::create_directory(scratch.path() / "sub"); };
         row.post = [](const TempDir& scratch)
         {
            CHECK_FALSE(
               std::filesystem::exists(scratch.path() / "sub" / ".sha256"));
         };
         table.push_back(std::move(row));
      }
      table.push_back(make_row(
         'D', "T055", "-hex -o nodir/out in.txt", 3, "", "does not exist"));
      {
         Row row { make_row('D', "T056", "-o xyz xyz.txt", 0) };
         row.setup = [](TempDir& scratch)
         { write_text_file(scratch.file("xyz.txt"), std::string(kInputText)); };
         row.post = [](const TempDir& scratch)
         {
            CHECK(std::filesystem::exists(scratch.file("xyz.sha256")));
            CHECK_FALSE(
               std::filesystem::exists(scratch.file("xyz.txt.sha256")));
         };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row('D', "T057", "-hex -o %S/abs/out in.txt", 0) };
         row.setup = [](TempDir& scratch)
         { std::filesystem::create_directory(scratch.path() / "abs"); };
         row.post = [](const TempDir& scratch)
         {
            CHECK(
               std::filesystem::exists(scratch.path() / "abs" / "out.sha256"));
         };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row('D', "T058", "-hex -o out.txt in.txt", 0) };
         row.post = [](const TempDir& scratch)
         { CHECK(std::filesystem::exists(scratch.file("out.txt.sha256"))); };
         table.push_back(std::move(row));
      }

      // ---- E: destination states (D11, invariant 8)
      // --------------------------
      {
         Row row { make_row('E', "T070", "-hex -o out in.txt", 0) };
         row.post = [](const TempDir& scratch)
         { CHECK(std::filesystem::exists(scratch.file("out.sha256"))); };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row('E',
                            "T071",
                            "-hex -o out in.txt",
                            3,
                            "",
                            "refusing to overwrite") };
         row.setup = [](TempDir& scratch)
         {
            write_text_file(scratch.file("out.sha256"),
                            "a file worth keeping\n");
         };
         row.post = [](const TempDir& scratch)
         {
            CHECK(read_whole_file(scratch.file("out.sha256")) ==
                  "a file worth keeping\n");
         };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row('E',
                            "T072",
                            "-hex -o out missing-input.txt",
                            3,
                            "",
                            "refusing to overwrite") };
         row.setup = [](TempDir& scratch)
         { write_text_file(scratch.file("out.sha256"), "keep\n"); };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row('E', "T073", "-f -hex -o out in.txt", 0) };
         row.setup = [](TempDir& scratch)
         { write_text_file(scratch.file("out.sha256"), "old content\n"); };
         row.post = [](const TempDir& scratch)
         {
            CHECK(read_whole_file(scratch.file("out.sha256")) ==
                  std::string(kInputHex) + "\n");
         };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row('E', "T074", "-f -hex -o out in.txt", 0) };
         row.post = [](const TempDir& scratch)
         { CHECK(std::filesystem::exists(scratch.file("out.sha256"))); };
         table.push_back(std::move(row));
      }
      {
         // A directory at the destination trips the EXISTS guard (something
         // is there), not the open failure — exit 3 either way.
         Row row { make_row('E',
                            "T077",
                            "-hex -o out in.txt",
                            3,
                            "",
                            "refusing to overwrite") };
         row.setup = [](TempDir& scratch)
         { std::filesystem::create_directory(scratch.file("out.sha256")); };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row('E', "T078", "-f in.txt", 0, "", "'-f' ignored") };
         row.exact_out = true;
         table.push_back(std::move(row));
      }
      table.push_back(make_row(
         'E', "T079", "-f -b in.txt", 1, "", "binary output requires"));

      // ---- F: identity guards (D11)
      // ------------------------------------------- A collision needs the input
      // to ALREADY carry the suffix: `-o in.txt` never collides with `in.txt`,
      // because the suffix rule turns the destination into `in.txt.sha256`
      // first. The draft's T090/T091 got this wrong; the suite caught it, and
      // the table was corrected in the same commit.
      table.push_back(make_row(
         'F', "T090", "-hex -o in in.sha256", 1, "", "must be different"));
      table.push_back(make_row(
         'F', "T091", "-hex -o ./in in.sha256", 1, "", "must be different"));
      table.push_back(make_row('F',
                               "T092",
                               "-hex -o digest digest.sha256",
                               1,
                               "",
                               "must be different"));
      table.push_back(make_row('F', "T093", "-hex -o out in.txt", 0));
      table.push_back(make_row(
         'F', "T097", "-hex -o out out.sha256", 1, "", "must be different"));

      // ---- G: input states
      // ------------------------------------------------------
      table.push_back(
         make_row('G', "T110", "missing.txt", 2, "", "cannot open"));
      {
         Row row { make_row('G', "T112", "empty.bin", 0) };
         row.setup = [](TempDir& scratch)
         { write_text_file(scratch.file("empty.bin"), ""); };
         row.out_fragment = std::string(kEmptyHex);
         table.push_back(std::move(row));
      }
      {
         Row row { make_row('G', "T113", "-o out empty.bin", 0) };
         row.setup = [](TempDir& scratch)
         { write_text_file(scratch.file("empty.bin"), ""); };
         row.post = [](const TempDir& scratch)
         { CHECK(read_whole_file(scratch.file("out.sha256")).size() == 32U); };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row('G', "T114", "sub", 2, "", "is a directory") };
         row.setup = [](TempDir& scratch)
         { std::filesystem::create_directory(scratch.path() / "sub"); };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row(
            'G', "T115", "-hex -o \"wird gelesen\" \"wird gelesen.txt\"", 0) };
         row.setup = [](TempDir& scratch)
         {
            write_text_file(scratch.file("wird gelesen.txt"),
                            std::string(kInputText));
         };
         row.post = [](const TempDir& scratch)
         {
            // `-o "wird gelesen"` gains the suffix: the destination is
            // "wird gelesen.sha256" — the input's .txt stays where it is.
            CHECK(std::filesystem::exists(scratch.file("wird gelesen.sha256")));
         };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row(
            'G', "T116", "two words.txt", 1, "", "shell needs it quoted") };
         row.setup = [](TempDir& scratch)
         {
            write_text_file(scratch.file("two words.txt"),
                            std::string(kInputText));
         };
         table.push_back(std::move(row));
      }

      // ---- H: interactions
      // --------------------------------------------------------
      {
         Row row { make_row('H', "T130", "-hex -f -o out in.txt", 0) };
         row.setup = [](TempDir& scratch)
         { write_text_file(scratch.file("out.sha256"), "old\n"); };
         row.post = [](const TempDir& scratch)
         {
            CHECK(read_whole_file(scratch.file("out.sha256")) ==
                  std::string(kInputHex) + "\n");
         };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row('H', "T131", "-b -f -o out in.txt", 0) };
         row.setup = [](TempDir& scratch)
         { write_text_file(scratch.file("out.sha256"), "old\n"); };
         row.post = [](const TempDir& scratch)
         { CHECK(read_whole_file(scratch.file("out.sha256")).size() == 32U); };
         table.push_back(std::move(row));
      }
      table.push_back(make_row(
         'H', "T132", "-hex -b -o out in.txt", 1, "", "mutually exclusive"));
      {
         Row row { make_row(
            'H', "T133", "--output out --force --hex in.txt", 0) };
         row.setup = [](TempDir& scratch)
         { write_text_file(scratch.file("out.sha256"), "old\n"); };
         row.post = [](const TempDir& scratch)
         {
            CHECK(read_whole_file(scratch.file("out.sha256")) ==
                  std::string(kInputHex) + "\n");
         };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row(
            'H', "T134", "-f -o out missing.txt", 2, "", "cannot open") };
         row.setup = [](TempDir& scratch)
         { write_text_file(scratch.file("out.sha256"), "keep\n"); };
         table.push_back(std::move(row));
      }
      {
         // The row's point is the ORDER (-f after -o); -hex makes the content
         // assertion meaningful, since -o alone would write the binary form.
         Row row { make_row('H', "T135", "-hex -o out -f in.txt", 0) };
         row.setup = [](TempDir& scratch)
         { write_text_file(scratch.file("out.sha256"), "old\n"); };
         row.post = [](const TempDir& scratch)
         {
            CHECK(read_whole_file(scratch.file("out.sha256")) ==
                  std::string(kInputHex) + "\n");
         };
         table.push_back(std::move(row));
      }
      table.push_back(make_row('H',
                               "T136",
                               "-hex -o out in.txt extra",
                               1,
                               "",
                               "unexpected extra operand 'extra'"));
      {
         Row row { make_row('H',
                            "T137",
                            "-o out.sha256 -hex in.txt",
                            3,
                            "",
                            "refusing to overwrite") };
         row.setup = [](TempDir& scratch)
         { write_text_file(scratch.file("out.sha256"), "keep\n"); };
         table.push_back(std::move(row));
      }
      {
         // D3 is satisfied (there is an -o), so parsing succeeds — and the
         // MISSING input operand would be a usage error before any I/O; the
         // row means a missing input FILE, named as the operand.
         Row row { make_row(
            'H', "T138", "-b -o out missing.txt", 2, "", "cannot open") };
         table.push_back(std::move(row));
      }

      // ---- S: symbolic links (one test case, skipping together)
      // -------------------
      {
         Row row { make_row(
            'S', "T075", "-hex -o out in.txt", 3, "", "symbolic link") };
         row.setup = [](TempDir& scratch)
         { write_link(scratch, "out.sha256", "missing-target.bin"); };
         row.post = [](const TempDir& scratch)
         {
            CHECK_FALSE(
               std::filesystem::exists(scratch.file("missing-target.bin")));
         };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row(
            'S', "T076", "-f -hex -o out in.txt", 3, "", "symbolic link") };
         row.setup = [](TempDir& scratch)
         { write_link(scratch, "out.sha256", "elsewhere.bin"); };
         row.post = [](const TempDir& scratch)
         {
            CHECK_FALSE(std::filesystem::exists(scratch.file("elsewhere.bin")));
         };
         table.push_back(std::move(row));
      }
      {
         Row row { make_row(
            'S', "T095", "-hex -o link link.sha256", 1, "", "symbolic link") };
         row.setup = [](TempDir& scratch)
         { write_link(scratch, "link.sha256", "data.bin"); };
         table.push_back(std::move(row));
      }

      // ---- V: the version flag (owner request, 2026-12-23) -----------------
      table.push_back(make_row('V', "T200", "--version", 0, "fp 0.2.2"));
      table.push_back(make_row('V', "T201", "in.txt --version", 0, "fp 0.2.2"));
      table.push_back(
         make_row('V', "T202", "-x --version", 1, "", "unknown option '-x'"));

      // ---- P: permission-limited (POSIX only)
      // --------------------------------------
      {
         Row row { make_row('P', "T111", "noperm.bin", 2, "", "cannot") };
         row.setup = [](TempDir& scratch)
         {
            const std::filesystem::path locked { scratch.file("noperm.bin") };
            write_text_file(locked, std::string(kInputText));
#ifndef _WIN32
            ::chmod(locked.c_str(), 0);
#endif
         };
         table.push_back(std::move(row));
      }

      return table;
   }

   void run_row(const Row& row)
   {
      // Not const: the setup lambdas mutate the scratch (write files, create
      // links); the post lambdas take it as const and see exactly what setup
      // left behind.
      TempDir scratch(std::string("matrix-") + std::string(row.id));
      copy_program(scratch, "fpM");
      write_text_file(scratch.file("in.txt"), std::string(kInputText));
      if (row.setup)
      {
         row.setup(scratch);
      }

      std::string command { row.command };
      constexpr std::string_view placeholder { "%S" };
      const std::string::size_type at { command.find(placeholder) };
      if (at != std::string::npos)
      {
         std::string substituted { scratch.path().string() };
#ifdef _WIN32
         // Forward slashes: the substituted text lands in a POSIX shell
         // command line, and sh treats backslashes as escapes (measured
         // 2026-12-21: the scratch path arrived with its separators eaten).
         // Windows accepts both separators, so the conversion is free.
         for (char& character : substituted)
         {
            if (character == '\\')
            {
               character = '/';
            }
         }
#endif
         command.replace(at, placeholder.size(), substituted);
      }

      const RunResult result { run_in(scratch.path(), "./fpM " + command) };

      INFO("matrix row " << row.id << ": fp " << row.command);
      INFO("exit: " << exit_code_of(result.status) << ", expected "
                    << row.expected_exit);
      INFO("stderr: " << result.error);
      CHECK(exit_code_of(result.status) == row.expected_exit);
      if (row.exact_out)
      {
         CHECK(result.output == std::string(kInputHex) + "\n");
      }
      else if (!row.out_fragment.empty())
      {
         CHECK_THAT(result.output,
                    Catch::Matchers::ContainsSubstring(row.out_fragment));
      }
      if (!row.err_fragment.empty())
      {
         CHECK_THAT(result.error,
                    Catch::Matchers::ContainsSubstring(row.err_fragment));
      }
      if (row.post)
      {
         row.post(scratch);
      }
   }

   void run_section(char section)
   {
      for (const Row& row : rows())
      {
         if (row.section == section)
         {
            run_row(row);
         }
      }
   }

} // namespace

TEST_CASE("matrix A: help wins wherever it appears")
{
   run_section('A');
}

TEST_CASE("matrix B: usage errors at parse time")
{
   run_section('B');
}

TEST_CASE("matrix C: format routing")
{
   run_section('C');
}

TEST_CASE("matrix D: destination naming")
{
   run_section('D');
}

TEST_CASE("matrix E: destination states")
{
   run_section('E');
}

TEST_CASE("matrix F: identity guards")
{
   run_section('F');
}

TEST_CASE("matrix G: input states")
{
   run_section('G');
}

TEST_CASE("matrix H: interactions")
{
   run_section('H');
}

TEST_CASE("matrix S: symbolic links (skip together where unsupported)")
{
   // One probe decides for the whole section: on platforms that refuse link
   // creation (Windows without developer mode, measured 2026-12-19) every
   // symlink row would fail for the same environmental reason, and a single
   // SKIP is the honest report of that.
   const TempDir probe("matrix-probe");
   std::error_code ec;
   std::filesystem::create_symlink("x", probe.file("probe"), ec);
   if (ec)
   {
      SKIP("this platform refuses to create symlinks for this process");
   }
   run_section('S');
}

TEST_CASE("matrix V: the version flag")
{
   run_section('V');
}

#ifndef _WIN32
TEST_CASE("matrix P: permission-limited rows (POSIX only)")
{
   run_section('P');
}
#endif