// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file render.cpp
 * @brief Implementation of §8's output contract. Hand-written JSON by decision:
 * the core gains no dependency it does not otherwise need, and the escaping
 * rules are ours to state rather than someone else's.
 */
#include <fdf/render.hpp>

#include <algorithm>
#include <format>
#include <string_view>

namespace
{
   constexpr std::string_view kHexDigits { "0123456789abcdef" };

   /// 64 lowercase hex characters, the form §8's example shows.
   std::string to_hex(const fdf::Digest& digest)
   {
      std::string out {};
      out.reserve(fdf::kDigestSize * 2);
      for (const std::byte byte : digest)
      {
         const auto value = static_cast<unsigned int>(byte);
         out.push_back(kHexDigits[value >> 4U]);
         out.push_back(kHexDigits[value & 0x0FU]);
      }
      return out;
   }

   /// Bytes of a well-formed UTF-8 sequence starting at `start`, or 0 if it is
   /// not well formed.
   ///
   /// Needed because §8 makes JSON the lossless format and the owner ruled that
   /// a path which is not valid UTF-8 is escaped byte by byte. Telling those
   /// two cases apart means knowing what valid looks like; overlong encodings,
   /// surrogates and values beyond U+10FFFF count as invalid, because a
   /// consumer that decoded them differently would not be reading the same
   /// filename.
   std::size_t utf8_sequence_length(std::string_view text, std::size_t start)
   {
      const auto lead = static_cast<unsigned char>(text[start]);
      std::size_t length = 0;
      unsigned int minimum = 0;
      if (lead < 0x80U)
      {
         return 1;
      }
      if ((lead & 0xE0U) == 0xC0U)
      {
         length = 2;
         minimum = 0x80U;
      }
      else if ((lead & 0xF0U) == 0xE0U)
      {
         length = 3;
         minimum = 0x800U;
      }
      else if ((lead & 0xF8U) == 0xF0U)
      {
         length = 4;
         minimum = 0x10000U;
      }
      else
      {
         return 0;
      }
      if (start + length > text.size())
      {
         return 0;
      }

      unsigned int code_point = lead & (0xFFU >> (length + 1U));
      for (std::size_t i = 1; i < length; ++i)
      {
         const auto continuation = static_cast<unsigned char>(text[start + i]);
         if ((continuation & 0xC0U) != 0x80U)
         {
            return 0;
         }
         code_point = (code_point << 6U) | (continuation & 0x3FU);
      }
      if (code_point < minimum || code_point > 0x10FFFFU ||
          (code_point >= 0xD800U && code_point <= 0xDFFFU))
      {
         return 0;
      }
      return length;
   }

   void append_json_string(std::string& out, std::string_view text)
   {
      out.push_back('"');
      std::size_t index = 0;
      while (index < text.size())
      {
         const auto byte = static_cast<unsigned char>(text[index]);
         if (byte == '"' || byte == '\\')
         {
            out.push_back('\\');
            out.push_back(static_cast<char>(byte));
            ++index;
         }
         else if (byte < 0x20U)
         {
            // Short forms where JSON defines them; \uXXXX for everything else,
            // which is why there is no table to go out of bounds on.
            switch (byte)
            {
               case '\n':
                  out += "\\n";
                  break;
               case '\r':
                  out += "\\r";
                  break;
               case '\t':
                  out += "\\t";
                  break;
               case '\b':
                  out += "\\b";
                  break;
               case '\f':
                  out += "\\f";
                  break;
               default:
                  out += std::format("\\u{:04x}", byte);
                  break;
            }
            ++index;
         }
         else if (byte < 0x80U)
         {
            out.push_back(static_cast<char>(byte));
            ++index;
         }
         else
         {
            const std::size_t length = utf8_sequence_length(text, index);
            if (length == 0)
            {
               // Not valid UTF-8: escape the raw byte, as the owner ruled for
               // exactly this case.
               out += std::format("\\u{:04x}", byte);
               ++index;
            }
            else
            {
               out.append(text.substr(index, length));
               index += length;
            }
         }
      }
      out.push_back('"');
   }

