// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file render_test.cpp
 * @brief Tests for §8's output contract: escaping, the null form, JSON, and
 * byte-identical output.
 */
#include <fdf/render.hpp>
#include <fdf/scan.hpp>

#include "scratch.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <string>

namespace
{
   /// The owning result: `Scan` keeps the walk, the funnel and the
   /// classification alive together, so the report rendered below cannot
   /// outlive the entries it points into.
   fdf::Scan scan_for(const fdf::testing::Scratch& scratch)
   {
      return fdf::scan({ scratch.root() });
   }

   std::size_t count_lines_having(const std::string& text, char needle)
   {
      std::size_t n = 0;
      std::size_t start = 0;
      while (start < text.size())
      {
         const auto end = text.find(needle, start);
         if (end == std::string::npos)
         {
            break;
         }
         ++n;
         start = end + 1;
      }
      return n;
   }

   /// True when @p text contains a run of at least @p length characters that
   /// are all lowercase hexadecimal — the shape a digest has in this
   /// project's output. Used to prove the text report no longer carries one.
   bool has_hex_run_of(const std::string& text, std::size_t length)
   {
      std::size_t run = 0;
      for (const char c : text)
      {
         const bool hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
         run = hex ? run + 1 : 0;
         if (run >= length)
         {
            return true;
         }
      }
      return false;
   }
} // namespace

TEST_CASE("TSV output carries §8's header and one row per file")
{
   const fdf::testing::Scratch scratch { "render-tsv" };
   scratch.write_bytes("a.bin", std::string(64, 'a'));
   scratch.write_bytes("b.bin", std::string(64, 'a'));

   const auto scan_result = scan_for(scratch);
   const auto text = fdf::render(scan_result.classified());

   CHECK(text.starts_with(
      "# tool=fdf-dupes version=0.2.0 as_of= incomplete=false\n"));
   CHECK(text.find("# empty_files=0\n") != std::string::npos);
   CHECK(text.find("category\tsize\tpath\n") != std::string::npos);

   // One row per file, both in the same group. Owner ruling, 2026-12-21: the
   // text report carries NO digest column (a 64-character hex string wrapped
   // every line in an 80-column terminal); each row starts with its group
   // marker, and the first group's marker is "- ".
   const auto rows = count_lines_having(text, '\n') - 3;
   CHECK(rows == 2);
   CHECK(text.find("- duplicate\t") != std::string::npos);
   CHECK(text.find("* ") == std::string::npos); // one group, one marker
   // No digest anywhere in the text report: no run of 32 or more hex
   // characters survives (a full digest is 64; paths here are short).
   CHECK(!has_hex_run_of(text, 32));
}

TEST_CASE("group markers alternate and a blank line separates groups")
{
   const fdf::testing::Scratch scratch { "render-markers" };
   // Two distinct content groups, two copies each (owner ruling, 2026-12-21):
   // "- " group, blank line, "* " group.
   scratch.write_bytes("pair1-a.bin", std::string(64, 'a'));
   scratch.write_bytes("pair1-b.bin", std::string(64, 'a'));
   scratch.write_bytes("pair2-a.bin", std::string(64, 'b'));
   scratch.write_bytes("pair2-b.bin", std::string(64, 'b'));

   const auto scan_result = scan_for(scratch);
   const auto text = fdf::render(scan_result.classified());

   // First group: its marker directly after the column header, no leading
   // blank line.
   CHECK(text.find("path\n- duplicate\t") != std::string::npos);
   // Second group: preceded by a blank line and marked with the other glyph.
   CHECK(text.find("\n\n* duplicate\t") != std::string::npos);
   // The reverse never occurs: a "- " group after the first would mean the
   // alternation broke.
   CHECK(text.find("\n\n- duplicate\t") == std::string::npos);
}

TEST_CASE("the null form carries no markers and no blank lines")
{
   const fdf::testing::Scratch scratch { "render-null-plain" };
   scratch.write_bytes("pair1-a.bin", std::string(64, 'a'));
   scratch.write_bytes("pair1-b.bin", std::string(64, 'a'));
   scratch.write_bytes("pair2-a.bin", std::string(64, 'b'));
   scratch.write_bytes("pair2-b.bin", std::string(64, 'b'));

   fdf::RenderOptions options {};
   options.null_terminated = true;
   const auto scan_result = scan_for(scratch);
   const auto text = fdf::render(scan_result.classified(), options);

   // Machine mode stays machine: no glyph, no blank line, NUL terminator.
   CHECK(text.find("- ") == std::string::npos);
   CHECK(text.find("* ") == std::string::npos);
   CHECK(text.find("\n\n") == std::string::npos);
   CHECK(text.back() == '\0');
}

