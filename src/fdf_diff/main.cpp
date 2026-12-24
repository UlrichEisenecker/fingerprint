// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file main.cpp
 * @brief `fdf-diff` — the three-way partition of two directories (§2), for
 * auditing a reorganisation.
 *
 * This is the tool that has to be trusted before an original is deleted: it
 * accounts for *every* regular file, not merely the ones that turned out to be
 * duplicates. A file the other tool would discard as unmatchable is here
 * reported as unique to its side, which is exactly what a reorganisation leaves
 * behind — and the report distinguishes how each conclusion was reached,
 * because the difference between "hashed and compared" and "no match was
 * possible" matters when the next step is deletion.
 */
#include <fdf/classify.hpp>
#include <fdf/byte_size.hpp>
#include <fdf/render.hpp>
#include <fdf/funnel.hpp>
#include <fdf/roots.hpp>
#include <fdf/scan.hpp>

#include <algorithm>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <format>
#include <iostream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#if defined(_WIN32)
// _setmode/_fileno/_O_BINARY: the byte-exactness fix in main().
#include <fcntl.h>
#include <io.h>
#endif

namespace
{
   constexpr std::string_view kTool { "fdf-diff" };
   constexpr std::string_view kVersion { "0.2.0" };

   constexpr int kExitSuccess { 0 };
   constexpr int kExitUsage { 1 };
   constexpr int kExitInput { 2 };
   constexpr int kExitUnexpected { 5 };

   std::string as_of_stamp()
   {
      const auto now =
         std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
      const std::tm* parts = std::localtime(&now);
      if (parts == nullptr)
      {
         return {};
      }
      char buffer[40] {};
      std::strftime(buffer, sizeof buffer, "%Y-%m-%dT%H:%M:%S%z", parts);
      std::string stamp { buffer };
      if (stamp.size() >= 5 &&
          (stamp[stamp.size() - 5] == '+' || stamp[stamp.size() - 5] == '-'))
      {
         stamp.insert(stamp.size() - 2, ":");
      }
      return stamp;
   }

   struct Options
   {
         std::filesystem::path first {};
         std::filesystem::path second {};
         fdf::Format format { fdf::Format::Tsv };
         bool null_terminated { false };
         bool suppress_symlink_report { false };
         /// Head-probe window, from --head-probe or the funnel's default.
         std::size_t head_probe { fdf::kHeadProbeBytes };
         /// Row order, from --sort or the renderer's default.
         fdf::SortOrder sort { fdf::SortOrder::None };
         /// Totals only, from --summary.
         bool summary { false };
         bool help { false };
   };

   /// Whether a word is one of the help spellings this repository honours
   /// (`-h`, `-help`, `--help`; `-?` is gone everywhere by D26).
   bool is_help_flag(std::string_view argument)
   {
      return argument == "-h" || argument == "-help" || argument == "--help";
   }

   /// The synopsis, printed after an error so the reader can act without
   /// reading the manual.
   void print_synopsis(std::ostream& out)
   {
      out << std::format("Usage: {} [options] <directory-A> <directory-B>\n",
                         kTool);
   }