   /// One named JSON array of strings, present even when empty: a consumer
   /// reading the record should not have to ask whether a key is missing
   /// because there is nothing or because the field predates it. Used for the
   /// unreadable-path lists (owner ruling, 2026-12-24).
   void append_json_string_array(std::string& out,
                                 std::string_view name,
                                 const std::vector<std::string>& values)
   {
      out += ",\n  \"";
      out += name;
      out += "\": [";
      bool first = true;
      for (const auto& value : values)
      {
         out += first ? "\n    " : ",\n    ";
         append_json_string(out, value);
         first = false;
      }
      out += values.empty() ? "]" : "\n  ]";
   }

   /// Bytes as a human reads them, so the totals can be checked at a glance.
   std::string human_bytes(std::uintmax_t bytes)
   {
      static constexpr const char* kUnits[] = { "B",   "KiB", "MiB",
                                                "GiB", "TiB", "PiB" };
      double value = static_cast<double>(bytes);
      std::size_t unit = 0;
      while (value >= 1024.0 && unit + 1 < sizeof(kUnits) / sizeof(kUnits[0]))
      {
         value /= 1024.0;
         ++unit;
      }
      return std::format("{:.1f} {}", value, kUnits[unit]);
   }

   /// Totals for `--summary`, including what that mode deliberately leaves out.
   /// What a summary counts, computed once so the two output formats cannot
   /// disagree about it.
   struct Totals
   {
         std::size_t groups { 0 };
         std::uintmax_t files { 0 };
         std::uintmax_t occupied { 0 };
         std::uintmax_t reclaimable { 0 };
   };

   Totals totals_of(const fdf::ClassifyReport& report)
   {
      Totals totals {};
      const auto count = [&totals](const std::vector<fdf::Group>& collection)
      {
         for (const auto& group : collection)
         {
            ++totals.groups;
            totals.files += group.members.size();
            totals.occupied += group.members.size() * group.size;
            totals.reclaimable +=
               (group.members.size() > 1 ? group.members.size() - 1 : 0) *
               group.size;
         }
      };
      count(report.duplicates);
      count(report.hard_link_groups);
      return totals;
   }

