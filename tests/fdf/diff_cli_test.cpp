// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file diff_cli_test.cpp
 * @brief Integration tests for `fdf-diff` — the audit tool (§2's three-way
 * partition).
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

#include <filesystem>
#include <string>
#include <system_error>

namespace
{
   using fdf::testing::RunResult;
   using fdf::testing::Scratch;

   RunResult run_both(const Scratch& first,
                      const Scratch& second,
                      const std::string& extra = {})
   {
      const auto tool =
         fdf::testing::tool_path("FDF_DIFF_BIN", "build/fdf-diff");
      const std::string arguments =
         extra + " " + fdf::testing::shell_quote(first.root().string()) + " " +
         fdf::testing::shell_quote(second.root().string());
      return fdf::testing::run_tool(
         tool, first.root(), arguments, fdf::testing::captures_for(first));
   }

   /// Count data rows: every line that is neither a header comment nor the
   /// column header. This is the tool's defining promise — nothing is left
   /// unaccounted for.
   std::size_t data_rows(const std::string& output)
   {
      std::size_t count = 0;
      std::size_t start = 0;
      while (start < output.size())
      {
         const auto end = output.find('\n', start);
         const auto line =
            output.substr(start, end == std::string::npos ? end : end - start);
         if (!line.empty() && line[0] != '#' && !line.starts_with("category\t"))
         {
            ++count;
         }
         if (end == std::string::npos)
         {
            break;
         }
         start = end + 1;
      }
      return count;
   }

   std::size_t regular_files(const std::filesystem::path& root)
   {
      std::size_t count = 0;
      for (const auto& entry :
           std::filesystem::recursive_directory_iterator(root))
      {
         count += entry.is_regular_file() ? 1 : 0;
      }
      return count;
   }
} // namespace

TEST_CASE("fdf-diff: help exits 0 and asks for two directories")
{
   const Scratch first { "diff-help-a" };
   const Scratch second { "diff-help-b" };
   const auto result = run_both(first, second, "--help");

   CHECK(result.status == 0);
   CHECK(result.out.find(
            "Usage: fdf-diff [options] <directory-A> <directory-B>") !=
         std::string::npos);

   // Owner ruling, 2026-12-22: every help spelling `fp` accepts works here
   // too, and every spelling prints the identical text.
   for (const char* flag : { "-h", "-help" })
   {
      const auto alt = run_both(first, second, flag);
      CHECK(alt.status == 0);
      CHECK(alt.out == result.out);
   }

   // The same day's second ruling (D26): "-?" is refused everywhere —
   // zsh expands it as a glob, so the spelling is untypable in practice.
   const auto rejected = run_both(first, second, "-?");
   CHECK(rejected.status == 1);
   CHECK(rejected.err.find("unknown option") != std::string::npos);
}

TEST_CASE("fdf-diff: the partition reports all three sides")
{
   const Scratch first { "diff-sides-a" };
   const Scratch second { "diff-sides-b" };
   first.write_bytes("same.bin", std::string(32, 's'));
   second.write_bytes("same.bin", std::string(32, 's'));
   first.write_bytes("deleted.bin", std::string(32, 'd'));
   second.write_bytes("added.bin", std::string(32, 'a'));

   const auto result = run_both(first, second);
   CHECK(result.status == 0);
   CHECK(result.out.starts_with("# tool=fdf-diff"));
   CHECK(result.out.find("both\t") != std::string::npos);
   CHECK(result.out.find("only-first\t") != std::string::npos);
   CHECK(result.out.find("only-second\t") != std::string::npos);
   CHECK(result.out.find("deleted.bin") != std::string::npos);
   CHECK(result.out.find("added.bin") != std::string::npos);
}

