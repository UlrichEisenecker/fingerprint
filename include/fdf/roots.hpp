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
    * Measured the same day on NTFS under MinGW (Win-side agent): the
    * expansion there is purely LEXICAL — it returns the given spelling
    * verbatim — so the gap is real on Windows and @c
    * compare_roots() below closes it there with the owner's probe.
    *
    * @param first The first root, as given.
    * @param second The second root, as given.
    * @return The relationship of the two expanded paths.
    */
   [[nodiscard]] RootOverlap
   classify_root_overlap(const std::filesystem::path& first,
                         const std::filesystem::path& second);

   /// What a case probe concluded about a directory's name resolution.
   enum class CaseBehaviour
   {
      NotNeeded,   ///< The exact comparison already decided; case plays no
                   ///< part.
      Insensitive, ///< A case-flipped name resolved to the SAME file: the
                   ///< filesystem folds case in lookups, so spellings that
                   ///< differ only in case name one directory.
      Sensitive,   ///< The case-flipped name did not exist, or answered with
                   ///< a different file: lookups do not fold case here, and
                   ///< case-differing spellings really are different
                   ///< directories.
      Unknown      ///< Nothing probeable was found, or the answers were
                   ///< inconclusive — the tools must warn, never guess.
   };

   /// The overlap verdict together with what the case probe concluded.
   struct RootComparison
   {
         RootOverlap overlap {
            RootOverlap::Disjoint
         }; ///< The verdict, case handling included.
         CaseBehaviour casing {
            CaseBehaviour::NotNeeded
         }; ///< @c Unknown is the one a tool must turn into a warning.
   };

   /**
    * @brief The overlap check the tools actually run: exact first, then the
    * owner's case probe where the spellings could differ by case alone.
    *
    * @c classify_root_overlap() decides by exact component comparison.
    * When that says @c Disjoint but the two expanded paths would be equal —
    * or one would contain the other — after ASCII-case folding, the answer
    * depends on whether the filesystem folds case in lookups, and only the
    * filesystem can say: @c probe_case_behaviour() finds out by opening a
    * file under the first root under a case-flipped name. Insensitive makes
    * the folded verdict stand (the guard fires, as on macOS); Sensitive or
    * Unknown leaves the exact verdict, and @c Unknown additionally tells
    * the tool to warn, per the owner's ruling of 2026-12-24: the check
    * wherever it is necessary and possible, a warning wherever it is
    * necessary but not possible (D30).
    *
    * @param first The first root, as given.
    * @param second The second root, as given.
    * @return The verdict and the probe's conclusion.
    */
   [[nodiscard]] RootComparison
   compare_roots(const std::filesystem::path& first,
                 const std::filesystem::path& second);

   /**
    * @brief The owner's read-only case probe: does this directory fold case
    * in lookups?
    *
    * No write access is involved. Up to 100 regular files under @p root are
    * examined; for the first whose name admits a case variant (the owner's
    * rule: fully upper-cased when the name contains lower case, fully
    * lower-cased otherwise), the variant's path is stat'ed beside the
    * original's. The variant resolving to the SAME file — by identity where
    * the platform gives it, by size and leading bytes otherwise — proves
    * folded lookups; a variant that does not exist proves the opposite (a
    * case-insensitive lookup cannot miss a name that exists); a variant
    * answering with a DIFFERENT file also proves sensitivity — both
    * spellings coexist. Any other refusal, or nothing probeable at all,
    * yields @c CaseBehaviour::Unknown: the one answer that must never be
    * read as "case-sensitive".
    *
    * @param root A directory to probe; typically one of the roots being
    * compared.
    * @return The conclusion. Never throws for filesystem errors.
    */
   [[nodiscard]] CaseBehaviour
   probe_case_behaviour(const std::filesystem::path& root);
} // namespace fdf

#endif // FDF_ROOTS_HPP