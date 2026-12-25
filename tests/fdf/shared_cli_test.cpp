// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file shared_cli_test.cpp
 * @brief Integration tests for `fdf-shared` — the two-root tool (§2).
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
   using fdf::testing::Scratch;

   RunResult run_both(const Scratch& first,
                      const Scratch& second,
                      const std::string& extra = {})
   {
      const auto tool =
         fdf::testing::tool_path("FDF_SHARED_BIN", "build/fdf-shared");
      const std::string arguments =
         extra + " " + fdf::testing::shell_quote(first.root().string()) + " " +
         fdf::testing::shell_quote(second.root().string());
      return fdf::testing::run_tool(
         tool, first.root(), arguments, fdf::testing::captures_for(first));
   }

   std::vector<std::string> snapshot(const std::filesystem::path& root)
   {
      std::vector<std::string> names {};
      for (const auto& entry :
           std::filesystem::recursive_directory_iterator(root))
      {
         names.push_back(
            entry.path().filename().string() + ":" +
            std::to_string(entry.is_regular_file() ?
                              std::filesystem::file_size(entry.path()) :
                              0));
      }
      std::sort(names.begin(), names.end());
      return names;
   }
} // namespace

TEST_CASE("help exits 0 and asks for two directories")
{
   const Scratch first { "shared-help" };
   const Scratch second { "shared-help-b" };
   const auto result = run_both(first, second, "--help");

   CHECK(result.status == 0);
   CHECK(result.out.find(
            "Usage: fdf-shared [options] <directory-A> <directory-B>") !=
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

TEST_CASE("one directory alone is a usage error")
{
   const Scratch first { "shared-onearg" };
   const Scratch second { "shared-onearg-b" };
   const auto tool =
      fdf::testing::tool_path("FDF_SHARED_BIN", "build/fdf-shared");
   const auto result =
      fdf::testing::run_tool(tool,
                             first.root(),
                             fdf::testing::shell_quote(first.root().string()),
                             fdf::testing::captures_for(first));

   CHECK(result.status == 1);
   CHECK(result.err.find("no second directory given") != std::string::npos);
}

TEST_CASE("only content present on both sides is reported")
{
   const Scratch first { "shared-tsv-a" };
   const Scratch second { "shared-tsv-b" };
   // Shared between the two roots: the only thing this tool should report.
   first.write_bytes("same.bin", std::string(64, 'x'));
   second.write_bytes("same.bin", std::string(64, 'x'));
   // A duplicate *inside* the first root, and files unique to each: not what
   // was asked for.
   first.write_bytes("dupA1.bin", std::string(64, 'y'));
   first.write_bytes("dupA2.bin", std::string(64, 'y'));
   second.write_bytes("onlyB.bin", std::string(64, 'z'));

   const auto result = run_both(first, second);
   CHECK(result.status == 0);
   CHECK(result.out.starts_with("# tool=fdf-shared"));
   CHECK(result.out.find("same.bin") != std::string::npos);
   CHECK(result.out.find("dupA1.bin") == std::string::npos);
   CHECK(result.out.find("dupA2.bin") == std::string::npos);
   CHECK(result.out.find("onlyB.bin") == std::string::npos);
}

TEST_CASE("each side is labelled, in the header and in the rows")
{
   const Scratch first { "shared-label-a" };
   const Scratch second { "shared-label-b" };
   first.write_bytes("same.bin", std::string(32, 'q'));
   second.write_bytes("same.bin", std::string(32, 'q'));

   const auto result = run_both(first, second);
   CHECK(result.out.find("# root=A path=") != std::string::npos);
   CHECK(result.out.find("# root=B path=") != std::string::npos);
   // Owner ruling, 2026-12-21: the text report has no digest column; rows
   // carry the group marker instead (render_test.cpp pins the markers).
   CHECK(result.out.find("category\tsize\troot\tpath\n") != std::string::npos);
   CHECK(result.out.find("\tA\t") != std::string::npos);
   CHECK(result.out.find("\tB\t") != std::string::npos);
}

TEST_CASE("JSON carries the roots and which side each member is on")
{
   const Scratch first { "shared-json-a" };
   const Scratch second { "shared-json-b" };
   first.write_bytes("same.bin", std::string(16, 'w'));
   second.write_bytes("same.bin", std::string(16, 'w'));

   const auto result = run_both(first, second, "--json");
   CHECK(result.status == 0);
   CHECK(result.out.find("\"roots\": [") != std::string::npos);
   CHECK(result.out.find("\"name\": \"A\"") != std::string::npos);
   CHECK(result.out.find("\"root\": \"A\"") != std::string::npos);
   CHECK(result.out.find("\"root\": \"B\"") != std::string::npos);
}

TEST_CASE("a root that cannot be walked is an input error")
{
   const Scratch first { "shared-badroot-a" };
   const Scratch second { "shared-badroot-b" };
   first.write_bytes("same.bin", std::string(16, 't'));

   const auto tool =
      fdf::testing::tool_path("FDF_SHARED_BIN", "build/fdf-shared");
   const std::string arguments =
      fdf::testing::shell_quote(first.root().string()) + " " +
      fdf::testing::shell_quote((first.root() / "nowhere").string());
   const auto result = fdf::testing::run_tool(
      tool, first.root(), arguments, fdf::testing::captures_for(first));

   CHECK(result.status == 2);
   // Owner review, 2026-12-23: the refusal must name the bad root — here
   // B is missing, A walked fine and must NOT be blamed.
   CHECK(result.err.find("root B") != std::string::npos);
   CHECK(result.err.find("does not exist") != std::string::npos);
   CHECK(result.err.find("root A") == std::string::npos);
   static_cast<void>(second);
}

#ifdef FDF_TESTS_HAVE_POSIX_PERMISSIONS
TEST_CASE("fdf-shared: an unreadable directory is listed, not merely counted")
{
   // Owner ruling, 2026-12-24 (G1/G2); the full story is in the matching
   // case of dupes_cli_test.cpp.
   if (geteuid() == 0)
   {
      SKIP("root ignores permission bits, so nothing would be unreadable");
   }
   const Scratch outer { "shared-unreadable" };
   outer.write_bytes("a.bin", std::string(8, 'a'));
   outer.write("denied/inside.bin", 8);
   const Scratch other { "shared-unreadable-b" };
   other.write_bytes("a.bin", std::string(8, 'a'));
   chmod((outer.root() / "denied").c_str(), 0);

   const auto tool =
      fdf::testing::tool_path("FDF_SHARED_BIN", "build/fdf-shared");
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

TEST_CASE("fdf-shared: --null under --json is reported redundant, and a "
          "symlink root is named as a link")
{
   // Owner rulings, 2026-12-24 (Q2, Q3); the full story is in the matching
   // cases of dupes_cli_test.cpp.
   const Scratch outer { "shared-notes" };
   outer.write_bytes("a.bin", std::string(8, 'a'));
   const Scratch other { "shared-notes-b" };
   const auto tool =
      fdf::testing::tool_path("FDF_SHARED_BIN", "build/fdf-shared");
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

TEST_CASE("fdf-shared: the version line is exact, and a missing option value "
          "is named")
{
   // SHR-004 and one row of SHR-016: the version is a fixed product line;
   // the value contracts are the dupes matrix's, pinned here too because
   // each tool carries its own parser copy.
   const Scratch scratch { "shared-version" };
   const auto tool =
      fdf::testing::tool_path("FDF_SHARED_BIN", "build/fdf-shared");

   const auto version = fdf::testing::run_tool(
      tool, scratch.root(), "--version", fdf::testing::captures_for(scratch));
   CHECK(version.status == 0);
   CHECK(version.out == "fdf-shared 0.3.0\n");

   const auto sort_missing = fdf::testing::run_tool(
      tool, scratch.root(), "--sort", fdf::testing::captures_for(scratch));
   CHECK(sort_missing.status == 1);
   CHECK(sort_missing.err.find("--sort needs a value") != std::string::npos);
}

TEST_CASE("fdf-shared: help wins wherever it appears, and the ignored words "
          "are named")
{
   // Owner ruling, 2026-12-24 (Q1): fp's D24 adopted suite-wide; see the
   // matching case in dupes_cli_test.cpp for the full story.
   const Scratch scratch { "shared-help-wins" };
   const auto tool =
      fdf::testing::tool_path("FDF_SHARED_BIN", "build/fdf-shared");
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

TEST_CASE("fdf-shared: diagnostic messages name the whole value, and the "
          "tool once")
{
   // The two message defects fixed 2026-12-24 across all three tools; see
   // the matching case in dupes_cli_test.cpp for the full story.
   const Scratch outer { "shared-messages" };
   outer.write_bytes("a.bin", std::string(8, 'a'));
   const Scratch other { "shared-messages-b" };

   const auto tool =
      fdf::testing::tool_path("FDF_SHARED_BIN", "build/fdf-shared");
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
   CHECK(extra.err.find("fdf-shared: fdf-shared") == std::string::npos);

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

TEST_CASE("fdf-shared: a root inside the other root is refused")
{
   // Owner report, 2026-12-24: 'fdf-shared . sub' listed every file under
   // 'sub' as a duplicate — one physical file, visited once per root. A
   // reader could conclude the files were safe to delete; they are not.
   const Scratch outer { "shared-nested-a" };
   outer.write_bytes("sub/inner.bin", std::string(32, 'i'));
   outer.write_bytes("outer.bin", std::string(32, 'o'));

   const auto tool =
      fdf::testing::tool_path("FDF_SHARED_BIN", "build/fdf-shared");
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

   // The same pair the other way round must be refused just as precisely.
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

TEST_CASE("fdf-shared: the same directory twice is refused")
{
   const Scratch scratch { "shared-identical" };
   scratch.write_bytes("only.bin", std::string(16, 'z'));

   const auto tool =
      fdf::testing::tool_path("FDF_SHARED_BIN", "build/fdf-shared");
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

TEST_CASE("nothing on either side is changed")
{
   const Scratch first { "shared-readonly-a" };
   const Scratch second { "shared-readonly-b" };
   first.write_bytes("same.bin", std::string(48, 'e'));
   second.write_bytes("same.bin", std::string(48, 'e'));
   first.write_bytes("onlyA.bin", std::string(48, 'r'));

   const auto before_first = snapshot(first.root());
   const auto before_second = snapshot(second.root());
   const auto result = run_both(first, second);
   CHECK(result.status == 0);
   CHECK(snapshot(first.root()) == before_first);
   CHECK(snapshot(second.root()) == before_second);
}

TEST_CASE("fdf-shared: a missing argument gives the synopsis and a hint, not "
          "the manual")
{
   const Scratch first { "shared-error-a" };
   const auto tool =
      fdf::testing::tool_path("FDF_SHARED_BIN", "build/fdf-shared");
   const auto result = fdf::testing::run_tool(
      tool, first.root(), "", fdf::testing::captures_for(first));

   CHECK(result.status == 1);
   CHECK(result.out.empty());
   CHECK(result.err.find("no first directory given") != std::string::npos);
   CHECK(result.err.find("Usage: fdf-shared") != std::string::npos);
   CHECK(result.err.find("--help") != std::string::npos);
   CHECK(result.err.find("--json") == std::string::npos);
   CHECK(result.err.find("Exit codes") == std::string::npos);
}
