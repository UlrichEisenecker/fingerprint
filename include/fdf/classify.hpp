// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file classify.hpp
 * @brief Turning candidates into answers: full digests, and the categories §10
 * demands.
 *
 * The funnel produced suspects; this stage convicts them with a full digest and
 * then sorts the result into what §10 says the tools must keep apart:
 *
 * - **Duplicates** — two or more *distinct* files with identical content.
 * - **Hard links** — one file wearing several names. Not duplicates, and never
 * reported as space that could be reclaimed, because it is not space.
 * - **Empty files** — counted, not listed. Every empty file shares one digest,
 * so listing them would bury the report under thousands of lines that say
 * nothing (§10, owner decision).
 *
 * A hard link can only be told from a duplicate where the filesystem gives
 * files real identity numbers, so the capability comes in as a parameter rather
 * than being assumed here.
 */
#ifndef FDF_CLASSIFY_HPP
#define FDF_CLASSIFY_HPP

#include <fdf/digest.hpp>
#include <fdf/funnel.hpp>
#include <fdf/identity.hpp>

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <map>
#include <vector>

namespace fdf
{
   /// Files that share content, and how many of them are really distinct.
   struct Group
   {
         /// Content identity of the group.
         Digest digest {};
         /// Size every member shares — equal content implies equal size.
         std::uintmax_t size { 0 };
         /// Members sorted by path; borrowed from the input, as in the funnel.
         std::vector<const Entry*> members {};
         /// How many of those members are distinct files rather than names of
         /// one.
         std::size_t distinct_files { 0 };
         /// True when every member is the same file: several names, nothing to
         /// reclaim.
         bool hard_links_only { false };
   };

   /// What the classifier was told about the roots it is working on.
   struct ClassifyOptions
   {
         /// Capability of the source roots (§3). Identities are compared only
         /// when they are known to mean something; otherwise every member is
         /// counted as a distinct file.
         HardLinkSupport hard_link_support { HardLinkSupport::Unknown };
   };

   /// What classification decided, and what it cost.
   struct ClassifyReport
   {
         /// Candidate classes handed in.
         std::size_t candidates_in { 0 };
         /// Files actually hashed in full.
         std::size_t hashed { 0 };
         /// Files that could not be read; counted, never fatal (§10).
         std::size_t unreadable { 0 };
         /// Every file whose full hash failed, listed beside the count (owner
         /// ruling, 2026-12-24). The reason is empty: the digest module
         /// reports failure, not its cause.
         std::vector<UnreadablePath> unreadables {};
         /// Bytes the full hashes consumed.
         std::uintmax_t bytes_read { 0 };
         /// Confirmed duplicates: at least two distinct files with identical
         /// content.
         std::vector<Group> duplicates {};
         /// One file, several names. Reported, never counted as reclaimable
         /// space.
         std::vector<Group> hard_link_groups {};
         /// Empty files, counted instead of listed (§10).
         std::size_t empty_files { 0 };
         /// Every file whose content was hashed, mapped to the digest it
         /// produced.
         ///
         /// Needed because "hashed and found unique" and "never hashed, so
         /// nothing could match it" lead to the same partition but not to the
         /// same confidence — and `fdf-diff` reports to someone deciding
         /// whether an original may be deleted. Distinct from `hashed` above,
         /// which counts how many files were hashed rather than recording what
         /// they hashed to.
         std::map<const Entry*, Digest> hashed_content {};
   };

   /// Which side of a two-root comparison a file's content was found on (§2's
   /// `fdf-diff`).
   enum class Occurrence
   {
      FirstOnly,  ///< Its content exists in the first root and nowhere else
                  ///< scanned.
      SecondOnly, ///< Its content exists in the second root and nowhere else
                  ///< scanned.
      Both        ///< Its content exists on both sides.
   };

   /// One file, labelled by where its content occurs.
   struct OccurrenceRow
   {
         /// Which side(s) the content was found on.
         Occurrence occurrence { Occurrence::FirstOnly };
         /// The file itself.
         const Entry* member { nullptr };
         /// Content identity, meaningful exactly when `content_verified` is
         /// true.
         ///
         /// A file the funnel never hashed has no digest and no way to get one
         /// without reading it in full, which is the cost this design exists to
         /// avoid; the field is left empty rather than filled with something
         /// that looks like a digest.
         Digest digest {};
         /// True when the content was settled by hashing rather than by the
         /// size or head probe.
         ///
         /// Both answers are sound — a file whose size is unique across both
         /// roots cannot have a twin — but an audit that reports a conclusion
         /// should say how it was reached, and the difference matters when
         /// someone is about to delete an original.
         bool content_verified { false };
   };

   /**
    * @brief Every regular file, labelled by which side its content occurs on
    * (§2's `fdf-diff`).
    *
    * Unlike the other projections this one cannot stop at the classified
    * groups: a file whose size or head rules out any match is not uninteresting
    * to an audit, it is *unique to one side*, which is precisely what a
    * reorganisation leaves behind. So every regular entry gets a row, whether
    * or not the funnel ever let it be hashed.
    *
    * @param walked What the walk found; rows point into it.
    * @param classified What classification decided, used to label the files it
    * grouped.
    * @return Rows sorted by side then path, so two runs over unchanged trees
    * agree byte for byte.
    */
   [[nodiscard]] std::vector<OccurrenceRow>
   occurrences_by_side(const WalkReport& walked,
                       const ClassifyReport& classified);

   /**
    * @brief A word for `Occurrence`, for output and diagnostics.
    *
    * @param occurrence The side to name.
    * @return "both", "only-first" or "only-second", the category column of §8.
    */
   [[nodiscard]] std::string_view occurrence_name(Occurrence occurrence);

   /**
    * @brief The groups whose members come from more than one root — §2's
    * projection for `fdf-shared`.
    *
    * Such a group states that the same content exists on both sides of the
    * comparison, which is a different question from "are there duplicates at
    * all" that a single root already answers. Keeping it here rather than in
    * the tool lets `fdf-diff` reuse the same notion of spanning later instead
    * of inventing a second one.
    *
    * @param report A classification of a multi-root scan.
    * @return The spanning duplicate groups, in the report's own order.
    */
   [[nodiscard]] std::vector<Group>
   groups_spanning_roots(const ClassifyReport& report);

   /**
    * @brief Hash the funnel's candidates and sort them into the categories
    * above.
    *
    * Deterministic: groups come out ordered by digest and members by path, so
    * two runs over an unchanged tree agree byte for byte (§6, §11) — the
    * ordering is applied here rather than left to the container, which is why
    * the grouping itself may use an unordered map.
    *
    * @param candidates The funnel's output.
    * @param options Capability of the roots those candidates came from.
    * @return The report; `members` pointers stay valid only while the input
    * does.
    */
   [[nodiscard]] ClassifyReport
   classify(const std::vector<CandidateClass>& candidates,
            const ClassifyOptions& options = {});
} // namespace fdf

#endif // FDF_CLASSIFY_HPP
