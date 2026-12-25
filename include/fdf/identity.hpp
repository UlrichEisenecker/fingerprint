// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file identity.hpp
 * @brief The capability module spec §3 asks for: what a platform can tell us
 * about a file, and what it cannot.
 *
 * Hard links are their own category (§10), not duplicates, and separating them
 * needs an identity two paths can be compared by. `std::filesystem` does not
 * expose one, so this module owns the only part of the core that touches a
 * platform call.
 *
 * The rule that governs everything here: **degrade to unknown, never guess.**
 * An inode number is meaningful on APFS and ext4 and synthetic on NTFS and
 * exFAT under macOS, so a filesystem that cannot be trusted must say so rather
 * than hand back numbers that look authoritative. `known == false` means "not
 * determined"; it never means "not the same file".
 */
#ifndef FDF_IDENTITY_HPP
#define FDF_IDENTITY_HPP

#include <cstdint>
#include <filesystem>

namespace fdf
{
   /// A file's platform identity, or the honest absence of one.
   struct FileIdentity
   {
         bool known {
            false
         }; ///< False means not determined — never "not the same file".
         std::uintmax_t device {
            0
         }; ///< Device the file lives on; meaningful only when known.
         std::uintmax_t inode {
            0
         }; ///< Inode number; meaningful only when known.
   };

   /// Whether a filesystem can be trusted to give every file a unique, stable
   /// identity.
   enum class HardLinkSupport
   {
      Unknown, ///< Not proven. Reported rather than assumed (§3); never read as
               ///< "no".
      Supported, ///< Identity numbers are meaningful here, so hard links can be
                 ///< detected.
      Unsupported ///< Numbers are synthetic, as on NTFS and exFAT under macOS:
                  ///< claim nothing.
   };

   /**
    * @brief The identity of one path, without following a link.
    *
    * Never follows a symlink, so a link reports its own identity rather than
    * its target's — the distinction §10 depends on when a link is reported
    * instead of processed.
    *
    * @param path Any path; it need not exist.
    * @return The identity, or `known == false` when the platform cannot tell
    * us.
    */
   [[nodiscard]] FileIdentity identity_of(const std::filesystem::path& path);

   /**
    * @brief Whether `root`'s filesystem can be trusted for hard-link detection.
    *
    * Asked per root, never assumed for all of them: one scan may span a local
    * APFS volume and a network share whose identity numbers are not its own.
    *
    * @param root A directory on the filesystem in question.
    * @return Supported, Unsupported or Unknown; a missing or unreadable root
    * yields Unknown.
    */
   [[nodiscard]] HardLinkSupport
   hard_link_support(const std::filesystem::path& root);
} // namespace fdf

#endif // FDF_IDENTITY_HPP
