// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file main.cpp
 * @brief `fdf-dupes` — duplicate classes inside one directory tree (spec §2,
 * §8, §9).
 *
 * The tool is deliberately thin: the core does the work, and this file exists
 * to turn arguments into a scan and a scan into text. Anything here that
 * duplicates core logic would be a second opinion about what a duplicate is,
 * and the whole design rests on there being exactly one.
 */
#include <fdf/byte_size.hpp>
#include <fdf/render.hpp>
#include <fdf/funnel.hpp>
#include <fdf/scan.hpp>

#include <algorithm>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <format>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#if defined(_WIN32)
// _setmode/_fileno/_O_BINARY: the byte-exactness fix in main().
#include <fcntl.h>
#include <io.h>
#endif

namespace
{
   constexpr std::string_view kTool { "fdf-dupes" };
   constexpr std::string_view kVersion { "0.3.0" };

   /// Exit codes of §9. Findings never change these: duplicates found is data,
   /// not an error.
   constexpr int kExitSuccess { 0 };
   constexpr int kExitUsage { 1 };
   constexpr int kExitInput { 2 };
   constexpr int kExitUnexpected { 5 };

   /// §8 wants the run stamped. Local time with its offset, because the paths
   /// in the output are local paths and a UTC stamp beside them would invite an
   /// arithmetic mistake by the reader.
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
      // §8's example writes the offset as +01:00. %z has no portable way to ask
      // for the colon, and macOS's strftime does not support the glibc-only
      // %:z, so it is inserted here instead. The offset is the trailing +hhmm
      // or -hhmm, so the sign sits five characters from the end.
      if (stamp.size() >= 5 &&
          (stamp[stamp.size() - 5] == '+' || stamp[stamp.size() - 5] == '-'))
      {
         stamp.insert(stamp.size() - 2, ":");
      }
      return stamp;
   }

   struct Options
   {
         std::filesystem::path root {};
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
      out << std::format("Usage: {} [options] <directory>\n", kTool);
   }

   /// The manual, which belongs to --help and not to a missing argument.
   /// Owner review, 2026-12-21, sets three rules this text lives by: every
   /// line fits 80 columns and the whole text a 24-line terminal; no
   /// internal references (spec section numbers, tool jargon such as
   /// "find -print0 style") — a reader who did not write the spec gains
   /// nothing from them; and no exit-code or stream recital (that contract
   /// lives in docs/SUITE-SPEC.md and in the tests, not in the manual).
   void print_help(std::ostream& out)
   {
      out << std::format(
         "Usage: {} [options] <directory>\n"
         "\n"
         "Lists files with identical content inside one directory tree,\n"
         "grouped by content.\n"
         "Read-only: nothing is deleted, renamed or moved.\n"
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

   /// Parse the command line. Returns false with `error` set for anything wrong
   /// with the arguments.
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
            return false; // not an error, and nothing more to do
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
            // operand is refused by name. Silently skipping it once let
            // 'fdf-dupes "" .' scan "." as if nothing had been typed.
            error = "unexpected empty operand";
            return false;
         }
         else if (options.root.empty())
         {
            options.root = argument;
         }
         else
         {
            // Without the tool name: the printer already prefixes every
            // parse error with it, and the doubled name read as a glitch
            // ("fdf-dupes: fdf-dupes takes …").
            error = std::format("takes exactly one directory; '{}' is extra",
                                argument);
            return false;
         }
      }
      if (!options.help && options.root.empty())
      {
         error = "no directory given";
         return false;
      }
      return true;
   }
} // namespace

/**
 * @brief Entry point: parse, scan, render, and report where it stopped if it
 * stopped early.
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
         return kExitSuccess; // --version, which has already written its line
      }
      // A missing argument is not an invitation to read the manual: say what
      // was wrong, show the one line needed to fix it, and point at --help.
      // `fp` has done this since the beginning.
      std::cerr << std::format("{}: {}\n", kTool, error);
      print_synopsis(std::cerr);
      std::cerr << std::format("Try '{} --help' for more information. Use '.' "
                               "for the current directory.\n",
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

   // §9 reserves 5 for an unexpected failure. Catching here means it is
   // reported and counted rather than aborting, which would leave the shell
   // with 134 and a partial report that looks complete.
   try
   {
      fdf::ScanOptions scan_options {};
      scan_options.walk.suppress_symlink_report =
         options.suppress_symlink_report;
      scan_options.funnel.head_bytes = options.head_probe;
      const auto scanned = fdf::scan({ options.root }, scan_options);

      if (!scanned.ok())
      {
         // Owner review, 2026-12-23: name the reason too, not just the
         // failure — the same ruling as the two-root tools. One root here,
         // so at most one line. Owner ruling, 2026-12-24 (Q3): a link given
         // as the root is named as a link — "is not a directory" is true
         // but never tells the user the path was a link, which is the fact
         // they are missing.
         const char* reason = (std::filesystem::is_symlink(options.root) ?
                                  "is a symbolic link; links are not followed" :
                                  "is not a directory");
         for (const auto& failure : scanned.failures())
         {
            std::cerr << std::format(
               "{}: '{}': {}\n",
               kTool,
               options.root.string(),
               (failure.status == fdf::WalkStatus::RootMissing) ?
                  "does not exist" :
                  reason);
         }
         return kExitInput;
      }

      // §5 asks long runs to say what they are doing. Stage boundaries are
      // reported honestly; a periodic ticker would need progress callbacks
      // inside the stages, which is deferred with the memory budget.
      std::size_t symlinks = 0;
      for (const auto& entry : scanned.walked().entries)
      {
         symlinks += entry.kind == fdf::EntryKind::Symlink ||
                           entry.kind == fdf::EntryKind::BrokenSymlink ?
                        1U :
                        0U;
      }
      std::cerr << std::format(
         "{}: scanned {} entries, {} directories, {} symlinks reported\n",
         kTool,
         scanned.walked().entries.size(),
         scanned.walked().visited_directories,
         symlinks);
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

      std::cout << fdf::render(scanned.classified(), render_options);
      return kExitSuccess;
   }
   catch (const std::exception& failure)
   {
      std::cerr << std::format(
         "{}: unexpected failure: {}\n", kTool, failure.what());
      return kExitUnexpected;
   }
}
