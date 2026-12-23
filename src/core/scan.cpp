// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file scan.cpp
 * @brief Implementation of the owning pipeline.
 */
#include <fdf/scan.hpp>

namespace fdf
{
   Scan Scan::run(const std::vector<std::filesystem::path>& roots,
                  const ScanOptions& options)
   {
      Scan result;
      for (std::size_t index = 0; index < roots.size(); ++index)
      {
         const auto& root = roots[index];
         const WalkReport part = walk(root, options.walk);
         if (part.status != WalkStatus::Ok)
         {
            // Every unusable root is recorded, not just the first (owner,
            // 2026-12-23): "which root, A, B or both" is the question a user
            // asks of a refusal, and the tools print one line per failure.
            // walked_.status keeps its first-reason meaning for ok().
            result.failures_.push_back(
               RootFailure { .root = index, .status = part.status });
            if (result.walked_.status == WalkStatus::Ok)
            {
               result.walked_.status = part.status;
            }
         }
         for (auto entry : part.entries)
         {
            // Remember where the entry was found. A pooled path alone cannot
            // answer "which side of the comparison is this on?", which is the
            // entire question of §2's two-root tools.
            entry.root = index;
            result.walked_.entries.push_back(std::move(entry));
         }
         result.walked_.visited_directories += part.visited_directories;
         result.walked_.unreadable_directories += part.unreadable_directories;
         result.walked_.hidden_entries += part.hidden_entries;
      }

      // Both later stages borrow from walked_.entries, which is why they live
      // in the same object. Moving a Scan moves its vectors' buffers and
      // preserves the address of every element, so the borrows survive the
      // return.
      result.funnelled_ = funnel(result.walked_.entries, options.funnel);
      result.classified_ =
         classify(result.funnelled_.candidates, options.classify);
      return result;
   }

   Scan scan(const std::vector<std::filesystem::path>& roots,
             const ScanOptions& options)
   {
      return Scan::run(roots, options);
   }
} // namespace fdf
