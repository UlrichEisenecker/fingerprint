// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file walk.hpp
 * @brief First stage of the shared core: roots in, entries out (spec §5, §10).
 *
 * The walker is the only part of the core that cares about directory layout. It
 * never hashes, never decides whether two files are duplicates, and never
 * deletes anything — it reports what exists and lets the funnel decide what is
 * worth reading.
 *
 * It does not record device and inode numbers. Hard links are their own
 * category (§10) and that classification needs an identity each file can be
 * compared by, which `std::filesystem` does not expose — so it arrives with the
 * capability module §3 asks for, not as a field here that would sit at zero and
 * quietly mean "unknown".
 *
 * Two of its rules exist because the tools it feeds are audits: a symlink is
 * never followed (§10), and an unreadable directory is counted rather than
 * thrown, so one denied folder cannot abort a five-hour scan over a networked
 * drive.
 */
#ifndef FDF_WALK_HPP
#define FDF_WALK_HPP

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace fdf
{
   /// What the walker found at a path. The categories are the ones spec §10
   /// names.
   enum class EntryKind
   {
      Regular,       ///< Regular file — the only kind the funnel may hash.
      Symlink,       ///< Link whose target exists. Reported, never followed.
      BrokenSymlink, ///< Link whose target is missing. Reported, never
                     ///< followed.
      Directory,     ///< Directory, including the root itself.
      Other          ///< FIFO, socket or device. Reported, never hashed.
   };

   /// One discovered path, before anything has been read from it.
   ///
   /// Documentation sits above each member rather than trailing it: a trailing
   /// comment on a braced initialiser pushes the line past the column limit,
   /// and clang-format's answer to that is to break the initialiser across
   /// three lines — which is a worse document than the one it was protecting.
   struct Entry
   {
         /// Path as found, root prefix included.
         std::filesystem::path path;
         /// Category per §10; only Regular is hashable.
         EntryKind kind { EntryKind::Regular };
         /// Meaningful for Regular only.
         std::uintmax_t size { 0 };
         /// Basename begins with '.' (§10: included by default).
         bool hidden { false };
         /// Index of the root this entry was found under, assigned by `Scan`.
         ///
         /// A single-root walk leaves it at 0, which is both the default and
         /// the only root there is. Two-root tools need it: §2's `fdf-shared`
         /// reports classes touching *both* roots, and that is a statement
         /// about membership which cannot be recovered from a path alone.
         std::size_t root { 0 };
   };

   /// Walk parameters. Each default is the owner's decision, not implementation
   /// convenience.
   struct WalkOptions
   {
         bool recursive { true }; ///< Descend into subdirectories.
         bool include_hidden {
            true
         }; ///< Hidden files are included unless excluded.
         bool suppress_symlink_report {
            false
         }; ///< §10: reporting may only be switched off explicitly.
   };

   /// One path the run could not read, and why (spec §10: skip, count,
   /// **report**). Owner ruling, 2026-12-24: a skipped path is not merely
   /// counted — it is listed, because a gap the reader cannot see is the one
   /// kind a report must not have. The reason is the platform's own words
   /// where the stage has them, and empty where it does not.
   struct UnreadablePath
   {
         std::filesystem::path path {}; ///< The path that could not be read.
         std::string reason {};         ///< Platform's words, or empty.
   };

   /// Whether the walk itself could start — distinct from what the walk found.
   enum class WalkStatus
   {
      Ok,          ///< The root was walkable; see the counts for what it held.
      RootMissing, ///< No such path. Reported, not thrown.
      RootNotADirectory ///< A file, or a link: the caller asked for a
                        ///< directory.
   };

   /// Everything one walk produced. `entries` is sorted by path, so two runs on
   /// an unchanged tree produce identical output — the property the determinism
   /// test in §11 depends on.
   struct WalkReport
   {
         WalkStatus status {
            WalkStatus::Ok
         }; ///< Whether the root could be walked at all.
         std::vector<Entry> entries; ///< Every discovered path, sorted.
         std::size_t visited_directories {
            0
         }; ///< Directories actually descended into.
         std::size_t unreadable_directories {
            0
         }; ///< Skipped and counted, never fatal (§10).
         /// Every directory that could not be opened, with the platform's
         /// reason — the listed half of the count above (owner ruling,
         /// 2026-12-24), sorted by path so two runs agree byte for byte.
         std::vector<UnreadablePath> unreadables {};
         std::size_t hidden_entries {
            0
         }; ///< Counted only when they are not included.
   };

   /**
    * @brief Walk one root and report what is there.
    *
    * Never follows a symlink, at any depth (§10). Does not throw for filesystem
    * errors: an unreadable directory is counted in `unreadable_directories` and
    * traversal continues, because an audit tool that stops at the first
    * permission error is worse than one that reports the gap.
    *
    * @param root The directory to walk; its own kind is reported as an entry.
    * @param options Defaults follow spec §10.
    * @return The report. `status` says whether `root` was walkable at all.
    */
   [[nodiscard]] WalkReport walk(const std::filesystem::path& root,
                                 const WalkOptions& options = {});
} // namespace fdf

#endif // FDF_WALK_HPP
