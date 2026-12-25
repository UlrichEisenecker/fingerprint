// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file head_probe_test.cpp
 * @brief The `--head-probe` flag: it may change what a run costs, never what it
 * concludes.
 */
#include "cli_runner.hpp"
#include "scratch.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>

namespace
{
   using fdf::testing::RunResult;
   using fdf::testing::Scratch;

   RunResult run(const Scratch& scratch, const std::string& arguments)
   {
      return fdf::testing::run_tool(
         fdf::testing::tool_path("FDF_DUPES_BIN", "build/fdf-dupes"),
         scratch.root(),
         arguments,
         fdf::testing::captures_for(scratch));
   }

   /// The report without its header, so runs that differ only in when they ran
   /// can be compared.
   std::string body_of(const std::string& output)
   {
      std::string body {};
      std::size_t start = 0;
      while (start < output.size() && output[start] == '#')
      {
         const auto end = output.find('\n', start);
         start = (end == std::string::npos) ? output.size() : end + 1;
      }
      body = output.substr(start);
      return body;
   }
} // namespace

TEST_CASE("the window a run used is recorded in the header, default included")
{
   const Scratch scratch { "probe-recorded" };
   scratch.write_bytes("a.bin", std::string(64, 'a'));
   scratch.write_bytes("b.bin", std::string(64, 'a'));

   const auto result = run(scratch, "--head-probe=512K .");
   CHECK(result.status == 0);
   CHECK(result.out.find("head_probe=524288\n") != std::string::npos);

   // Recorded even when not asked for. The window is a cost parameter, and a
   // run that omits it cannot be compared with one that has it — so every run
   // states it, the same way it states `incomplete`.
   const auto without = run(scratch, ".");
   CHECK(without.out.find("head_probe=4194304\n") != std::string::npos);
}

TEST_CASE("a smaller window changes the cost, never the answer")
{
   const Scratch scratch { "probe-invariant" };
   scratch.write_bytes("same-1.bin", std::string(4096, 's'));
   scratch.write_bytes("same-2.bin", std::string(4096, 's'));
   scratch.write_bytes("unique.bin", std::string(4096, 'u'));
   scratch.write_bytes("other.bin", std::string(32, 'o'));

   const auto tiny = run(scratch, "--head-probe=1 .");
   const auto normal = run(scratch, "--head-probe=64K .");
   const auto huge = run(scratch, "--head-probe=1G .");

   CHECK(tiny.status == 0);
   CHECK(normal.status == 0);
   CHECK(huge.status == 0);
   // A window of one byte cannot tell these files apart, and a gigabyte can: if
   // the three replies agreed on anything other than the same answer, the flag
   // would be changing results rather than spending differently — which would
   // make every tuning run untrustworthy.
   CHECK(body_of(tiny.out) == body_of(normal.out));
   CHECK(body_of(normal.out) == body_of(huge.out));
   CHECK(body_of(tiny.out).find("same-1.bin") != std::string::npos);
   CHECK(body_of(tiny.out).find("unique.bin") == std::string::npos);
}

TEST_CASE("a malformed window is refused, not rounded down to zero")
{
   const Scratch scratch { "probe-bad" };
   scratch.write_bytes("a.bin", std::string(8, 'a'));

   const auto bad = run(scratch, "--head-probe=lots .");
   CHECK(bad.status == 1);
   CHECK(bad.err.find("not a byte count") != std::string::npos);

   const auto missing = run(scratch, "--head-probe");
   CHECK(missing.status == 1);
   CHECK(missing.err.find("needs a value") != std::string::npos);
}

TEST_CASE("the space-separated spelling works too")
{
   const Scratch scratch { "probe-space" };
   scratch.write_bytes("a.bin", std::string(64, 'a'));
   scratch.write_bytes("b.bin", std::string(64, 'a'));

   const auto result = run(scratch, "--head-probe 8K .");
   CHECK(result.status == 0);
   CHECK(result.out.find("head_probe=8192\n") != std::string::npos);
}