   /// The manual, which belongs to --help and not to a missing argument.
   void print_help(std::ostream& out)
   {
      // Owner review, 2026-12-21: every line fits 80 columns and the whole
      // text a 24-line terminal; no internal references (spec section
      // numbers, tool jargon such as "find -print0 style"); no exit-code or
      // stream recital — that contract lives in docs/SUITE-SPEC.md and in
      // the tests, not in the manual.
      out << std::format(
         "Usage: {} [options] <directory-A> <directory-B>\n"
         "\n"
         "Partitions every regular file by where its content occurs:\n"
         "only-first, only-second, or both - for checking a reorganisation\n"
         "before anything is deleted.\n"
         "Read-only: nothing is copied, deleted, renamed, linked or\n"
         "modified.\n"
         "\n"
         "Options:\n"
         "  --json                     JSON output (the full record,\n"
         "                             machine-readable)\n"
         "  --null                     records end in NUL bytes instead of\n"
         "                             newlines; file names unchanged\n"
         "                             (redundant with --json)\n"
         "  --suppress-symlink-report  do not list symbolic links\n"
         "  --summary                  totals only; no individual files\n"
         "  --sort=groupsize|filesize  order rows: most reclaimable space\n"
         "                             first, or largest files first\n"
         // Owner review, 2026-12-23: the old chained definition read like
         // three chosen values and forced arithmetic. K, M, G are UNITS
         // attached to any number; the only chosen value is the default.
         // Named in MiB per the owner proposal; both numbers computed
         // from the constant, so neither can go stale.
         "  --head-probe=<size>        read at most this much of each\n"
         "                             candidate before hashing it; K, M, G\n"
         "                             suffixes are KiB, MiB, GiB; 1024-based\n"
         "                             examples (512K, 4M); bare numbers are\n"
         "                             bytes; default {} bytes = {} MiB\n",
         kTool,
         fdf::kHeadProbeBytes,
         fdf::kHeadProbeBytes / (1024 * 1024));
   }

   bool
   parse_arguments(int argc, char* argv[], Options& options, std::string& error)
   {
      // Owner ruling, 2026-12-24 (Q1): fp's D24 adopted suite-wide — help
      // wins wherever it appears. The prescan makes that literal: no error
      // later on the line pre-empts the help request, and whatever
      // accompanied it is named on stderr by main() rather than silently
      // dropped. The spellings are the ones the owner ruled on 2026-12-22;
      // "-?" stays absent everywhere (D26).
      for (int index = 1; index < argc; ++index)
      {
         if (is_help_flag(std::string_view(argv[index])))
         {
            options.help = true;
            return true;
         }
      }

      for (int index = 1; index < argc; ++index)
      {
         const std::string_view argument { argv[index] };
         if (argument == "--version")
         {
            std::cout << std::format("{} {}\n", kTool, kVersion);
            return false;
         }
         else if (argument == "--json")
         {
            options.format = fdf::Format::Json;
         }
         else if (argument == "--null")
         {
            options.null_terminated = true;
         }
         else if (argument.starts_with("--sort="))
         {
            const auto value = fdf::parse_sort_order(
               argument.substr(std::string_view("--sort=").size()));
            if (!value.has_value())
            {
               error = std::format(
                  "--sort: '{}' is not one of groupsize, filesize",
                  argument.substr(std::string_view("--sort=").size()));
               return false;
            }
            options.sort = *value;
         }
         else if (argument == "--sort")
         {
            if (index + 1 >= argc)
            {
               error = "--sort needs a value";
               return false;
            }
            ++index;
            const auto value = fdf::parse_sort_order(argv[index]);
            if (!value.has_value())
            {
               error =
                  std::format("--sort: '{}' is not one of groupsize, filesize",
                              std::string_view(argv[index]));
               return false;
            }
            options.sort = *value;
         }
         else if (argument.starts_with("--head-probe="))
         {
            // The value is named by the prefix's length, never by a
            // hand-counted offset: the literal 14 this replaces cut the
            // value's first character out of the error message ('abc' was
            // reported as 'bc'), measured 2026-12-24.
            const std::string_view value_text { argument.substr(
               std::string_view("--head-probe=").size()) };
            const auto value = fdf::parse_byte_size(value_text);
            if (!value.has_value())
            {
               error = std::format("--head-probe: '{}' is not a byte count",
                                   value_text);
               return false;
            }
            options.head_probe = *value;
         }
         else if (argument == "--head-probe")
         {
            if (index + 1 >= argc)
            {
               error = "--head-probe needs a value";
               return false;
            }
            ++index;
            const auto value = fdf::parse_byte_size(argv[index]);
            if (!value.has_value())
            {
               error = std::format("--head-probe: '{}' is not a byte count",
                                   std::string_view(argv[index]));
               return false;
            }
            options.head_probe = *value;
         }
         else if (argument == "--summary")
         {
            options.summary = true;
         }
         else if (argument == "--suppress-symlink-report")
         {
            options.suppress_symlink_report = true;
         }
         else if (!argument.empty() && argument.front() == '-')
         {
            // fp's own ruling for '-': the operand is named for what a
            // reader expects it to mean, not filed under unknown options
            // (fp matrix T015). Adopted for the suite 2026-12-24.
            error = (argument == "-") ?
                       "standard input is not supported" :
                       std::format("unknown option '{}'", argument);
            return false;
         }
         else if (argument.empty())
         {
            // fp matrix T014, adopted for the suite 2026-12-24: an empty
            // operand is refused by name. Silently skipping it once let a
            // missing directory hide behind an empty string.
            error = "unexpected empty operand";
            return false;
         }
         else if (options.first.empty())
         {
            options.first = argument;
         }
         else if (options.second.empty())
         {
            options.second = argument;
         }
         else
         {
            // Without the tool name: the printer already prefixes every
            // parse error with it, and the doubled name read as a glitch
            // ("fdf-diff: fdf-diff takes …").
            error = std::format("takes exactly two directories; '{}' is extra",
                                argument);
            return false;
         }
      }
      if (!options.help && (options.first.empty() || options.second.empty()))
      {
         error = options.first.empty() ? "no first directory given" :
                                         "no second directory given";
         return false;
      }
      return true;
   }
} // namespace

