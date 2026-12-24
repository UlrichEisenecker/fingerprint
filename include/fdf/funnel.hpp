// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file funnel.hpp
 * @brief The funnel of spec §5: discard what cannot be a duplicate, as cheaply
 * as possible.
 *
 * The order is the whole design — stat, bucket by size, probe heads, and only
 * then consider hashing. §5 says it as an instruction: *never hash first*. On a
 * multi-terabyte tree the cost of the wrong order is not a slower run, it is a
 * run nobody waits for.
 *
 * What comes out is a set of **candidates**, not answers. Two files that share
 * a size and a head are still only suspects; §5 finishes the job with a full
 * digest for whatever survives this stage, and that belongs to classification,
 * not here.
 */
#ifndef FDF_FUNNEL_HPP
#define FDF_FUNNEL_HPP

#include <fdf/digest.hpp>
#include <fdf/walk.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace fdf
{
   /// How much of each file the head probe reads (§5: "a few MiB"; about one
   /// percent of a large file).
   ///
   /// 4 MiB is the owner's decision, 2026-12-15. It is a tunable rather than a
   /// constant of nature: the evidence that would justify changing it is a real
   /// run's discrimination ratio — how many files the probe discarded against
   /// how many it passed on — which is why the report counts them instead of
   /// only returning candidates.
   inline constexpr std::size_t kHeadProbeBytes { 4 * 1024 * 1024 };

   /// Tuning for one funnel run.
   struct FunnelOptions
   {
         std::size_t head_bytes {
            kHeadProbeBytes
         }; ///< Prefix length the probe reads.
   };

   /// Files that could still be duplicates: equal size, equal head.
   struct CandidateClass
   {
         std::uintmax_t size { 0 }; ///< Shared size of the class.
         Digest head { Digest {} }; ///< Digest of the shared prefix.
         std::vector<const Entry*>
            members {}; ///< Sorted by path; borrowed from the input vector.
   };

   /// What the funnel did, and what survived. The counts are the evidence that
   /// the order worked.
   struct FunnelReport
   {
         /// Regular entries handed in.
         std::size_t entries_in { 0 };
         /// Distinct sizes present.
         std::size_t size_classes { 0 };
         /// Entries whose size is shared by at least one other.
         std::size_t after_size { 0 };
         /// Entries surviving the head probe.
         std::size_t after_head { 0 };
         /// Files that could not be read; counted, not fatal (§10).
         std::size_t unreadable { 0 };
         /// Every file whose head could not be read, listed beside the count
         /// (owner ruling, 2026-12-24). The reason is empty: the digest
         /// module reports failure, not its cause.
         std::vector<UnreadablePath> unreadables {};
         /// Bytes the probe actually consumed. This is the figure to compare
         /// against a different window on the same tree, and the one that makes
         /// the 4 MiB choice checkable rather than a matter of taste.
         std::uintmax_t bytes_read { 0 };
         /// Sorted, each with two or more members.
         std::vector<CandidateClass> candidates {};
   };

   /**
    * @brief Narrow regular files to classes that a full digest would have to
    * confirm.
    *
    * Only `EntryKind::Regular` entries are considered: a symlink is not a
    * candidate for anything (§10), and directories and other kinds were never
    * files to begin with.
    *
    * @param entries Usually a `WalkReport`'s entries; the vectors' elements are
    * borrowed, not copied.
    * @param options Head-probe size.
    * @return The report. `members` pointers stay valid only while `entries`
    * does.
    */
   [[nodiscard]] FunnelReport funnel(const std::vector<Entry>& entries,
                                     const FunnelOptions& options = {});
} // namespace fdf

#endif // FDF_FUNNEL_HPP