TEST_CASE("fdf-diff: every regular file is accounted for")
{
   const Scratch first { "diff-complete-a" };
   const Scratch second { "diff-complete-b" };
   first.write_bytes("same.bin", std::string(16, 'q'));
   second.write_bytes("same.bin", std::string(16, 'q'));
   first.write_bytes("lonelyA.bin", std::string(16, 'l'));
   second.write_bytes("lonelyB.bin", std::string(16, 'm'));
   second.write_bytes("pairB1.bin", std::string(16, 'p'));
   second.write_bytes("pairB2.bin", std::string(16, 'p'));

   // Unlike the other two tools, which report only what matched, this one must
   // account for everything: a file nothing matched is unique to one side,
   // which is exactly what a reorganisation leaves behind. One row per regular
   // file is the guarantee the audit depends on.
   const auto result = run_both(first, second);
   CHECK(result.status == 0);
   CHECK(data_rows(result.out) ==
         regular_files(first.root()) + regular_files(second.root()));
}

TEST_CASE("fdf-diff: each side is labelled and named in the header")
{
   const Scratch first { "diff-label-a" };
   const Scratch second { "diff-label-b" };
   first.write_bytes("same.bin", std::string(8, 'x'));
   second.write_bytes("same.bin", std::string(8, 'x'));

   const auto result = run_both(first, second);
   CHECK(result.out.find("# root=A path=") != std::string::npos);
   CHECK(result.out.find("# root=B path=") != std::string::npos);
   CHECK(result.out.find("\tA\t") != std::string::npos);
   CHECK(result.out.find("\tB\t") != std::string::npos);
}

TEST_CASE("fdf-diff: JSON reports each file's side")
{
   const Scratch first { "diff-json-a" };
   const Scratch second { "diff-json-b" };
   // All three sides, so the assertion below is about the format rather than
   // about a lucky tree: the first version of this test claimed "both" over a
   // pair of files that shared nothing.
   first.write_bytes("shared.bin", std::string(8, 'y'));
   second.write_bytes("shared.bin", std::string(8, 'y'));
   first.write_bytes("gone.bin", std::string(8, 'g'));
   second.write_bytes("new.bin", std::string(8, 'n'));

   const auto result = run_both(first, second, "--json");
   CHECK(result.status == 0);
   CHECK(result.out.starts_with("{"));
   CHECK(result.out.find("\"files\": [") != std::string::npos);
   CHECK(result.out.find("\"side\": \"both\"") != std::string::npos);
   CHECK(result.out.find("\"side\": \"only-first\"") != std::string::npos);
   CHECK(result.out.find("\"side\": \"only-second\"") != std::string::npos);
   CHECK(result.out.find("\"content_verified\":") != std::string::npos);
}

TEST_CASE("fdf-diff: an unwalkable root is an input error")
{
   const Scratch first { "diff-badroot-a" };
   const Scratch second { "diff-badroot-b" };
   first.write_bytes("same.bin", std::string(8, 'w'));

   const auto tool = fdf::testing::tool_path("FDF_DIFF_BIN", "build/fdf-diff");
   const std::string arguments =
      fdf::testing::shell_quote(first.root().string()) + " " +
      fdf::testing::shell_quote((first.root() / "nowhere").string());
   const auto result = fdf::testing::run_tool(
      tool, first.root(), arguments, fdf::testing::captures_for(first));

   CHECK(result.status == 2);
   // Owner review, 2026-12-23: the refusal names the bad root and spares
   // the good one.
   CHECK(result.err.find("root B") != std::string::npos);
   CHECK(result.err.find("does not exist") != std::string::npos);
   CHECK(result.err.find("root A") == std::string::npos);
}

TEST_CASE("fdf-diff: both missing roots are each named")
{
   const Scratch cwd { "diff-missing-both" };
   const auto tool = fdf::testing::tool_path("FDF_DIFF_BIN", "build/fdf-diff");
   const std::string arguments = fdf::testing::shell_quote("no-such-a") + " " +
                                 fdf::testing::shell_quote("no-such-b");
   const auto result = fdf::testing::run_tool(
      tool, cwd.root(), arguments, fdf::testing::captures_for(cwd));

   CHECK(result.status == 2);
   CHECK(result.err.find("root A 'no-such-a': does not exist") !=
         std::string::npos);
   CHECK(result.err.find("root B 'no-such-b': does not exist") !=
         std::string::npos);
}

