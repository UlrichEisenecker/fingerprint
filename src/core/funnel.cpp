// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file funnel.cpp
 * @brief Implementation of the §5 funnel: size classes first, head probe
 * second, hashing never here.
 */
#include <fdf/funnel.hpp>

#include <algorithm>
#include <map>
#include <string>
#include <utility>

namespace
{
   /// Order two classes by what a reader sees first: size, then the shared
   /// prefix, then a path. Qualified because this helper sits outside
   /// `namespace fdf`, like the walker's.
   bool less_candidate(const std::pair<std::uintmax_t, fdf::Digest>& a,
                       const std::pair<std::uintmax_t, fdf::Digest>& b)
   {
      return a.first < b.first || (a.first == b.first && a.second < b.second);
   }

   /// Two records belong to the same candidate class when size and shared
   /// prefix are both equal.
   bool same_candidate_class(const std::pair<std::uintmax_t, fdf::Digest>& a,
                             const std::pair<std::uintmax_t, fdf::Digest>& b)
   {
      return a.first == b.first && a.second == b.second;
   }
} // namespace

namespace fdf
{
   FunnelReport funnel(const std::vector<Entry>& entries,
                       const FunnelOptions& options)
   {
      FunnelReport report;

      // Only regular files can be duplicates. Everything else the walker
      // reported is not a suspect.
      std::map<std::uintmax_t, std::vector<const Entry*>> by_size;
      for (const auto& entry : entries)
      {
         if (entry.kind != EntryKind::Regular)
         {
            continue;
         }
         ++report.entries_in;
         by_size[entry.size].push_back(&entry);
      }
      report.size_classes = by_size.size();

      // §5: bucket by size before reading anything. A file with no partner of
      // equal size cannot be a duplicate, and that conclusion costs no I/O at
      // all.
      std::vector<std::pair<std::pair<std::uintmax_t, Digest>, const Entry*>>
         probed;
      for (const auto& [size, members] : by_size)
      {
         if (members.size() < 2)
         {
            continue;
         }
         report.after_size += members.size();
         for (const Entry* member : members)
         {
            const auto head = head_digest(member->path, options.head_bytes);
            if (!head.has_value())
            {
               // Counted, never thrown (§10) — and listed (owner ruling,
               // 2026-12-24): a file the probe could not read is a gap the
               // report must show, not swallow.
               ++report.unreadable;
               report.unreadables.push_back(
                  UnreadablePath { .path = member->path });
               continue;
            }
            report.bytes_read += head->bytes_read;
            probed.emplace_back(
               std::make_pair(std::make_pair(size, head->digest), member));
         }
      }

      // Sorting rather than hashing into an unordered container: the head
      // digest is not a key here, it is evidence, and a sort gives the
      // determinism §6 asks for without a collision to reason about.
      std::sort(probed.begin(),
                probed.end(),
                [](const auto& a, const auto& b)
                {
                   if (const bool ordered = less_candidate(a.first, b.first);
                       ordered)
                   {
                      return true;
                   }
                   if (less_candidate(b.first, a.first))
                   {
                      return false;
                   }
                   return a.second->path < b.second->path;
                });

      std::size_t index = 0;
      while (index < probed.size())
      {
         // Equality, not ordering: the vector is already sorted, so a run ends
         // at the first record that is *not* in this class. Testing "less" here
         // instead would make every run exactly one record long and silently
         // produce no candidates at all — the tests caught that, which is the
         // difference between a plausible-looking report and a correct one.
         std::size_t end = index + 1;
         while (end < probed.size() &&
                same_candidate_class(probed[end].first, probed[index].first))
         {
            ++end;
         }
         if (end - index >= 2)
         {
            CandidateClass candidate {};
            candidate.size = probed[index].first.first;
            candidate.head = probed[index].first.second;
            for (std::size_t at = index; at < end; ++at)
            {
               candidate.members.push_back(probed[at].second);
               ++report.after_head;
            }
            report.candidates.push_back(std::move(candidate));
         }
         index = end;
      }

      return report;
   }
} // namespace fdf