   /// Totals for `--summary`, including what that mode deliberately leaves out.
   std::string summary_lines(const fdf::ClassifyReport& report)
   {
      const Totals totals = totals_of(report);
      const std::uintmax_t files = totals.files;
      const std::uintmax_t occupied = totals.occupied;
      const std::uintmax_t reclaimable = totals.reclaimable;
      const std::size_t groups = totals.groups;

      std::string out {};
      out += std::format("# summary: groups={} files={} occupied_bytes={} "
                         "reclaimable_bytes={}\n",
                         groups,
                         files,
                         occupied,
                         reclaimable);
      out += std::format("# summary: {} occupied, {} reclaimable — the "
                         "occupied total minus one file per group\n",
                         human_bytes(occupied),
                         human_bytes(reclaimable));
      // The owner's requirement, stated rather than implied: a summary that
      // read like a complete report would be the worst kind of summary.
      out += std::format("# summary: no duplicate files are listed in this "
                         "mode; rerun without --summary for all {}\n",
                         files);
      return out;
   }
   std::string render_json(const fdf::ClassifyReport& report,
                           const fdf::RenderOptions& options)
   {
      std::string out {};
      out += "{\n  \"tool\": ";
      append_json_string(out, options.tool);
      out += ",\n  \"version\": ";
      append_json_string(out, options.version);
      out += ",\n  \"as_of\": ";
      append_json_string(out, options.as_of);
      out += ",\n  \"incomplete\": ";
      out += options.incomplete ? "true" : "false";
      if (options.incomplete)
      {
         out += ",\n  \"stopped_at\": ";
         append_json_string(out, options.stopped_at);
      }
      if (!options.roots.empty())
      {
         out += ",\n  \"roots\": [";
         for (std::size_t i = 0; i < options.roots.size(); ++i)
         {
            out += i == 0 ? "\n    " : ",\n    ";
            out += "{ \"name\": ";
            append_json_string(out, options.roots[i].name);
            out += ", \"path\": ";
            append_json_string(out, options.roots[i].path);
            out += " }";
         }
         out += "\n  ]";
      }
      out += ",\n  \"empty_files\": ";
      out += std::to_string(report.empty_files);
      // Owner ruling, 2026-12-24: the unreadable paths are part of the
      // record, not just of stderr — a machine reader must be able to see
      // the gaps without scraping a log.
      append_json_string_array(
         out, "unreadable_directories", options.unreadable_directories);
      append_json_string_array(
         out, "unreadable_files", options.unreadable_files);
      if (options.summary)
      {
         const Totals totals = totals_of(report);
         out += ",\n  \"summary\": { \"groups\": ";
         out += std::to_string(totals.groups);
         out += ", \"files\": ";
         out += std::to_string(totals.files);
         out += ", \"occupied_bytes\": ";
         out += std::to_string(totals.occupied);
         out += ", \"reclaimable_bytes\": ";
         out += std::to_string(totals.reclaimable);
         out += ", \"files_listed\": false }";
         out += ",\n  \"groups\": []";
         out += "\n}\n";
         return out;
      }
      out += ",\n  \"groups\": [";

      bool any = false;
      const auto emit = [&](const fdf::Group& group, std::string_view category)
      {
         out += any ? "," : "";
         any = true;
         out += "\n    { \"category\": ";
         append_json_string(out, category);
         out += ", \"digest\": ";
         append_json_string(out, to_hex(group.digest));
         out += ", \"size\": ";
         out += std::to_string(group.size);
         out += ", \"distinct_files\": ";
         out += std::to_string(group.distinct_files);
         out += ", \"members\": [";
         for (std::size_t i = 0; i < group.members.size(); ++i)
         {
            out += i == 0 ? "\n      " : ",\n      ";
            if (options.roots.empty())
            {
               append_json_string(out, group.members[i]->path.string());
            }
            else
            {
               // Which side of the comparison each file is on is the answer, so
               // JSON carries it too rather than leaving the reader to infer it
               // from the path.
               out += "{ \"root\": ";
               append_json_string(
                  out,
                  group.members[i]->root < options.roots.size() ?
                     options.roots[group.members[i]->root].name :
                     std::string { "?" });
               out += ", \"path\": ";
               append_json_string(out, group.members[i]->path.string());
               out += " }";
            }
         }
         out += group.members.empty() ? "]\n    }" : "\n      ]\n    }";
      };
      // Same order as the table gets, so a program reading JSON and a person
      // reading TSV are not shown two different "first" answers.
      struct Entry_
      {
            const fdf::Group* group { nullptr };
            std::string_view category {};
      };
      std::vector<Entry_> ordered {};
      for (const auto& group : report.duplicates)
      {
         ordered.push_back(Entry_ { .group = &group, .category = "duplicate" });
      }
      for (const auto& group : report.hard_link_groups)
      {
         ordered.push_back(Entry_ { .group = &group, .category = "hard-link" });
      }
      if (options.sort != fdf::SortOrder::None)
      {
         const auto reclaimable = [](const fdf::Group& group)
         {
            const std::size_t extra =
               group.members.size() > 1 ? group.members.size() - 1 : 0;
            return static_cast<std::uintmax_t>(extra) * group.size;
         };
         std::stable_sort(ordered.begin(),
                          ordered.end(),
                          [&](const Entry_& a, const Entry_& b)
                          {
                             if (options.sort == fdf::SortOrder::GroupSize)
                             {
                                const auto first = reclaimable(*a.group);
                                const auto second = reclaimable(*b.group);
                                if (first != second)
                                {
                                   return first > second;
                                }
                             }
                             else if (a.group->size != b.group->size)
                             {
                                return a.group->size > b.group->size;
                             }
                             return a.group->digest < b.group->digest;
                          });
      }
      for (const auto& item : ordered)
      {
         emit(*item.group, item.category);
      }
      out += any ? "\n  ]\n}\n" : "]\n}\n";
      return out;
   }
   /// A value for a `#` comment line. The §8 escaping convention keeps TSV
   /// fields unambiguous between tabs; the header lines are not fields but
   /// comments, and §8's own example prints the root path raw
   /// (`# root=A path=/Volumes/Data`). Escaping backslashes there doubled every
   /// separator of a Windows path (AGENTS.md open task 10). Control characters
   /// are still escaped, so one value stays on one line.
   std::string escape_header_value(std::string_view field)
   {
      std::string out {};
      out.reserve(field.size());
      for (const char character : field)
      {
         switch (character)
         {
            case '\t':
               out += "\\t";
               break;
            case '\n':
               out += "\\n";
               break;
            case '\r':
               out += "\\r";
               break;
            default:
               out.push_back(character);
               break;
         }
      }
      return out;
   }