#ifdef FDF_TESTS_HAVE_POSIX_PERMISSIONS
TEST_CASE("fdf-diff: an unreadable directory is listed, not merely counted")
{
   // Owner ruling, 2026-12-24 (G1/G2); the full story is in the matching
   // case of dupes_cli_test.cpp.
   if (geteuid() == 0)
   {
      SKIP("root ignores permission bits, so nothing would be unreadable");
   }
   const Scratch outer { "diff-unreadable" };
   outer.write_bytes("a.bin", std::string(8, 'a'));
   outer.write("denied/inside.bin", 8);
   const Scratch other { "diff-unreadable-b" };
   other.write_bytes("a.bin", std::string(8, 'a'));
   chmod((outer.root() / "denied").c_str(), 0);

   const auto tool = fdf::testing::tool_path("FDF_DIFF_BIN", "build/fdf-diff");
   const auto result = fdf::testing::run_tool(
      tool,
      outer.root(),
      "--json " + fdf::testing::shell_quote(outer.root().string()) + " " +
         fdf::testing::shell_quote(other.root().string()),
      fdf::testing::captures_for(outer));

   chmod((outer.root() / "denied").c_str(), 0755);

   CHECK(result.status == 0);
   CHECK(result.err.find("unreadable directory") != std::string::npos);
   CHECK(result.out.find("\"unreadable_directories\": [") != std::string::npos);
   CHECK(result.out.find("denied") != std::string::npos);
}
#endif

TEST_CASE("fdf-diff: --null under --json is reported redundant, and a "
          "symlink root is named as a link")
{
   // Owner rulings, 2026-12-24 (Q2, Q3); the full story is in the matching
   // cases of dupes_cli_test.cpp.
   const Scratch outer { "diff-notes" };
   outer.write_bytes("a.bin", std::string(8, 'a'));
   const Scratch other { "diff-notes-b" };
   const auto tool = fdf::testing::tool_path("FDF_DIFF_BIN", "build/fdf-diff");
   const auto a = fdf::testing::shell_quote(outer.root().string());
   const auto b = fdf::testing::shell_quote(other.root().string());

   const auto both = fdf::testing::run_tool(tool,
                                            outer.root(),
                                            "--json --null " + a + " " + b,
                                            fdf::testing::captures_for(outer));
   CHECK(both.status == 0);
   CHECK(both.out.starts_with("{"));
   CHECK(both.err.find("note: '--null' is redundant with '--json'") !=
         std::string::npos);

   const auto help = fdf::testing::run_tool(
      tool, outer.root(), "--help", fdf::testing::captures_for(outer));
   CHECK(help.out.find("redundant with --json") != std::string::npos);

   // Q3: a link given as a root is named as a link, not merely "not a
   // directory" — the two-root message keeps its root naming. The link
   // points at the UNRELATED scratch on purpose: a link to root A itself
   // is the D27 "same directory" refusal, which fires first and is a
   // different contract (pinned by the D27 cases).
   const auto link =
      other.root().parent_path() / (other.root().filename().string() + "-link");
   std::error_code ec {};
   std::filesystem::create_directory_symlink(other.root(), link, ec);
   if (!ec)
   {
      const auto linked = fdf::testing::run_tool(
         tool,
         outer.root(),
         a + " " + fdf::testing::shell_quote(link.string()),
         fdf::testing::captures_for(outer));
      CHECK(linked.status == 2);
      CHECK(linked.err.find("root B") != std::string::npos);
      CHECK(linked.err.find("is a symbolic link; links are not followed") !=
            std::string::npos);
      std::filesystem::remove(link, ec);
   }
}

