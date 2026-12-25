// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file walk.cpp
 * @brief Implementation of fdf::walk — stage one of the funnel (spec §5) under
 * §10's semantics.
 */
#include <fdf/walk.hpp>

#include <algorithm>
#include <string>
#include <system_error>

namespace
{
   /**
    * @brief Whether a name begins with '.'.
    *
    * A byte test rather than a locale one: what counts as hidden must not
    * change with the environment the audit runs in, or two runs of the same
    * tool would disagree about the same tree.
    */
   bool is_hidden(const std::filesystem::path& path)
   {
      const std::string name { path.filename().string() };
      return !name.empty() && name.front() == '.';
   }

   /// Map a status type onto the categories spec §10 names. Qualified because
   /// this helper lives outside `namespace fdf`, where the enumerator would
   /// otherwise be invisible.
   fdf::EntryKind classify(const std::filesystem::file_type type) noexcept
   {
      switch (type)
      {
         case std::filesystem::file_type::regular:
            return fdf::EntryKind::Regular;
         case std::filesystem::file_type::directory:
            return fdf::EntryKind::Directory;
         case std::filesystem::file_type::symlink:
            return fdf::EntryKind::Symlink;
         default:
            return fdf::EntryKind::Other;
      }
   }
} // namespace

namespace fdf
{
   WalkReport walk(const std::filesystem::path& root,
                   const WalkOptions& options)
   {
      WalkReport report;
      std::error_code ec;

      // symlink_status, not status: a root that is itself a link is reported as
      // what the user pointed at the filesystem for, never silently
      // dereferenced (§10).
      const auto root_type = std::filesystem::symlink_status(root, ec).type();
      if (ec || root_type == std::filesystem::file_type::not_found)
      {
         report.status = WalkStatus::RootMissing;
         return report;
      }
      if (root_type != std::filesystem::file_type::directory)
      {
         report.status = WalkStatus::RootNotADirectory;
         return report;
      }

      report.entries.push_back(Entry { .path = root,
                                       .kind = EntryKind::Directory,
                                       .size = 0,
                                       .hidden = is_hidden(root) });

      // An explicit stack, not recursive_directory_iterator: the trees that
      // matter here hold millions of files under thousands of directories, and
      // a recursion that exhausts the stack half-way through an audit is the
      // one failure mode this tool must not have.
      std::vector<std::filesystem::path> pending { root };
      while (!pending.empty())
      {
         const auto directory = pending.back();
         pending.pop_back();
         ++report.visited_directories;

         std::error_code dirc;
         std::filesystem::directory_iterator it { directory, dirc };
         if (dirc)
         {
            // One denied directory must not abort a five-hour scan (§10): count
            // it and carry on. Owner ruling, 2026-12-24: and list it — the
            // count alone lets a report hide its own gaps.
            ++report.unreadable_directories;
            report.unreadables.push_back(
               UnreadablePath { .path = directory, .reason = dirc.message() });
            continue;
         }

         const std::filesystem::directory_iterator end {};
         for (; it != end; it.increment(dirc))
         {
            const auto entry = *it;
            std::error_code sec;
            const EntryKind kind = classify(entry.symlink_status(sec).type());

            // A symlink is only a link until its target is checked; that check
            // follows the link by design, since the question is whether the
            // target is there — not what is in it.
            EntryKind final_kind = kind;
            if (kind == EntryKind::Symlink)
            {
               std::error_code tec;
               final_kind = std::filesystem::status(entry.path(), tec).type() ==
                                  std::filesystem::file_type::not_found ?
                               EntryKind::BrokenSymlink :
                               EntryKind::Symlink;
            }

            const bool hidden = is_hidden(entry.path());
            if (hidden && !options.include_hidden)
            {
               ++report.hidden_entries;
               continue;
            }
            if (options.suppress_symlink_report &&
                (final_kind == EntryKind::Symlink ||
                 final_kind == EntryKind::BrokenSymlink))
            {
               continue;
            }

            std::uintmax_t size = 0;
            if (final_kind == EntryKind::Regular)
            {
               size = std::filesystem::file_size(entry.path(), ec);
            }

            report.entries.push_back(Entry { .path = entry.path(),
                                             .kind = final_kind,
                                             .size = size,
                                             .hidden = hidden });

            // Descend only into real directories. A symlinked directory is an
            // entry, never a door: that single rule is what makes a loop
            // through a parent symlink impossible.
            if (options.recursive && final_kind == EntryKind::Directory)
            {
               pending.push_back(entry.path());
            }
         }
      }

      // Byte order, so two runs over an unchanged tree are byte-identical (§8,
      // §11).
      std::stable_sort(report.entries.begin(),
                       report.entries.end(),
                       [](const Entry& a, const Entry& b)
                       { return a.path < b.path; });
      std::stable_sort(report.unreadables.begin(),
                       report.unreadables.end(),
                       [](const UnreadablePath& a, const UnreadablePath& b)
                       { return a.path < b.path; });
      return report;
   }
} // namespace fdf
