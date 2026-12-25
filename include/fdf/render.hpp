// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file render.hpp
 * @brief The output contract of §8: the same findings as TSV, NUL-terminated
 * records, or JSON.
 *
 * Three formats because they serve three consumers, and §8 is explicit that
 * they are a ladder rather than equivalents. TSV is for reading and pipes, but
 * a path containing a tab or a newline can only be represented by an escape
 * convention; `--null` drops the convention and keeps the bytes exact; JSON
 * escapes by rule and is therefore lossless for a program to read back.
 *
 * Determinism is a requirement, not a courtesy: identical input produces
 * identical bytes, so a run can be diffed against another run (§8, §11).
 */
#ifndef FDF_RENDER_HPP
#define FDF_RENDER_HPP

#include <fdf/classify.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace fdf
{
   /// Which of §8's three formats to produce.
   enum class Format
   {
      Tsv, ///< Tab-separated, escaped — the default.
      Json ///< Hand-written, lossless, for programs.
   };

   /// How a report's rows are ordered. §8 prescribes the columns but not the
   /// order, so the default is the historical one and any other order is an
   /// explicit request.
   enum class SortOrder
   {
      None, ///< Grouped by content, members by path: byte-identical to earlier
            ///< versions.
      GroupSize, ///< Most reclaimable first — what deleting would actually
                 ///< save.
      FileSize   ///< Largest files first.
   };

   /**
    * @brief Parse the value of `--sort`.
    *
    * @param text `groupsize`, `filesize` or nothing else.
    * @return The order, or nothing when the word is not one of the two.
    */
   [[nodiscard]] inline std::optional<SortOrder>
   parse_sort_order(std::string_view text)
   {
      if (text == "groupsize")
      {
         return SortOrder::GroupSize;
      }
      if (text == "filesize")
      {
         return SortOrder::FileSize;
      }
      return std::nullopt;
   }

   /// One scanned root, named for the output (§8's `root` column).
   struct RootLabel
   {
         /// Short label shown in the root column, e.g. "A".
         std::string name {};
         /// The directory it names, echoed in a header line.
         std::string path {};
   };

   /// What to say about the run in the header §8 asks for.
   struct RenderOptions
   {
         /// Output format.
         Format format { Format::Tsv };
         /// End records with NUL instead of a newline, `find -print0` style;
         /// implies no escaping.
         bool null_terminated { false };
         /// Tool name recorded in the header.
         std::string tool { "fdf-dupes" };
         /// Version recorded in the header.
         std::string version { "0.2.0" };
         /// ISO-8601 stamp of the run; empty means the caller has none to give.
         std::string as_of {};
         /// True when the run stopped early (§5): the output must not be
         /// mistaken for complete.
         bool incomplete { false };
         /// Last path processed when `incomplete` is true — the owner asked for
         /// the location.
         std::string stopped_at {};
         /// How the rows are ordered.
         SortOrder sort { SortOrder::None };
         /// Totals only, no rows. The report says so explicitly, because a
         /// summary that looked like a complete report would be worse than no
         /// summary at all.
         bool summary { false };
         /// The head-probe window the run used, in bytes. Empty omits it.
         ///
         /// Recorded because the window is a cost knob: two runs with different
         /// windows are not comparable unless each says which one it used.
         std::string head_probe {};
         /// The scanned roots, named for the output. Empty — the default —
         /// means single-root output with no root column, which is what
         /// `fdf-dupes` produces. §2's two-root tools fill this in, and §8's
         /// example shows the resulting `root` column and the `# root=…` header
         /// lines.
         std::vector<RootLabel> roots {};
         /// Paths the run could not read, listed in the JSON record (owner
         /// ruling, 2026-12-24): a machine reader must see the gaps without
         /// scraping stderr. The tools fill these from the walk's and the read
         /// stages' lists; the text forms keep them on stderr, where the
         /// per-path lines already are.
         ///
         /// The directories the walk could not open:
         std::vector<std::string> unreadable_directories {};
         /// The files the read stages could not read:
         std::vector<std::string> unreadable_files {};
   };

   /**
    * @brief Escape one field for TSV (§8): `\\t`, `\\n`, `\\r` — and `\\\\`
    * on POSIX only.
    *
    * On POSIX the backslash is escaped too, so the field stays unambiguous
    * even when a filename legitimately contains one (owner ruling,
    * 2026-12-14, D19). On Windows it is not (owner amendment, 2026-12-25,
    * D34): there the backslash is the path separator and can never appear in
    * a filename, so path fields print their real separators. This is a
    * convention a reader must know; §8 says so plainly, and `--null` or JSON
    * exist for callers who would rather not.
    *
    * @param field The raw field; bytes other than the escaped pass through
    * unchanged.
    * @return The escaped field, safe to place between two tabs.
    */
   [[nodiscard]] std::string escape_tsv_field(std::string_view field);

   /**
    * @brief Render §2's `fdf-diff` projection: every regular file, labelled by
    * side.
    *
    * @param rows The projection, as `occurrences_by_side` produced it.
    * @param options Header fields and format; `roots` names the two sides.
    * @return The document, byte-identical for identical input.
    */
   [[nodiscard]] std::string
   render_occurrences(const std::vector<OccurrenceRow>& rows,
                      const RenderOptions& options = {});

   /**
    * @brief Render a classification result.
    *
    * Rows carry a leading category column, an extension of §8's example table:
    * that example shows `fdf-dupes`, where duplicates are the only thing worth
    * printing, while §10 requires hard links to be reported as their own
    * category. One column keeps a single table that any tool can filter.
    *
    * @param report What classification decided.
    * @param options Header fields and format.
    * @return The document, byte-identical for identical input.
    */
   [[nodiscard]] std::string render(const ClassifyReport& report,
                                    const RenderOptions& options = {});
} // namespace fdf

#endif // FDF_RENDER_HPP