   /// §8's header: what ran, when, and whether it is complete. Shared by every
   /// renderer, because an incomplete run that does not say so is the failure
   /// mode the owner singled out, and one header emitted in three places is one
   /// header to forget. Its values are comments, not TSV fields, so they go
   /// through escape_header_value, not escape_tsv_field.
   std::string header_prefix(const fdf::RenderOptions& options)
   {
      std::string out {};
      out += std::format("# tool={} version={} as_of={} incomplete={}{}\n",
                         options.tool,
                         options.version,
                         options.as_of,
                         options.incomplete ? "true" : "false",
                         options.head_probe.empty() ?
                            std::string {} :
                            " head_probe=" + options.head_probe);
      if (options.incomplete)
      {
         out += std::format("# stopped_at={}\n",
                            escape_header_value(options.stopped_at));
      }
      for (const auto& root : options.roots)
      {
         out += std::format(
            "# root={} path={}\n", root.name, escape_header_value(root.path));
      }
      return out;
   }

   /// The label for a root index, or "?" rather than a guess when it is out of
   /// range.
   std::string root_label(const fdf::RenderOptions& options, std::size_t index)
   {
      if (index >= options.roots.size())
      {
         return "?";
      }
      return options.roots[index].name;
   }
} // namespace

namespace fdf
{
   std::string escape_tsv_field(std::string_view field)
   {
      // Owner amendment 2026-12-25 (D34, amending part of the 2026-12-14
      // ruling under D19): a Windows file name can never contain a
      // backslash — it is the path separator — so there is no ambiguity a
      // doubled backslash could guard against, and path fields read better
      // with their real separators. On POSIX the backslash stays escaped,
      // because a file name there may legitimately contain one.
#ifdef _WIN32
      constexpr bool kEscapeBackslash { false };
#else
      constexpr bool kEscapeBackslash { true };
#endif
      std::string out {};
      out.reserve(field.size());
      for (const char character : field)
      {
         switch (character)
         {
            case '\\':
               out += kEscapeBackslash ? "\\\\" : "\\";
               break;
            case '\t':
               out += "\\t";
               break;
            case '\n':
               out += "\\n";
               break;
            case '\r':
               out += "\\r";
               break;
            default:
               out.push_back(character);
               break;
         }
      }
      return out;
   }