TEST_CASE("a path containing a tab or a newline is escaped, not split")
{
   const fdf::testing::Scratch scratch { "render-escape" };
   scratch.write_bytes("first\tname.bin", std::string(32, 'a'));
   scratch.write_bytes("second\tname.bin", std::string(32, 'a'));

   // The escape is only testable through a file whose name really contains a
   // tab, and Windows refuses that: the C runtime replaces the tab with a
   // space at creation (measured 2026-12-19), so both writes above land on
   // one file named "first name.bin" and the scan finds no duplicate pair.
   // Where the platform cannot make the premise true, the case skips — the
   // escape function itself stays covered by the unit-level contract in §8
   // and by the null-form case below, which needs no exotic name.
   const auto probe = scan_for(scratch);
   if (probe.classified().duplicates.empty())
   {
      SKIP("this platform cannot create file names containing a tab");
   }

   const auto scan_result = scan_for(scratch);
   const auto text = fdf::render(scan_result.classified());

   // The escape appears literally, so a reader sees it and a parser can undo
   // it; the raw tab does not appear inside the name, which would make the row
   // have five fields instead of four.
   CHECK(text.find("first\\tname.bin") != std::string::npos);
   CHECK(text.find("second\\tname.bin") != std::string::npos);
   std::size_t data_lines = 0;
   std::size_t start = 0;
   while ((start = text.find('\n', start)) != std::string::npos)
   {
      const auto next = text.find('\n', start + 1);
      const auto line = text.substr(start + 1, next - start - 1);
      if (line.starts_with("- duplicate\t"))
      {
         ++data_lines;
         // marker+category, size, path — two tabs; the digest column is gone
         // (owner ruling, 2026-12-21).
         CHECK(std::count(line.begin(), line.end(), '\t') == 2);
      }
      if (next == std::string::npos)
      {
         break;
      }
      start = next;
   }
   CHECK(data_lines == 2);
}

TEST_CASE("the null form keeps bytes exact and ends records with NUL")
{
   const fdf::testing::Scratch scratch { "render-null" };
   scratch.write_bytes("first\tname.bin", std::string(32, 'a'));
   scratch.write_bytes("second\tname.bin", std::string(32, 'a'));

   // Same platform limit as the escape case above: Windows turns the tab in
   // a file name into a space at creation, so the duplicate pair the null
   // form is meant to render does not exist there.
   const auto probe = scan_for(scratch);
   if (probe.classified().duplicates.empty())
   {
      SKIP("this platform cannot create file names containing a tab");
   }

   fdf::RenderOptions options {};
   options.null_terminated = true;
   const auto scan_result = scan_for(scratch);
   const auto text = fdf::render(scan_result.classified(), options);

   // No escaping in this form: the tab survives, and the record ends with a NUL
   // instead.
   CHECK(text.find("first\tname.bin") != std::string::npos);
   CHECK(text.find("first\\tname.bin") == std::string::npos);
   CHECK(text.back() == '\0');
}

TEST_CASE("empty files are reported as a count and produce no rows")
{
   const fdf::testing::Scratch scratch { "render-empty" };
   scratch.write_bytes("e1.bin", std::string(0, 'a'));
   scratch.write_bytes("e2.bin", std::string(0, 'a'));

   const auto scan_result = scan_for(scratch);
   const auto text = fdf::render(scan_result.classified());
   CHECK(text.find("# empty_files=2\n") != std::string::npos);
   CHECK(text.find("duplicate\t") == std::string::npos);
}

TEST_CASE("an incomplete run says so, and names where it stopped")
{
   const fdf::testing::Scratch scratch { "render-partial" };
   scratch.write_bytes("a.bin", std::string(16, 'a'));
   scratch.write_bytes("b.bin", std::string(16, 'a'));

   fdf::RenderOptions options {};
   options.incomplete = true;
   options.stopped_at = "/somewhere/big/file.bin";
   options.as_of = "2026-12-15T12:00:00+01:00";
   const auto scan_result = scan_for(scratch);
   const auto text = fdf::render(scan_result.classified(), options);

   CHECK(text.find("incomplete=true") != std::string::npos);
   CHECK(text.find("# stopped_at=/somewhere/big/file.bin\n") !=
         std::string::npos);
}

