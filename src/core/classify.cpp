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
               // Counted, never thrown (§10) — and listed (owner ruling,
               // 2026-12-24): the same rule as the funnel's, one stage later.
               ++report.unreadable;
               report.unreadables.push_back(
                  UnreadablePath { .path = member->path });
               continue;
            }
            ++report.hashed;
            report.bytes_read += hashed->bytes_read;
            report.hashed_content.emplace(member, hashed->digest);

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
   std::string_view occurrence_name(const Occurrence occurrence)
   {
      switch (occurrence)
      {
         case Occurrence::FirstOnly:
            return "only-first";
         case Occurrence::SecondOnly:
            return "only-second";
         case Occurrence::Both:
            return "both";
      }
      return "unknown"; // unreachable; a switch over a closed enum should never
                        // fall through
   }

   std::vector<OccurrenceRow>
   occurrences_by_side(const WalkReport& walked,
                       const ClassifyReport& classified)
   {
      const auto& report_hashed = classified.hashed_content;
      // Label whatever classification grouped, by the identity of the entries
      // it grouped.
      std::map<const Entry*, std::pair<Occurrence, Digest>> labelled {};
      const auto label_of = [](const Group& group)
      {
         std::set<std::size_t> roots_seen {};
         for (const Entry* member : group.members)
         {
            roots_seen.insert(member->root);
         }
         if (roots_seen.size() > 1)
         {
            return Occurrence::Both;
         }
         return roots_seen.count(0) == 1 ? Occurrence::FirstOnly :
                                           Occurrence::SecondOnly;
      };
      const auto label_groups =
         [&labelled, &label_of](const std::vector<Group>& groups)
      {
         for (const auto& group : groups)
         {
            const Occurrence occurrence = label_of(group);
            for (const Entry* member : group.members)
            {
               labelled[member] = std::make_pair(occurrence, group.digest);
            }
         }
      };
      label_groups(classified.duplicates);
      label_groups(classified.hard_link_groups);

      std::vector<OccurrenceRow> rows {};
      rows.reserve(walked.entries.size());
      for (const auto& entry : walked.entries)
      {
         if (entry.kind != EntryKind::Regular)
         {
            continue; // symlinks and the rest are reported by the walker, not
                      // partitioned here
         }
         OccurrenceRow row {};
         const auto found = labelled.find(&entry);
         if (found == labelled.end())
         {
            // Not grouped, so nothing on the other side could match it: unique
            // to its own root. It may still have been hashed — a file whose
            // content is unique forms no group — and saying "not verified"
            // about a file that was verified would be the wrong kind of
            // cautious.
            row.occurrence =
               entry.root == 0 ? Occurrence::FirstOnly : Occurrence::SecondOnly;
            const auto hashed = report_hashed.find(&entry);
            if (hashed != report_hashed.end())
            {
               row.digest = hashed->second;
               row.content_verified = true;
            }
         }
         else
         {
            row.occurrence = found->second.first;
            row.digest = found->second.second;
            row.content_verified = true;
         }
         row.member = &entry;
         rows.push_back(row);
      }

      std::sort(rows.begin(),
                rows.end(),
                [](const OccurrenceRow& a, const OccurrenceRow& b)
                {
                   if (a.occurrence != b.occurrence)
                   {
                      return static_cast<int>(a.occurrence) <
                             static_cast<int>(b.occurrence);
                   }
                   return a.member->path < b.member->path;
                });
      return rows;
   }

   std::vector<Group> groups_spanning_roots(const ClassifyReport& report)
   {
      std::vector<Group> spanning {};
      for (const auto& group : report.duplicates)
      {
         // Hard links are excluded by construction: they are one file wearing
         // several names, and one file cannot stand on two sides of a
         // comparison.
         std::set<std::size_t> roots_seen {};
         for (const Entry* member : group.members)
         {
            roots_seen.insert(member->root);
         }
         if (roots_seen.size() > 1)
         {
            spanning.push_back(group);
         }
      }
      return spanning;
   }
} // namespace fdf
