// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file roots.hpp
 * @brief The check the two-root tools make before any scan: are these two
 * directories actually comparable?
 *
 * Owner report, 2026-12-24: `fdf-shared . sub` scanned a directory and one
 * of its own subdirectories as two roots, then reported every file under
 * `sub` as a duplicate present on both sides — one physical file, visited
 * once per root. That report is dangerous: a reader who does not know the
 * roots overlap may conclude the listed files can be safely deleted, when
 * each exists exactly once. `fdf-diff` fails the same way in mirror image —
 * every file under the inner root is "on both sides", and the partition's
 * own totals stop adding up. The tools must refuse such a pair before
 * reporting anything.
 */
#ifndef FDF_ROOTS_HPP
#define FDF_ROOTS_HPP

#include <filesystem>

namespace fdf
{
   /// How two roots stand to each other after full expansion.
   enum class RootOverlap
   {
      Disjoint,          ///< Neither contains the other; comparing them means
                         ///< something.
      Identical,         ///< Both expand to the same directory.
      FirstInsideSecond, ///< The first root lies within the second.
      SecondInsideFirst  ///< The second root lies within the first.
   };

   /**
    * @brief Expand one root the way every identity comparison must (D25).
    *
    * `absolute()` first, then `weakly_canonical()`: both operands then
    * enter resolution from the same starting point on every standard
    * library, and symlinks anywhere in the path are resolved instead of
    * being compared as text.
    *
    * @param root The root path exactly as it was given on the command line.
    * @return The expanded path. Throws `std::filesystem::filesystem_error`
    * when the path cannot be resolved.
    */
   [[nodiscard]] std::filesystem::path
   expanded_root(const std::filesystem::path& root);

   /**
    * @brief Classify how two roots stand to each other.
    *
    * Both paths are expanded with @c expanded_root first, so the owner's
    * reported shapes — a subdirectory reached through a relative path, a
    * second root that is a symlink to the first — are all caught. The
    * containment test is component-wise, never a string prefix: a sibling
    * named `ab` beside a root `a` is @c Disjoint, not contained.
    *
    * Known limitation, corrected by measurement 2026-12-24: the
    * comparison itself is per-component exact and folds no case — but on
    * macOS the expansion above already closes the gap for existing
    * directories, because the OS @c realpath() returns the canonical
    * on-disk spelling of every resolved component (measured: @c MixedCase
    * and @c mixedcase both expand to the stored name, so the guard fires).
    * What remains open is wherever the expansion does not consult the
    * filesystem for names — NTFS under MinGW is the candidate, and it is
    * unmeasured. The owner's read-only case-flip probe is the planned
    * answer there; see D27.
    *
    * @param first The first root, as given.
    * @param second The second root, as given.
    * @return The relationship of the two expanded paths.
    */
   [[nodiscard]] RootOverlap
   classify_root_overlap(const std::filesystem::path& first,
                         const std::filesystem::path& second);
} // namespace fdf

#endif // FDF_ROOTS_HPP