TEST_CASE("the header's path values carry real separators, not escaped ones")
{
   // AGENTS.md open task 10 (reported 2026-12-24, fixed 2026-12-25, D33):
   // the `#` lines are comments, not TSV fields, so §8's convention — which
   // stays for the rows — must not double a Windows path's backslashes in
   // the header. A synthetic root keeps the pin platform-independent.
   const fdf::testing::Scratch scratch { "render-header-sep" };
   scratch.write_bytes("a.bin", std::string(16, 'a'));

   fdf::RenderOptions options {};
   options.roots = { fdf::RootLabel { "A", "C:\\temp\\MixedCase" } };
   const auto scan_result = scan_for(scratch);
   const auto text = fdf::render(scan_result.classified(), options);

   CHECK(text.find("# root=A path=C:\\temp\\MixedCase\n") != std::string::npos);
   CHECK(text.find("path=C:\\\\temp") == std::string::npos);
}

TEST_CASE("JSON escapes what JSON must escape, and passes valid UTF-8 through")
{
#ifdef _WIN32
   // D34: a Windows file name cannot contain a backslash, so one passes
   // through; the control characters are still escaped.
   CHECK(fdf::escape_tsv_field("a\tb\nc\\d\re") == "a\\tb\\nc\\d\\re");
#else
   // The POSIX expectation lost one backslash pair when this check was
   // split into the #ifdef branches (a9b11a3): a raw "\n" here is not
   // the two-character escape escape_tsv_field produces. The value the
   // function has always produced on POSIX — and the pre-split test
   // pinned — is restored; D34 changed the Windows behaviour only.
   CHECK(fdf::escape_tsv_field("a\tb\nc\\d\re") == "a\\tb\\nc\\\\d\\re");
#endif

   const fdf::testing::Scratch scratch { "render-json" };
   scratch.write_bytes("quote\"name.bin", std::string(32, 'a'));
   scratch.write_bytes(std::string("umlaut-ünïcode.bin"), std::string(32, 'a'));
   // A third, plainly-named twin: a duplicate group needs two members, and
   // on platforms that refuse one of the exotic names below (measured
   // 2026-12-19: the MinGW CRT silently drops a file whose name contains a
   // quote) the remaining member would stand alone and no group would form.
   // This file keeps the group alive everywhere, so the checks that do not
   // depend on an exotic name run on every platform.
   scratch.write_bytes("twin.bin", std::string(32, 'a'));

   // Each exotic-name check runs only where the platform actually created
   // the file: the quote in a name is refused by the MinGW CRT (the stream
   // reports success and no file appears), and a name the platform never
   // made cannot appear in any report.
   const bool quote_file_exists =
      std::filesystem::exists(scratch.root() / "quote\"name.bin");
   const bool umlaut_file_exists =
      std::filesystem::exists(scratch.root() / "umlaut-ünïcode.bin");

   fdf::RenderOptions options {};
   options.format = fdf::Format::Json;
   const auto scan_result = scan_for(scratch);
   const auto text = fdf::render(scan_result.classified(), options);

   CHECK(text.find("\"tool\": \"fdf-dupes\"") != std::string::npos);
   CHECK(text.find("\"groups\": [") != std::string::npos);
   if (quote_file_exists)
   {
      CHECK(text.find("\\\"name.bin") != std::string::npos);
   }
   // Valid UTF-8 survives verbatim; only invalid bytes would become \uXXXX.
   if (umlaut_file_exists)
   {
      CHECK(text.find("ünïcode.bin") != std::string::npos);
   }
}

TEST_CASE("the same result renders to identical bytes twice")
{
   const fdf::testing::Scratch scratch { "render-determinism" };
   scratch.write_bytes("a.bin", std::string(48, 'a'));
   scratch.write_bytes("b.bin", std::string(48, 'a'));
   scratch.write_bytes("c.bin", std::string(48, 'c'));
   scratch.write_bytes("d.bin", std::string(48, 'c'));

   const auto scan_result = scan_for(scratch);
   const auto report = scan_result.classified();
   const fdf::RenderOptions options {};
   CHECK(fdf::render(report, options) == fdf::render(report, options));

   fdf::RenderOptions json {};
   json.format = fdf::Format::Json;
   CHECK(fdf::render(report, json) == fdf::render(report, json));
}
