// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file scan.hpp
 * @brief One complete run, owned as one object — the entry point the stages
 * exist to serve.
 *
 * This type exists because of a defect, not for elegance. The stages borrow
 * from each other: a classify report points into the walk's entries, so
 * returning the last report alone yields pointers into memory that has already
 * been freed. That is not a theoretical concern here — it produced a rendered
 * row with a garbage size and an empty path, and it did not crash.
 *
 * `Scan` owns all three stages, so the natural way to hold a result is the safe
 * way: the reports are reachable only as references into an object that
 * outlives them. The individual stages stay public for testing and for callers
 * who genuinely want one stage in isolation, with the same warning attached to
 * each.
 */
#ifndef FDF_SCAN_HPP
#define FDF_SCAN_HPP

#include <fdf/classify.hpp>
#include <fdf/funnel.hpp>
#include <fdf/walk.hpp>

#include <filesystem>
#include <vector>

namespace fdf
{
   /// One option set per stage, because the stages tune different things.
   struct ScanOptions
   {
         /// Traversal rules (§10).
         WalkOptions walk {};
         /// Head-probe width (§5).
         FunnelOptions funnel {};
         /// Capability of the roots being scanned (§3).
         ClassifyOptions classify {};
   };

   /// One root that could not be walked, and why. Owner review, 2026-12-23:
   /// the tools print one line per failure; "which root, A, B or both" is
   /// the question a user asks of a refusal.
   struct RootFailure
   {
         std::size_t root {
            0
         }; ///< Index into the roots vector the run was given.
         WalkStatus status {
            WalkStatus::Ok
         }; ///< Why that root could not be walked.
   };

   /// A complete run: every root walked, narrowed, classified — and kept alive
   /// together.
   class Scan
   {
      public:
         /// Default-constructs a run that found nothing.
         Scan() = default;

         /**
          * @brief Walk every root, then funnel and classify what the walk
          * found.
          *
          * @param roots Directories to scan, in order; their entries are pooled
          * into one run.
          * @param options Options for all three stages.
          * @return The completed run, owning every stage it reports on.
          */
         static Scan run(const std::vector<std::filesystem::path>& roots,
                         const ScanOptions& options = {});

         /// Whether at least one root was walkable. A root that is missing or
         /// is not a directory does not abort the others: it is recorded, and
         /// the rest of the run still happens.
         ///
         /// @return True when every root walked.
         [[nodiscard]] bool ok() const
         {
            return walked_.status == WalkStatus::Ok;
         }

         /// The traversal result, whose entries the later stages borrow.
         ///
         /// @return The walk, by reference; valid only while this Scan is.
         [[nodiscard]] const WalkReport& walked() const
         {
            return walked_;
         }

         /// What survived the size classes and the head probe.
         ///
         /// @return The funnel's output, by reference; valid only while this
         /// Scan is.
         [[nodiscard]] const FunnelReport& funnelled() const
         {
            return funnelled_;
         }

         /// What classification decided. Valid only while this Scan is.
         ///
         /// @return The classification, by reference; valid only while this
         /// Scan is.
         [[nodiscard]] const ClassifyReport& classified() const
         {
            return classified_;
         }

         /// Every root that could not be walked, in the order given.
         ///
         /// @return The failures; empty exactly when @c ok() is true.
         [[nodiscard]] const std::vector<RootFailure>& failures() const
         {
            return failures_;
         }

      private:
         WalkReport walked_ {};
         FunnelReport funnelled_ {};
         ClassifyReport classified_ {};
         std::vector<RootFailure> failures_ {};
   };

   /**
    * @brief Convenience form of `Scan::run` for callers who do not need to name
    * the type.
    *
    * @param roots Directories to scan; each is walked in turn and their entries
    * are pooled.
    * @param options Options for all three stages.
    * @return The completed run.
    */
   [[nodiscard]] Scan scan(const std::vector<std::filesystem::path>& roots,
                           const ScanOptions& options = {});
} // namespace fdf

#endif // FDF_SCAN_HPP