   std::string render(const ClassifyReport& report,
                      const RenderOptions& options)
   {
      if (options.format == Format::Json)
      {
         return render_json(report, options);
      }

      const char terminator = options.null_terminated ? '\0' : '\n';
      std::string out {};

      out += header_prefix(options);
      out += std::format("# empty_files={}\n", report.empty_files);

      if (options.summary)
      {
         return out + summary_lines(report);
      }
      // Owner ruling, 2026-12-21, on the human-readable text report:
      // - no digest column (a 64-character hex string wrapped every line in
      //   an 80-column terminal; the digest stays in --json, the lossless
      //   format, untouched);
      // - every row is prefixed with a group marker, alternating "- " and
      //   "* " per content group — ASCII only, so every platform's terminal
      //   renders it identically;
      // - a blank line separates consecutive groups, so each class is its
      //   own visual block.
      // Machine modes are exempt: --null (and --json) keep their exact
      // formats — a marker or a blank line there breaks parsers.
      out += options.roots.empty() ? "category\tsize\tpath\n" :
                                     "category\tsize\troot\tpath\n";

      const auto root_name = [&options](std::size_t index) -> std::string
      {
         if (index >= options.roots.size())
         {
            return "?"; // an entry whose root is not labelled: reported rather
                        // than guessed at
         }
         return options.roots[index].name;
      };

      // Rows are materialised before being written so that an order can be
      // applied to them. Keeping a group's rows together matters: a report that
      // scatters one content's copies across thousands of lines is harder to
      // act on than an unsorted one.
      struct Row
      {
            std::string_view category {};
            const Group* group { nullptr };
            const Entry* member { nullptr };
      };
      std::vector<Row> rows {};
      const auto collect =
         [&rows](const std::vector<Group>& groups, std::string_view category)
      {
         for (const auto& group : groups)
         {
            for (const Entry* member : group.members)
            {
               rows.push_back(Row {
                  .category = category, .group = &group, .member = member });
            }
         }
      };
      collect(report.duplicates, "duplicate");
      collect(report.hard_link_groups, "hard-link");

      if (options.sort != SortOrder::None)
      {
         const auto reclaimable = [](const Group& group)
         {
            const std::size_t extra =
               group.members.size() > 1 ? group.members.size() - 1 : 0;
            return static_cast<std::uintmax_t>(extra) * group.size;
         };
         std::stable_sort(rows.begin(),
                          rows.end(),
                          [&](const Row& a, const Row& b)
                          {
                             if (options.sort == SortOrder::GroupSize)
                             {
                                const auto first = reclaimable(*a.group);
                                const auto second = reclaimable(*b.group);
                                if (first != second)
                                {
                                   return first > second;
                                }
                             }
                             else if (a.member->size != b.member->size)
                             {
                                return a.member->size > b.member->size;
                             }
                             // Equal keys: keep one content's copies adjacent,
                             // and make the rest of the order a function of the
                             // data rather than of the map's iteration order.
                             if (a.group->digest != b.group->digest)
                             {
                                return a.group->digest < b.group->digest;
                             }
                             return a.member->path < b.member->path;
                          });
      }

      // The marker alternates with the group, so two ADJACENT groups can
      // never share a symbol: a symbol change is always a group boundary,
      // and a repeated symbol always the same group — the two cues the owner
      // asked for (2026-12-21).
      const Group* previous_group { nullptr };
      std::size_t group_index { 0 };
      for (const auto& row : rows)
      {
         if (row.group != previous_group)
         {
            previous_group = row.group;
            if (group_index > 0 && not options.null_terminated)
            {
               out += "\n"; // the blank line between blocks
            }
            ++group_index;
         }
         if (not options.null_terminated)
         {
            out += (group_index % 2 == 1) ? "- " : "* ";
         }
         out += std::format("{}\t{}\t", row.category, row.member->size);
         if (!options.roots.empty())
         {
            out += root_name(row.member->root) + "\t";
         }
         out += options.null_terminated ?
                   row.member->path.string() :
                   escape_tsv_field(row.member->path.string());
         out.push_back(terminator);
      }
      return out;
   }

