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
      for (const auto& root : roots)
      {
         const WalkReport part = walk(root, options.walk);
         if (result.walked_.status == WalkStatus::Ok &&
             part.status != WalkStatus::Ok)
         {
            // The first reason a root was unusable is the one worth reporting;
            // the others are the same mistake repeated and would only crowd it
            // out.
            result.walked_.status = part.status;
         }
         result.walked_.entries.insert(result.walked_.entries.end(),
                                       part.entries.begin(),
                                       part.entries.end());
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
