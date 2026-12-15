// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file classify.cpp
 * @brief Implementation of the classification stage (§6 grouping, §10
 * categories).
 */
#include <fdf/classify.hpp>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <utility>

namespace fdf
{
   ClassifyReport classify(const std::vector<CandidateClass>& candidates,
                           const ClassifyOptions& options)
   {
      ClassifyReport report;
      report.candidates_in = candidates.size();

      // §6 asks for constant-time grouping during the run, and for determinism
      // to come from a sort afterwards rather than from an ordered container.
      // std::array already compares lexicographically, so the default
      // comparator is the one and needs no helper.
      std::map<Digest, Group> groups;
      const bool identities_mean_something =
         options.hard_link_support == HardLinkSupport::Supported;

      for (const auto& candidate : candidates)
      {
         for (const Entry* member : candidate.members)
         {
            // §10: empty files are included, but a class of them is a count.
            // Listing them would bury every real finding under thousands of
            // identical, uninteresting lines.
            if (member->size == 0)
            {
               ++report.empty_files;
               continue;
            }

            const auto hashed = full_digest(member->path);
            if (!hashed.has_value())
            {
               ++report.unreadable; // counted, never thrown (§10)
               continue;
            }
            ++report.hashed;
            report.bytes_read += hashed->bytes_read;

            Group& group = groups[hashed->digest];
            group.digest = hashed->digest;
            group.size = member->size;
            group.members.push_back(member);
         }
      }

      for (auto& [digest, group] : groups)
      {
         std::sort(group.members.begin(),
                   group.members.end(),
                   [](const Entry* a, const Entry* b)
                   { return a->path < b->path; });

         std::set<std::pair<std::uintmax_t, std::uintmax_t>> identities;
         if (identities_mean_something)
         {
            for (const Entry* member : group.members)
            {
               const auto identity = identity_of(member->path);
               if (identity.known)
               {
                  identities.emplace(identity.device, identity.inode);
               }
            }
         }

         // Without usable identity numbers every member is counted as a
         // distinct file. That is the honest answer rather than a guess: it may
         // overstate duplicates, and overstating is the direction in which an
         // audit tool is allowed to be wrong — it asks the owner to look.
         group.distinct_files =
            identities.empty() ? group.members.size() : identities.size();
         group.hard_links_only = identities_mean_something &&
                                 group.members.size() > 1 &&
                                 group.distinct_files == 1;

         if (group.hard_links_only)
         {
            report.hard_link_groups.push_back(std::move(group));
         }
         else if (group.distinct_files >= 2)
         {
            report.duplicates.push_back(std::move(group));
         }
      }

      // Determinism last, once the container's order has been thrown away.
      std::sort(report.duplicates.begin(),
                report.duplicates.end(),
                [](const Group& a, const Group& b)
                { return a.digest < b.digest; });
      std::sort(report.hard_link_groups.begin(),
                report.hard_link_groups.end(),
                [](const Group& a, const Group& b)
                { return a.digest < b.digest; });
      return report;
   }
} // namespace fdf
