// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file identity.cpp
 * @brief POSIX implementation of the identity capability module (§3).
 *
 * Two platform calls, both optional: `lstat` for identity and `statfs` for the
 * filesystem type behind `hard_link_support`. Availability is probed with
 * `__has_include` rather than assumed from a platform macro — the walker's
 * tests were once disabled by a macro that one of the two toolchains does not
 * define, and a guard that silently removes a test is worse than no guard.
 * One deliberate exception: MinGW-w64 ships <sys/stat.h> without the `lstat`
 * symbol, so there the header probe alone would lie, and `_WIN32` is excluded
 * explicitly. `identity_of` then answers "unknown" — the design's honest
 * answer — and classification counts every member as a distinct file.
 *
 * Where neither is available, every function answers "unknown". That is the
 * whole design: a caller can always act on an answer, and can never mistake an
 * absence of information for a fact.
 */
#include <fdf/identity.hpp>

#include <string>

#if __has_include(<sys/stat.h>) && !defined(_WIN32)
#include <sys/stat.h>
#define FDF_HAVE_LSTAT 1
#endif

// macOS reports a filesystem *name*; Linux reports a numeric magic. Same
// question, two shapes, so the platform is discriminated as well as the header
// probed — <sys/mount.h> exists on both and means different things.
#if defined(__APPLE__) &&                                                      \
   __has_include(<sys/param.h>) && __has_include(<sys/mount.h>)
#include <sys/mount.h>
#include <sys/param.h>
#define FDF_FS_TYPE_BY_NAME 1
#elif defined(__linux__) && __has_include(<sys/statfs.h>)
#include <sys/statfs.h>
#define FDF_FS_TYPE_BY_MAGIC 1
#endif

// Compiled only where they are called. On the platform that does not read a
// filesystem *name* these two are dead code, and `-Werror=unused-function`
// makes dead code a build failure rather than a footnote — which is exactly how
// CI found this, since a macOS build never compiles that branch out.
#if defined(FDF_FS_TYPE_BY_NAME)
namespace
{
   /// Filesystem types whose identity numbers are known to be meaningful.
   /// Conservative on purpose: an entry here is a claim, and a claim that is
   /// wrong would let the tools report a hard link that is not one.
   bool supports_by_name(const std::string& type)
   {
      return type == "apfs" || type == "hfs" || type == "zfs" ||
             type == "ext4" || type == "btrfs" || type == "xfs" ||
             type == "nfs";
   }

   bool refuses_by_name(const std::string& type)
   {
      // These give files an inode number that does not identify them (§3):
      // detection must be refused rather than approximated.
      return type == "exfat" || type == "ntfs" || type == "msdos" ||
             type == "webdav" || type == "smbfs" || type == "afpfs";
   }
} // namespace
#endif // FDF_FS_TYPE_BY_NAME

namespace fdf
{
   FileIdentity identity_of(const std::filesystem::path& path)
   {
#ifdef FDF_HAVE_LSTAT
      struct ::stat info {};
      // lstat, never stat: a link must report itself, not its target (§10).
      if (::lstat(path.c_str(), &info) == 0)
      {
         return FileIdentity { .known = true,
                               .device =
                                  static_cast<std::uintmax_t>(info.st_dev),
                               .inode =
                                  static_cast<std::uintmax_t>(info.st_ino) };
      }
#endif
      (void)path; // unused where lstat is unavailable (e.g. MinGW-w64)
      return FileIdentity {};
   }

   HardLinkSupport hard_link_support(const std::filesystem::path& root)
   {
#ifdef FDF_FS_TYPE_BY_NAME
      struct ::statfs info {};
      if (::statfs(root.c_str(), &info) != 0)
      {
         return HardLinkSupport::Unknown;
      }
      const std::string type { info.f_fstypename };
      if (refuses_by_name(type))
      {
         return HardLinkSupport::Unsupported;
      }
      return supports_by_name(type) ? HardLinkSupport::Supported :
                                      HardLinkSupport::Unknown;
#elif defined(FDF_FS_TYPE_BY_MAGIC)
      struct ::statfs info {};
      if (::statfs(root.c_str(), &info) != 0)
      {
         return HardLinkSupport::Unknown;
      }
      switch (static_cast<long>(info.f_type))
      {
         case 0xEF53:     // ext2/3/4
         case 0x9123683E: // btrfs
         case 0x58465342: // xfs
            return HardLinkSupport::Supported;
         default:
            // Anything else — overlay filesystems, exotic network types — is
            // not proven either way, and Unknown is the answer that does not
            // pretend otherwise.
            return HardLinkSupport::Unknown;
      }
#else
      (void)root;
      return HardLinkSupport::Unknown;
#endif
   }
} // namespace fdf
