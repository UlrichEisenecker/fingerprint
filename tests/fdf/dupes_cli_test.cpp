// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file dupes_cli_test.cpp
 * @brief Integration tests for `fdf-dupes` — the tool as a user meets it,
 * through a shell.
 */
#include "cli_runner.hpp"
#include "scratch.hpp"

#include <catch2/catch_test_macros.hpp>

#if !defined(_WIN32) && __has_include(<sys/stat.h>) && \
   __has_include(<unistd.h>)
#define FDF_TESTS_HAVE_POSIX_PERMISSIONS 1
#include <sys/stat.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace
{
   using fdf::testing::RunResult;

   RunResult run(const fdf::testing::Scratch& scratch,
                 const std::string& arguments)
   {
      return fdf::testing::run_tool(
         fdf::testing::tool_path("FDF_DUPES_BIN", "build/fdf-dupes"),
         scratch.root(),
         arguments,
         fdf::testing::captures_for(scratch));
   }

   void write_pair(const fdf::testing::Scratch& scratch,
                   const std::string& name,
                   char fill)
   {
      scratch.write_bytes(name + "-a.bin", std::string(64, fill));
      scratch.write_bytes(name + "-b.bin", std::string(64, fill));
   }

} // namespace

TEST_CASE("help exits 0 and describes the tool")
{
   const fdf::testing::Scratch scratch { "cli-help" };
   const auto result = run(scratch, "--help");

   CHECK(result.status == 0);
   CHECK(result.out.find("Usage: fdf-dupes") != std::string::npos);
   CHECK(result.out.find("--json") != std::string::npos);

   // Owner ruling, 2026-12-22: every help spelling `fp` accepts works here
   // too, and every spelling prints the identical text.
   for (const char* flag : { "-h", "-help" })
   {
      const auto alt = run(scratch, flag);
      CHECK(alt.status == 0);
      CHECK(alt.out == result.out);
   }

   // The same day's second ruling (D26): "-?" is refused everywhere —
   // zsh expands it as a glob, so the spelling is untypable in practice.
   const auto rejected = run(scratch, "-?");
   CHECK(rejected.status == 1);
   CHECK(rejected.err.find("unknown option") != std::string::npos);
}

TEST_CASE("a missing directory is a usage error, and says so")
{
   const fdf::testing::Scratch scratch { "cli-noarg" };
   const auto result = run(scratch, "");

   CHECK(result.status == 1);
   CHECK(result.err.find("Usage: fdf-dupes") != std::string::npos);
}

TEST_CASE("a missing argument names the fix instead of printing the manual")
{
   const fdf::testing::Scratch scratch { "cli-error-shape" };
   const auto result = run(scratch, "");

   CHECK(result.status == 1);
   // An error is diagnostics, and diagnostics go to stderr: stdout stays empty
   // so a pipeline receives nothing it could mistake for a report.
   CHECK(result.out.empty());
   CHECK(result.err.find("no directory given") != std::string::npos);
   CHECK(result.err.find("Usage: fdf-dupes") != std::string::npos);
   CHECK(result.err.find("--help") != std::string::npos);
   // The owner's point: one directory is all that is missing, so say so rather
   // than making the reader find it on line twenty of a manual they never asked
   // for.
   CHECK(result.err.find("current directory") != std::string::npos);
   // And the manual stays out of it.
   CHECK(result.err.find("--json") == std::string::npos);
   CHECK(result.err.find("Exit codes") == std::string::npos);
}

TEST_CASE("an unknown option is a usage error, not a silent success")
{
   const fdf::testing::Scratch scratch { "cli-badopt" };
   write_pair(scratch, "dup", 'a');
   const auto result = run(scratch, "--nonsense .");

   CHECK(result.status == 1);
   CHECK(result.err.find("unknown option") != std::string::npos);
}

#ifdef FDF_TESTS_HAVE_POSIX_PERMISSIONS
TEST_CASE("unreadable directories and files are listed, not merely counted")
{
   // Owner ruling, 2026-12-24 (G1/G2): a report that hides its own gaps is
   // the one report an audit tool must not produce, so every unreadable path
   // gets a stderr line and an entry in the JSON record.
   if (geteuid() == 0)
   {
      SKIP("root ignores permission bits, so nothing would be unreadable");
   }
   const fdf::testing::Scratch scratch { "cli-unreadable" };
   write_pair(scratch, "dup", 'a');
   scratch.write("denied/inside.bin", 8);
   scratch.write_bytes("twin-a.bin", std::string(32, 't'));
   scratch.write_bytes("twin-b.bin", std::string(32, 't'));
   chmod((scratch.root() / "denied").c_str(), 0);
   chmod((scratch.root() / "twin-a.bin").c_str(), 0);

   const auto result = run(scratch, "--json .");

   chmod((scratch.root() / "denied").c_str(), 0755);
   chmod((scratch.root() / "twin-a.bin").c_str(), 0644);

   CHECK(result.status == 0);
   CHECK(result.err.find("unreadable directory") != std::string::npos);
   CHECK(result.err.find("unreadable file") != std::string::npos);
   CHECK(result.out.find("\"unreadable_directories\": [") != std::string::npos);
   CHECK(result.out.find("denied") != std::string::npos);
   CHECK(result.out.find("twin-a.bin") != std::string::npos);
}
#endif

