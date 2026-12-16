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
      for (const auto& group : report.duplicates)
      {
         emit(group, "duplicate");
      }
      for (const auto& group : report.hard_link_groups)
      {
         emit(group, "hard-link");
      }
      out += any ? "\n  ]\n}\n" : "]\n}\n";
      return out;
   }
   /// §8's header: what ran, when, and whether it is complete. Shared by every
   /// renderer, because an incomplete run that does not say so is the failure
   /// mode the owner singled out, and one header emitted in three places is one
   /// header to forget.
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
                            fdf::escape_tsv_field(options.stopped_at));
      }
      for (const auto& root : options.roots)
      {
         out += std::format(
            "# root={} path={}\n", root.name, fdf::escape_tsv_field(root.path));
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
      std::string out {};
      out.reserve(field.size());
      for (const char character : field)
      {
         switch (character)
         {
            case '\\':
               out += "\\\\";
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
      out += options.roots.empty() ? "category\tdigest\tsize\tpath\n" :
                                     "category\tdigest\tsize\troot\tpath\n";

      const auto root_name = [&options](std::size_t index) -> std::string
      {
         if (index >= options.roots.size())
         {
            return "?"; // an entry whose root is not labelled: reported rather
                        // than guessed at
         }
         return options.roots[index].name;
      };

      const auto emit = [&](const Group& group, std::string_view category)
      {
         for (const Entry* member : group.members)
         {
            out += std::format(
               "{}\t{}\t{}\t", category, to_hex(group.digest), member->size);
            if (!options.roots.empty())
            {
               out += root_name(member->root) + "\t";
            }
            out += options.null_terminated ?
                      member->path.string() :
                      escape_tsv_field(member->path.string());
            out.push_back(terminator);
         }
      };
      for (const auto& group : report.duplicates)
      {
         emit(group, "duplicate");
      }
      for (const auto& group : report.hard_link_groups)
      {
         emit(group, "hard-link");
      }
      return out;
   }

   std::string render_occurrences(const std::vector<OccurrenceRow>& rows,
                                  const RenderOptions& options)
   {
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
         out += ",\n  \"files\": [\n";
         for (std::size_t i = 0; i < rows.size(); ++i)
         {
            out += i == 0 ? "    " : ",\n    ";
            out += "{ \"side\": ";
            append_json_string(out, occurrence_name(rows[i].occurrence));
            out += ", \"root\": ";
            append_json_string(out,
                               options.roots.empty() ?
                                  std::string { "?" } :
                                  options
                                     .roots[std::min(rows[i].member->root,
                                                     options.roots.size() - 1)]
                                     .name);
            out += ", \"path\": ";
            append_json_string(out, rows[i].member->path.string());
            out += ", \"size\": ";
            out += std::to_string(rows[i].member->size);
            out += ", \"content_verified\": ";
            out += rows[i].content_verified ? "true" : "false";
            out += " }";
         }
         out += rows.empty() ? "]\n}\n" : "\n  ]\n}\n";
         return out;
      }

      const char terminator = options.null_terminated ? '\0' : '\n';
      std::string out { header_prefix(options) };
      // The digest column is always present, matching the other tools so one
      // parser serves both, and is empty exactly when the file was never hashed
      // — see OccurrenceRow::digest.
      out += options.roots.empty() ? "category\tdigest\tsize\tpath\n" :
                                     "category\tdigest\tsize\troot\tpath\n";
      for (const auto& row : rows)
      {
         out += std::format("{}\t{}\t{}\t",
                            occurrence_name(row.occurrence),
                            row.content_verified ? to_hex(row.digest) :
                                                   std::string {},
                            row.member->size);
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