   std::string render_occurrences(const std::vector<OccurrenceRow>& rows,
                                  const RenderOptions& options)
   {
      // The rows arrive as a const reference, which is right for a renderer: an
      // order other than the caller's is applied to a copy, never to something
      // the caller owns.
      std::vector<OccurrenceRow> ordered {};
      if (options.sort == SortOrder::FileSize)
      {
         ordered = rows;
         std::stable_sort(ordered.begin(),
                          ordered.end(),
                          [](const OccurrenceRow& a, const OccurrenceRow& b)
                          {
                             if (a.member->size != b.member->size)
                             {
                                return a.member->size > b.member->size;
                             }
                             return a.member->path < b.member->path;
                          });
      }
      const std::vector<OccurrenceRow>& view =
         options.sort == SortOrder::FileSize ? ordered : rows;

      // Counts per side, which is what a summary of this projection means:
      // there are no groups here, only files, and where each was found.
      std::size_t both = 0;
      std::size_t only_first = 0;
      std::size_t only_second = 0;
      for (const auto& row : view)
      {
         both += row.occurrence == Occurrence::Both ? 1 : 0;
         only_first += row.occurrence == Occurrence::FirstOnly ? 1 : 0;
         only_second += row.occurrence == Occurrence::SecondOnly ? 1 : 0;
      }

      if (options.summary)
      {
         if (options.format == Format::Json)
         {
            std::string json {};
            json += "{\n  \"tool\": ";
            append_json_string(json, options.tool);
            json += ",\n  \"summary\": { \"files\": ";
            json += std::to_string(view.size());
            json += ", \"both\": ";
            json += std::to_string(both);
            json += ", \"only_first\": ";
            json += std::to_string(only_first);
            json += ", \"only_second\": ";
            json += std::to_string(only_second);
            json += ", \"files_listed\": false }";
            append_json_string_array(
               json, "unreadable_directories", options.unreadable_directories);
            append_json_string_array(
               json, "unreadable_files", options.unreadable_files);
            json += ",\n  \"files\": []\n}\n";
            return json;
         }
         std::string out { header_prefix(options) };
         out += std::format(
            "# summary: files={} both={} only_first={} only_second={}\n",
            view.size(),
            both,
            only_first,
            only_second);
         out += std::format("# summary: no files are listed in this mode; "
                            "rerun without --summary for all {}\n",
                            view.size());
         return out;
      }

      if (options.format == Format::Json)
      {
         std::string out {};
         out += "{\n  \"tool\": ";
         append_json_string(out, options.tool);
         out += ",\n  \"version\": ";
         append_json_string(out, options.version);
         out += ",\n  \"as_of\": ";
         append_json_string(out, options.as_of);
         out += ",\n  \"incomplete\": ";
         out += options.incomplete ? "true" : "false";
         // Owner ruling, 2026-12-24: same lists as the other renderers —
         // every JSON record of a run carries its gaps.
         append_json_string_array(
            out, "unreadable_directories", options.unreadable_directories);
         append_json_string_array(
            out, "unreadable_files", options.unreadable_files);
         out += ",\n  \"files\": [\n";
         for (std::size_t i = 0; i < view.size(); ++i)
         {
            out += i == 0 ? "    " : ",\n    ";
            out += "{ \"side\": ";
            append_json_string(out, occurrence_name(view[i].occurrence));
            out += ", \"root\": ";
            append_json_string(out,
                               options.roots.empty() ?
                                  std::string { "?" } :
                                  options
                                     .roots[std::min(view[i].member->root,
                                                     options.roots.size() - 1)]
                                     .name);
            out += ", \"path\": ";
            append_json_string(out, view[i].member->path.string());
            out += ", \"size\": ";
            out += std::to_string(view[i].member->size);
            out += ", \"content_verified\": ";
            out += view[i].content_verified ? "true" : "false";
            out += " }";
         }
         out += view.empty() ? "]\n}\n" : "\n  ]\n}\n";
         return out;
      }

      const char terminator = options.null_terminated ? '\0' : '\n';
      std::string out { header_prefix(options) };
      // Owner ruling, 2026-12-21: the digest column is omitted from the text
      // report here too (the JSON renderer above still emits it — the lossless
      // format is unchanged). NO group marker and no blank lines in this tool:
      // rows arrive in walk order, not in content-group order —
      // occurrences_by_side projects the walk, and this tool "reports files,
      // not groups" — so a marker that claimed a group boundary would be a lie.
      // When a grouping order exists for this report, the markers belong with
      // it.
      out += options.roots.empty() ? "category\tsize\tpath\n" :
                                     "category\tsize\troot\tpath\n";
      for (const auto& row : view)
      {
         out += std::format(
            "{}\t{}\t", occurrence_name(row.occurrence), row.member->size);
         if (!options.roots.empty())
         {
            out += root_label(options, row.member->root) + "\t";
         }
         out += options.null_terminated ?
                   row.member->path.string() :
                   escape_tsv_field(row.member->path.string());
         out.push_back(terminator);
      }
      return out;
   }
} // namespace fdf