/**
 * @brief Entry point: parse, scan both roots, partition every file by side.
 *
 * @param argc Argument count, as handed over by the platform.
 * @param argv Argument vector, as handed over by the platform.
 * @return The exit code of §9: 0 on success, 1 for a usage error, 2 for an
 * unreadable input.
 */
int main(int argc, char* argv[])
{
   // §8's output contract is byte-exact, and text-mode stdout on Windows
   // translates '\n' into "\r\n" — measured 2026-12-19, every line of a
   // redirected report arrived with a carriage return. The C runtime's
   // binary mode switches the translation off; on POSIX there is no such
   // mode and no translation, so both platforms keep the same bytes. The
   // same fix and reasoning live in fp's main.cpp.
#if defined(_WIN32)
   _setmode(_fileno(stdout), _O_BINARY);
#endif

   Options options {};
   std::string error {};
   const bool parsed = parse_arguments(argc, argv, options, error);
   if (!parsed)
   {
      if (error.empty())
      {
         return kExitSuccess;
      }
      // A missing argument is not an invitation to read the manual: say what
      // was wrong, show the one line needed to fix it, and point at --help.
      // `fp` has done this since the beginning.
      std::cerr << std::format("{}: {}\n", kTool, error);
      print_synopsis(std::cerr);
      std::cerr << std::format("Try '{} --help' for more information.\n",
                               kTool);
      return kExitUsage;
   }
   if (options.help)
   {
      print_help(std::cout);
      // D24's second half, adopted 2026-12-24 (Q1): the arguments that
      // accompanied the help request were ignored; silence would teach the
      // reader they did something, so the note names them — fp's wording,
      // verbatim, on stderr only: exit code and stdout stay untouched.
      std::string ignored {};
      for (int index = 1; index < argc; ++index)
      {
         if (is_help_flag(std::string_view(argv[index])))
         {
            continue;
         }
         if (!ignored.empty())
         {
            ignored += ", ";
         }
         ignored += "'" + std::string(argv[index]) + "'";
      }
      if (!ignored.empty())
      {
         std::cerr << std::format("note: ignored {} - help takes precedence\n",
                                  ignored);
      }
      return kExitSuccess;
   }

   // Owner ruling, 2026-12-24 (Q2): --null next to --json changes nothing —
   // JSON escapes by rule and has no NUL-terminated mode — and silence
   // would teach the reader the flag helped. The note goes to stderr only;
   // exit code and stdout are untouched.
   if (options.format == fdf::Format::Json && options.null_terminated)
   {
      std::cerr << "note: '--null' is redundant with '--json' - the JSON "
                   "output is not NUL-terminated\n";
   }

   try
   {
      // Owner ruling, 2026-12-24: with one root inside the other, every
      // file of the inner root is visited once per root and lands in the
      // partition as "on both sides" — the sides stop meaning anything and
      // the tool's own totals stop adding up to the files that exist.
      // Refuse the pair BEFORE the scan: on a large tree, refusing after
      // hashing everything would be its own kind of failure. The guard
      // fires only when both roots exist, so a missing root still earns
      // its per-root "does not exist" line from the walk below.
      std::error_code ec {};
      const bool both_roots_present =
         std::filesystem::is_directory(fdf::expanded_root(options.first), ec) &&
         !ec &&
         std::filesystem::is_directory(fdf::expanded_root(options.second),
                                       ec) &&
         !ec;
      if (both_roots_present)
      {
         // compare_roots is classify_root_overlap plus the owner's case
         // probe (D30): where the spellings could differ by case alone, the
         // filesystem is asked rather than guessed about.
         const auto comparison =
            fdf::compare_roots(options.first, options.second);
         const auto overlap = comparison.overlap;
         if (overlap == fdf::RootOverlap::Identical)
         {
            std::cerr << std::format(
               "{}: roots A and B are the same directory '{}'; refusing to "
               "compare a directory with itself\n",
               kTool,
               fdf::expanded_root(options.first).string());
            return kExitInput;
         }
         if (overlap != fdf::RootOverlap::Disjoint)
         {
            const bool first_inside =
               overlap == fdf::RootOverlap::FirstInsideSecond;
            std::cerr << std::format(
               "{}: root {} '{}' is inside root {} '{}'; every file under it "
               "is also under the other root and would be counted as being "
               "on both sides; refusing\n",
               kTool,
               first_inside ? "A" : "B",
               (first_inside ? options.first : options.second).string(),
               first_inside ? "B" : "A",
               (first_inside ? options.second : options.first).string());
            return kExitInput;
         }
         // Owner ruling, 2026-12-24 (D30): the check wherever it is
         // necessary and possible, and a warning wherever it is necessary
         // but not possible. Unknown is the one probe answer that must not
         // pass in silence.
         if (comparison.casing == fdf::CaseBehaviour::Unknown)
         {
            std::cerr << std::format(
               "{}: warning: could not determine whether '{}' resolves names "
               "case-insensitively; directories differing only in case are "
               "treated as distinct\n",
               kTool,
               fdf::expanded_root(options.first).string());
         }
      }

      fdf::ScanOptions scan_options {};
      scan_options.walk.suppress_symlink_report =
         options.suppress_symlink_report;
      scan_options.funnel.head_bytes = options.head_probe;
      const auto scanned =
         fdf::scan({ options.first, options.second }, scan_options);

      if (!scanned.ok())
      {
         // Owner review, 2026-12-23: one line per bad root, naming it and
         // the reason. The old "cannot walk 'A' or 'B'" left the user to
         // guess which side failed; "which one, A, B or both" is the whole
         // question a refusal has to answer.
         // Owner ruling, 2026-12-24 (Q3): a link given as a root is named
         // as a link — "is not a directory" is true but never tells the
         // user the path was a link, which is the fact they are missing.
         for (const auto& failure : scanned.failures())
         {
            const auto& bad =
               (failure.root == 0) ? options.first : options.second;
            const char* reason =
               (std::filesystem::is_symlink(bad) ?
                   "is a symbolic link; links are not followed" :
                   "is not a directory");
            std::cerr << std::format(
               "{}: root {} '{}': {}\n",
               kTool,
               (failure.root == 0) ? "A" : "B",
               bad.string(),
               (failure.status == fdf::WalkStatus::RootMissing) ?
                  "does not exist" :
                  reason);
         }
         return kExitInput;
      }

      // This tool reports files, not groups, so one of the two sort orders does
      // not exist here. Saying so beats accepting the flag and quietly ignoring
      // it.
      if (options.sort == fdf::SortOrder::GroupSize)
      {
         std::cerr << std::format(
            "{}: --sort=groupsize does not apply; this tool reports files, not "
            "groups.\n"
            "Try 'fdf-diff --sort=filesize', or 'fdf-diff --summary'.\n",
            kTool);
         return kExitUsage;
      }

      const auto rows =
         fdf::occurrences_by_side(scanned.walked(), scanned.classified());

      // Counts per side, so a run can be checked at a glance: the three numbers
      // must add up to the number of regular files scanned, and a mismatch
      // means something was dropped.
      std::size_t both = 0;
      std::size_t only_first = 0;
      std::size_t only_second = 0;
      std::size_t verified = 0;
      for (const auto& row : rows)
      {
         both += row.occurrence == fdf::Occurrence::Both ? 1 : 0;
         only_first += row.occurrence == fdf::Occurrence::FirstOnly ? 1 : 0;
         only_second += row.occurrence == fdf::Occurrence::SecondOnly ? 1 : 0;
         verified += row.content_verified ? 1 : 0;
      }
      std::cerr << std::format("{}: {} files partitioned — {} on both sides, "
                               "{} only in A, {} only in B\n",
                               kTool,
                               rows.size(),
                               both,
                               only_first,
                               only_second);
      std::cerr << std::format(
         "{}: {} of them settled by hashing the rest by size and head probe\n",
         kTool,
         verified,
         rows.size() - verified);
      // Owner ruling, 2026-12-24 (G1/G2): unreadable paths are listed, not
      // merely counted — a report that hides its own gaps is the one report
      // an audit tool must not produce. stderr gets one line per path; the
      // JSON record gets the same two lists below.
      std::vector<std::string> unreadable_directories {};
      for (const auto& unreadable : scanned.walked().unreadables)
      {
         std::cerr << std::format("{}: unreadable directory '{}': {}\n",
                                  kTool,
                                  unreadable.path.string(),
                                  unreadable.reason);
         unreadable_directories.push_back(unreadable.path.string());
      }
      std::vector<std::string> unreadable_files {};
      for (const auto& unreadable : scanned.funnelled().unreadables)
      {
         unreadable_files.push_back(unreadable.path.string());
      }
      for (const auto& unreadable : scanned.classified().unreadables)
      {
         unreadable_files.push_back(unreadable.path.string());
      }
      // Sorted and deduplicated: the output must not depend on which stage
      // happened to see a path first.
      std::sort(unreadable_files.begin(), unreadable_files.end());
      unreadable_files.erase(
         std::unique(unreadable_files.begin(), unreadable_files.end()),
         unreadable_files.end());
      for (const auto& file : unreadable_files)
      {
         std::cerr << std::format(
            "{}: unreadable file '{}': could not be read\n", kTool, file);
      }

      fdf::RenderOptions render_options {};
      render_options.format = options.format;
      render_options.null_terminated = options.null_terminated;
      render_options.tool = std::string { kTool };
      render_options.version = std::string { kVersion };
      render_options.as_of = as_of_stamp();
      render_options.head_probe = std::to_string(options.head_probe);
      render_options.sort = options.sort;
      render_options.summary = options.summary;
      render_options.unreadable_directories = unreadable_directories;
      render_options.unreadable_files = unreadable_files;
      render_options.roots = { fdf::RootLabel { "A", options.first.string() },
                               fdf::RootLabel { "B",
                                                options.second.string() } };

      std::cout << fdf::render_occurrences(rows, render_options);
      return kExitSuccess;
   }
   catch (const std::exception& failure)
   {
      std::cerr << std::format(
         "{}: unexpected failure: {}\n", kTool, failure.what());
      return kExitUnexpected;
   }
}