TEST_CASE("--null next to --json is reported as redundant, in the note and "
          "the manual")
{
   // Owner ruling, 2026-12-24 (Q2): the flag changes nothing under JSON,
   // and silence would teach the reader it helped — so the manual says it
   // is redundant and the run says so on stderr.
   const fdf::testing::Scratch scratch { "cli-null-json" };
   write_pair(scratch, "dup", 'a');

   const auto both = run(scratch, "--json --null .");
   CHECK(both.status == 0);
   CHECK(both.out.starts_with("{"));
   CHECK(both.err.find("note: '--null' is redundant with '--json'") !=
         std::string::npos);

   // The order of the two flags must not matter.
   const auto reversed = run(scratch, "--null --json .");
   CHECK(reversed.status == 0);
   CHECK(reversed.err.find("note: '--null' is redundant with '--json'") !=
         std::string::npos);

   // --null alone is not redundant, and says nothing.
   const auto alone = run(scratch, "--null .");
   CHECK(alone.status == 0);
   CHECK(alone.err.find("redundant") == std::string::npos);

   // And the manual carries the owner's requested disclosure.
   const auto help = run(scratch, "--help");
   CHECK(help.out.find("redundant with --json") != std::string::npos);
}

TEST_CASE("a symlink given as the root is named as a link")
{
   // Owner ruling, 2026-12-24 (Q3): "is not a directory" is true but never
   // tells the user the path was a link — the fact they are missing.
   const fdf::testing::Scratch scratch { "cli-symlink-root" };
   const auto link = scratch.root().parent_path() /
                     (scratch.root().filename().string() + "-link");
   std::error_code ec {};
   std::filesystem::create_directory_symlink(scratch.root(), link, ec);
   if (ec)
   {
      // Symlink creation needs a privilege this process may not have
      // (Windows without developer mode); skip rather than fail.
      return;
   }

   const auto result = run(scratch, fdf::testing::shell_quote(link.string()));
   CHECK(result.status == 2);
   CHECK(result.err.find("is a symbolic link; links are not followed") !=
         std::string::npos);
   CHECK(result.err.find("is not a directory") == std::string::npos);
   std::filesystem::remove(link, ec);
}

TEST_CASE("the version line is exact, and an empty tree is a clean report")
{
   // DUP-004 and DUP-034 of the matrix: the version is a fixed product
   // line and nothing else, and a tree with nothing in it is a result —
   // not an error and not a crash.
   const fdf::testing::Scratch scratch { "cli-version-empty" };
   const auto version = run(scratch, "--version");
   CHECK(version.status == 0);
   CHECK(version.out == "fdf-dupes 0.3.0\n");

   // The scratch is still empty at this point — nothing has been written.
   const auto empty_tree = run(scratch, ".");
   CHECK(empty_tree.status == 0);
   CHECK(empty_tree.out.find("# empty_files=0") != std::string::npos);
   CHECK(empty_tree.out.find("duplicate\t") == std::string::npos);
}

TEST_CASE("value-taking options say what they lacked, and consume what "
          "follows")
{
   // DUP-016, DUP-018, DUP-019, DUP-020: a missing value is named as such;
   // the sort vocabulary stays case-sensitive; and --sort takes the next
   // word whatever it is, so '--sort .' blames the VALUE, not the directory.
   const fdf::testing::Scratch scratch { "cli-values" };
   scratch.write_bytes("a.bin", std::string(8, 'a'));

   const auto sort_missing = run(scratch, "--sort");
   CHECK(sort_missing.status == 1);
   CHECK(sort_missing.err.find("--sort needs a value") != std::string::npos);

   const auto sort_case = run(scratch, "--sort=GROUPSIZE .");
   CHECK(sort_case.status == 1);
   CHECK(sort_case.err.find("not one of groupsize, filesize") !=
         std::string::npos);

   const auto sort_eats = run(scratch, "--sort .");
   CHECK(sort_eats.status == 1);
   CHECK(sort_eats.err.find("'.' is not one of groupsize, filesize") !=
         std::string::npos);
   CHECK(sort_eats.err.find("no directory given") == std::string::npos);

   const auto probe_missing = run(scratch, "--head-probe");
   CHECK(probe_missing.status == 1);
   CHECK(probe_missing.err.find("--head-probe needs a value") !=
         std::string::npos);
}

