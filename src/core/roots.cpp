// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file roots.cpp
 * @brief Implementation of the two-root overlap check.
 */
#include <fdf/roots.hpp>

namespace fdf
{
   std::filesystem::path expanded_root(const std::filesystem::path& root)
   {
      // D25's shape, not a bare weakly_canonical(): absolute() first, so
      // both operands resolve from the same starting point on every
      // standard library (libstdc++ and libc++ disagree about bare
      // relative paths, and the comparison must not inherit that).
      return std::filesystem::weakly_canonical(std::filesystem::absolute(root));
   }

   namespace
   {
      /// Whether @p prefix stands at the start of @p whole, compared one
      /// path component at a time — never as a string prefix, where the
      /// sibling pair `a` / `ab` would falsely contain each other.
      bool is_component_prefix(const std::filesystem::path& prefix,
                               const std::filesystem::path& whole)
      {
         auto whole_it = whole.begin();
         for (const auto& part : prefix)
         {
            if (whole_it == whole.end() || *whole_it != part)
            {
               return false;
            }
            ++whole_it;
         }
         return true;
      }
   } // namespace

   RootOverlap classify_root_overlap(const std::filesystem::path& first,
                                     const std::filesystem::path& second)
   {
      const auto expanded_first = expanded_root(first);
      const auto expanded_second = expanded_root(second);
      if (expanded_first == expanded_second)
      {
         return RootOverlap::Identical;
      }
      // A component-wise prefix is the OUTER path: first standing at the
      // start of second means second lies within first, not the other way
      // round. The first version of this file had the two returns the wrong
      // way and the CLI tests caught it within minutes.
      if (is_component_prefix(expanded_second, expanded_first))
      {
         return RootOverlap::FirstInsideSecond;
      }
      if (is_component_prefix(expanded_first, expanded_second))
      {
         return RootOverlap::SecondInsideFirst;
      }
      return RootOverlap::Disjoint;
   }
} // namespace fdf