TEST_CASE("fdf-diff: the version line is exact, and a missing option value "
          "is named")
{
   // DIF-004 and one row of its value contracts: each tool carries its own
   // parser copy, so each pins its own version line.
   const Scratch scratch { "diff-version" };
   const auto tool = fdf::testing::tool_path("FDF_DIFF_BIN", "build/fdf-diff");

   const auto version = fdf::testing::run_tool(
      tool, scratch.root(), "--version", fdf::testing::captures_for(scratch));
   CHECK(version.status == 0);
   CHECK(version.out == "fdf-diff 0.2.0\n");

   const auto sort_missing = fdf::testing::run_tool(
      tool, scratch.root(), "--sort", fdf::testing::captures_for(scratch));
   CHECK(sort_missing.status == 1);
   CHECK(sort_missing.err.find("--sort needs a value") != std::string::npos);
}

TEST_CASE("fdf-diff: help wins wherever it appears, and the ignored words "
          "are named")
{
   // Owner ruling, 2026-12-24 (Q1): fp's D24 adopted suite-wide; see the
   // matching case in dupes_cli_test.cpp for the full story.
   const Scratch scratch { "diff-help-wins" };
   const auto tool = fdf::testing::tool_path("FDF_DIFF_BIN", "build/fdf-diff");
   const auto run_with = [&](const std::string& arguments)
   {
      return fdf::testing::run_tool(
         tool, scratch.root(), arguments, fdf::testing::captures_for(scratch));
   };

   const auto plain = run_with("--help");
   CHECK(plain.status == 0);
   CHECK(plain.err.empty());

   const auto before = run_with("--help --nonsense .");
   CHECK(before.status == 0);
   CHECK(before.out == plain.out);
   CHECK(before.err.find(
            "note: ignored '--nonsense', '.' - help takes precedence") !=
         std::string::npos);

   const auto version = run_with("--version --help");
   CHECK(version.status == 0);
   CHECK(version.out == plain.out);
   CHECK(
      version.err.find("note: ignored '--version' - help takes precedence") !=
      std::string::npos);
}

TEST_CASE("fdf-diff: diagnostic messages name the whole value, and the tool "
          "once")
{
   // The two message defects fixed 2026-12-24 across all three tools; see
   // the matching case in dupes_cli_test.cpp for the full story.
   const Scratch outer { "diff-messages" };
   outer.write_bytes("a.bin", std::string(8, 'a'));
   const Scratch other { "diff-messages-b" };

   const auto tool = fdf::testing::tool_path("FDF_DIFF_BIN", "build/fdf-diff");
   const auto probe = fdf::testing::run_tool(
      tool,
      outer.root(),
      "--head-probe=abc " + fdf::testing::shell_quote(outer.root().string()) +
         " " + fdf::testing::shell_quote(other.root().string()),
      fdf::testing::captures_for(outer));
   CHECK(probe.status == 1);
   CHECK(probe.err.find("'abc' is not a byte count") != std::string::npos);

   const auto extra = fdf::testing::run_tool(
      tool,
      outer.root(),
      fdf::testing::shell_quote(outer.root().string()) + " " +
         fdf::testing::shell_quote(other.root().string()) + " extra",
      fdf::testing::captures_for(outer));
   CHECK(extra.status == 1);
   CHECK(extra.err.find("takes exactly two directories; 'extra' is extra") !=
         std::string::npos);
   CHECK(extra.err.find("fdf-diff: fdf-diff") == std::string::npos);

   // The two operand rulings adopted from fp on 2026-12-24 (T014, T015).
   const auto empty = fdf::testing::run_tool(
      tool,
      outer.root(),
      "'' " + fdf::testing::shell_quote(other.root().string()),
      fdf::testing::captures_for(outer));
   CHECK(empty.status == 1);
   CHECK(empty.err.find("unexpected empty operand") != std::string::npos);

   const auto dash = fdf::testing::run_tool(
      tool, outer.root(), "-", fdf::testing::captures_for(outer));
   CHECK(dash.status == 1);
   CHECK(dash.err.find("standard input is not supported") != std::string::npos);
}