TEST_CASE("help wins wherever it appears, and the ignored words are named")
{
   // Owner ruling, 2026-12-24 (Q1): fp's D24 adopted suite-wide. The
   // prescan means no bad option, missing value or operand can pre-empt a
   // help request, and everything that lost to it is named on stderr —
   // fp's wording, verbatim.
   const fdf::testing::Scratch scratch { "cli-help-wins" };
   const auto plain = run(scratch, "--help");
   CHECK(plain.status == 0);
   CHECK(plain.err.empty()); // alone, there is nothing to name

   const auto before = run(scratch, "--help --nonsense .");
   CHECK(before.status == 0);
   CHECK(before.out == plain.out);
   CHECK(before.err.find(
            "note: ignored '--nonsense', '.' - help takes precedence") !=
         std::string::npos);

   const auto after = run(scratch, "--nonsense --help");
   CHECK(after.status == 0);
   CHECK(after.out == plain.out);
   CHECK(after.err.find("note: ignored '--nonsense'") != std::string::npos);

   // The version flag loses to help and is named as ignored — fp §V's
   // "only help wins wherever it appears" (D24), same day's ruling.
   const auto version = run(scratch, "--version --help");
   CHECK(version.status == 0);
   CHECK(version.out == plain.out);
   CHECK(
      version.err.find("note: ignored '--version' - help takes precedence") !=
      std::string::npos);
}

TEST_CASE("diagnostic messages name the whole value, and the tool once")
{
   // Two message defects fixed 2026-12-24 while building the option matrix:
   // the --head-probe error was printed from a hand-counted offset that cut
   // the value's first character ('abc' arrived as 'bc'), and the
   // extra-operand error carried the tool name the printer already adds.
   const fdf::testing::Scratch scratch { "cli-messages" };
   scratch.write_bytes("a.bin", std::string(8, 'a'));

   const auto probe = run(scratch, "--head-probe=abc .");
   CHECK(probe.status == 1);
   CHECK(probe.err.find("'abc' is not a byte count") != std::string::npos);

   const auto extra = run(scratch, "a.bin extra.bin");
   CHECK(extra.status == 1);
   CHECK(extra.err.find("takes exactly one directory; 'extra.bin' is extra") !=
         std::string::npos);
   CHECK(extra.err.find("fdf-dupes: fdf-dupes") == std::string::npos);

   // The two operand rulings adopted from fp on 2026-12-24 (T014, T015):
   // an empty operand is refused by name instead of being silently
   // skipped, and '-' says stdin is not supported instead of reading as an
   // unknown option.
   const auto empty = run(scratch, "'' .");
   CHECK(empty.status == 1);
   CHECK(empty.err.find("unexpected empty operand") != std::string::npos);

   const auto dash = run(scratch, "-");
   CHECK(dash.status == 1);
   CHECK(dash.err.find("standard input is not supported") != std::string::npos);
}

TEST_CASE("duplicates inside one tree are reported as TSV")
{
   const fdf::testing::Scratch scratch { "cli-tsv" };
   write_pair(scratch, "dup", 'a');
   scratch.write_bytes("lonely.bin", std::string(64, 'b'));

   const auto result = run(scratch, ".");
   CHECK(result.status == 0);
   CHECK(result.out.starts_with("# tool=fdf-dupes"));
   CHECK(result.out.find("duplicate\t") != std::string::npos);
   CHECK(result.out.find("dup-a.bin") != std::string::npos);
   CHECK(result.out.find("lonely.bin") == std::string::npos);
   CHECK(result.err.find("scanned") != std::string::npos);
}

TEST_CASE("--json produces JSON and --null produces NUL-terminated records")
{
   const fdf::testing::Scratch scratch { "cli-formats" };
   write_pair(scratch, "dup", 'a');

   const auto json = run(scratch, "--json .");
   CHECK(json.status == 0);
   CHECK(json.out.starts_with("{"));
   CHECK(json.out.find("\"groups\": [") != std::string::npos);

   const auto nul = run(scratch, "--null .");
   CHECK(nul.status == 0);
   CHECK(nul.out.find('\0') != std::string::npos);
}

TEST_CASE("a directory that cannot be walked is an input error")
{
   const fdf::testing::Scratch scratch { "cli-missing" };
   const auto result = run(scratch, "nowhere");

   CHECK(result.status == 2);
   CHECK(result.err.find("does not exist") != std::string::npos);
}

TEST_CASE("a tree with no duplicates exits 0 and reports nothing")
{
   const fdf::testing::Scratch scratch { "cli-none" };
   scratch.write_bytes("one.bin", std::string(32, 'a'));
   scratch.write_bytes("two.bin", std::string(32, 'b'));

   const auto result = run(scratch, ".");
   CHECK(result.status == 0);
   CHECK(result.out.find("duplicate\t") == std::string::npos);
   CHECK(result.out.find("# empty_files=0\n") != std::string::npos);
}

TEST_CASE("the tool changes nothing it reports on")
{
   const fdf::testing::Scratch scratch { "cli-readonly" };
   write_pair(scratch, "dup", 'a');
   scratch.write_bytes("other.bin", std::string(16, 'c'));

   // §1 promises the tool never deletes, renames, moves, links or modifies. The
   // captures live outside the tree, so the harness cannot be mistaken for a
   // change the tool made.
   const auto before = fdf::testing::snapshot_of(scratch.root());
   const auto result = run(scratch, ".");
   CHECK(result.status == 0);
   CHECK(fdf::testing::snapshot_of(scratch.root()) == before);
}
