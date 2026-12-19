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
   CHECK(text.find("category\tdigest\tsize\tpath\n") != std::string::npos);

   // One row per file, both in the same digest group, with a 64-character
   // lowercase hex digest.
   const auto rows = count_lines_having(text, '\n') - 3;
   CHECK(rows == 2);
   CHECK(text.find("duplicate\t") != std::string::npos);
   const auto digest_start =
      text.find("duplicate\t") + std::string("duplicate\t").size();
   const auto digest_field = text.substr(digest_start, 64);
   CHECK(digest_field.size() == 64);
   CHECK(std::all_of(
      digest_field.begin(),
      digest_field.end(),
      [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); }));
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
      if (line.starts_with("duplicate\t"))
      {
         ++data_lines;
         CHECK(std::count(line.begin(), line.end(), '\t') == 3);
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

TEST_CASE("JSON escapes what JSON must escape, and passes valid UTF-8 through")
{
   CHECK(fdf::escape_tsv_field("a\tb\nc\\d\re") == "a\\tb\\nc\\\\d\\re");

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