TEST_CASE("fdf-diff: a root inside the other root is refused")
{
   // Owner ruling, 2026-12-24: with nested roots every file under the
   // inner root lands in the partition as "on both sides", and the
   // per-side totals stop adding up to the files that exist. The pair is
   // refused before any analysis.
   const Scratch outer { "diff-nested-a" };
   outer.write_bytes("sub/inner.bin", std::string(32, 'i'));
   outer.write_bytes("outer.bin", std::string(32, 'o'));

   const auto tool = fdf::testing::tool_path("FDF_DIFF_BIN", "build/fdf-diff");
   const auto nested = fdf::testing::run_tool(
      tool,
      outer.root(),
      fdf::testing::shell_quote(outer.root().string()) + " " +
         fdf::testing::shell_quote((outer.root() / "sub").string()),
      fdf::testing::captures_for(outer));
   CHECK(nested.status == 2);
   CHECK(nested.out.empty());
   CHECK(nested.err.find("root B") != std::string::npos);
   CHECK(nested.err.find("is inside root A") != std::string::npos);
   CHECK(nested.err.find("refusing") != std::string::npos);

   const auto reversed = fdf::testing::run_tool(
      tool,
      outer.root(),
      fdf::testing::shell_quote((outer.root() / "sub").string()) + " " +
         fdf::testing::shell_quote(outer.root().string()),
      fdf::testing::captures_for(outer));
   CHECK(reversed.status == 2);
   CHECK(reversed.err.find("root A") != std::string::npos);
   CHECK(reversed.err.find("is inside root B") != std::string::npos);
}

TEST_CASE("fdf-diff: the same directory twice is refused")
{
   const Scratch scratch { "diff-identical" };
   scratch.write_bytes("only.bin", std::string(16, 'z'));

   const auto tool = fdf::testing::tool_path("FDF_DIFF_BIN", "build/fdf-diff");
   const auto quoted = fdf::testing::shell_quote(scratch.root().string());
   const auto result =
      fdf::testing::run_tool(tool,
                             scratch.root(),
                             quoted + " " + quoted,
                             fdf::testing::captures_for(scratch));
   CHECK(result.status == 2);
   CHECK(result.out.empty());
   CHECK(result.err.find("same directory") != std::string::npos);
}

TEST_CASE("fdf-diff: neither tree is changed")
{
   const Scratch first { "diff-readonly-a" };
   const Scratch second { "diff-readonly-b" };
   first.write_bytes("same.bin", std::string(24, 'v'));
   second.write_bytes("same.bin", std::string(24, 'v'));
   first.write_bytes("keep.bin", std::string(24, 'k'));

   const auto before_first = fdf::testing::snapshot_of(first.root());
   const auto before_second = fdf::testing::snapshot_of(second.root());
   const auto result = run_both(first, second);
   CHECK(result.status == 0);
   CHECK(fdf::testing::snapshot_of(first.root()) == before_first);
   CHECK(fdf::testing::snapshot_of(second.root()) == before_second);
}

TEST_CASE(
   "fdf-diff: a missing argument gives the synopsis and a hint, not the manual")
{
   const Scratch first { "diff-error-a" };
   const auto tool = fdf::testing::tool_path("FDF_DIFF_BIN", "build/fdf-diff");
   const auto result = fdf::testing::run_tool(
      tool, first.root(), "", fdf::testing::captures_for(first));

   CHECK(result.status == 1);
   CHECK(result.out.empty());
   CHECK(result.err.find("no first directory given") != std::string::npos);
   CHECK(result.err.find("Usage: fdf-diff") != std::string::npos);
   CHECK(result.err.find("--help") != std::string::npos);
   CHECK(result.err.find("--json") == std::string::npos);
   CHECK(result.err.find("Exit codes") == std::string::npos);
}
