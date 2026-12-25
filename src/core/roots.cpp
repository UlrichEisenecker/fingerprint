// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file roots.cpp
 * @brief Implementation of the two-root overlap check, exact and with the
 * owner's case probe (D27, D30).
 */
#include <fdf/identity.hpp>
#include <fdf/roots.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>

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
      /// How many files the probe examines before giving up. The owner's
      /// number: enough to find one probeable name, few enough to be
      /// invisible next to the scan that follows.
      constexpr std::size_t kProbeFileLimit { 100 };

      /// How many leading bytes the content comparison reads when the
      /// platform gives no identity numbers (NTFS under MinGW: exactly the
      /// platform the probe exists for).
      constexpr std::size_t kProbeHeadBytes { 4096 };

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

      /// ASCII-lowercase one spelling. Deliberately ASCII-only and
      /// deliberate about it: Unicode case folding has rules (Turkish dotless
      /// i, final sigma) that differ per locale, and a probe must not change
      /// its answer with the environment it runs in. Directory names that
      /// differ only beyond ASCII are rarer than the limitation is surprising.
      std::string fold_ascii(std::string_view text)
      {
         std::string folded { text };
         for (char& character : folded)
         {
            if (character >= 'A' && character <= 'Z')
            {
               character = static_cast<char>(character - 'A' + 'a');
            }
         }
         return folded;
      }

      /// One path, rebuilt component by component with every component's
      /// spelling folded — the shape the folded comparison runs on.
      std::filesystem::path fold_case(const std::filesystem::path& path)
      {
         std::filesystem::path folded {};
         for (const auto& part : path)
         {
            folded /= fold_ascii(part.string());
         }
         return folded;
      }

      /// The owner's flip rule (2026-12-24): fully upper-cased when the text
      /// contains lower case, fully lower-cased when it is already all upper
      /// case. A text with no letters at all yields itself back — no variant
      /// exists, and the caller skips it.
      std::string flip_case(std::string_view text)
      {
         const bool has_lower =
            text.find_first_of("abcdefghijklmnopqrstuvwxyz") !=
            std::string_view::npos;
         std::string flipped { text };
         // Only letters in the OPPOSITE case move; letters already in the
         // target case stay. The first version added one offset in both
         // branches, which walked letters past 'Z' and 'a' into punctuation
         // and digits ('P' became '0') — the probe then read its own ENOENT
         // as proof of case sensitivity. The unit test caught it in one
         // run; this sentence exists so the next reader does not "fix" it
         // back into a single offset.
         const bool to_upper = has_lower;
         for (char& character : flipped)
         {
            if (character >= 'a' && character <= 'z' && to_upper)
            {
               character = static_cast<char>(character - ('a' - 'A'));
            }
            else if (character >= 'A' && character <= 'Z' && !to_upper)
            {
               character = static_cast<char>(character + ('a' - 'A'));
            }
         }
         return flipped;
      }

      /// Up to @p limit leading bytes of a file, or nothing when it cannot
      /// be read — the content half of the probe's same-file test.
      std::string read_head(const std::filesystem::path& path,
                            std::size_t limit)
      {
         std::ifstream in { path, std::ios::binary };
         if (!in)
         {
            return {};
         }
         std::string head {};
         char buffer[512] {};
         while (head.size() < limit)
         {
            const auto want =
               std::min<std::size_t>(sizeof buffer, limit - head.size());
            in.read(buffer, static_cast<std::streamsize>(want));
            const auto got = static_cast<std::size_t>(in.gcount());
            head.append(buffer, got);
            if (got < want)
            {
               break; // eof or a read error; the caller judges the result
            }
         }
         return head;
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

   CaseBehaviour probe_case_behaviour(const std::filesystem::path& root)
   {
      std::error_code ec {};
      std::size_t examined = 0;
      std::filesystem::recursive_directory_iterator it { root, ec };
      const std::filesystem::recursive_directory_iterator end {};
      for (; it != end && examined < kProbeFileLimit; it.increment(ec))
      {
         if (ec)
         {
            break; // a denied corner ends the probe; the answer is Unknown
         }
         const auto candidate = it->path();
         std::error_code sec {};
         if (!it->is_regular_file(sec) || sec)
         {
            continue;
         }
         const std::string original_text { candidate.string() };
         const std::string flipped_text { flip_case(original_text) };
         if (flipped_text == original_text)
         {
            continue; // no letters, or the flip changed nothing: unprobeable
         }
         ++examined;
         const std::filesystem::path flipped { flipped_text };

         // The original must still be statable; if it is not, the tree
         // moved under the probe and the candidate proves nothing.
         std::error_code oec {};
         const auto original_status = std::filesystem::status(candidate, oec);
         if (oec ||
             original_status.type() != std::filesystem::file_type::regular)
         {
            continue;
         }

         std::error_code fec {};
         const auto flipped_status = std::filesystem::status(flipped, fec);
         if (fec)
         {
            // The sound negative: a case-INsensitive lookup cannot miss a
            // name that provably exists. Any other refusal is not evidence
            // of anything, and Unknown is the only honest answer.
            if (fec == std::errc::no_such_file_or_directory)
            {
               return CaseBehaviour::Sensitive;
            }
            return CaseBehaviour::Unknown;
         }
         if (flipped_status.type() != std::filesystem::file_type::regular)
         {
            continue; // bizarre; keep looking at the next candidate
         }

         // The same file? Identity first, where the platform gives it.
         const auto original_id = identity_of(candidate);
         const auto flipped_id = identity_of(flipped);
         if (original_id.known && flipped_id.known)
         {
            return (original_id.device == flipped_id.device &&
                    original_id.inode == flipped_id.inode) ?
                      CaseBehaviour::Insensitive :
                      CaseBehaviour::Sensitive;
         }

         // No identity numbers (MinGW under Windows): the owner's content
         // comparison — same size and same leading bytes is the same file
         // for every practical purpose here. The head-only comparison is
         // the heuristic's ceiling, recorded rather than hidden: two
         // coexisting case-differing files would have to share a size AND
         // 4 KiB of leading bytes to fool it.
         std::error_code zec {};
         const auto original_size = std::filesystem::file_size(candidate, zec);
         const auto flipped_size = std::filesystem::file_size(flipped, zec);
         if (zec || original_size == 0)
         {
            continue; // unreadable size, or an empty file: empty files share
                      // their one content by definition, and without
                      // identity numbers nothing proves same-or-not
         }
         if (original_size != flipped_size)
         {
            return CaseBehaviour::Sensitive;
         }
         const auto original_head = read_head(candidate, kProbeHeadBytes);
         const auto flipped_head = read_head(flipped, kProbeHeadBytes);
         if (original_head.empty() || flipped_head.empty())
         {
            continue; // unreadable: inconclusive for this candidate
         }
         return (original_head == flipped_head) ? CaseBehaviour::Insensitive :
                                                  CaseBehaviour::Sensitive;
      }
      return CaseBehaviour::Unknown;
   }

   RootComparison compare_roots(const std::filesystem::path& first,
                                const std::filesystem::path& second)
   {
      const RootOverlap exact = classify_root_overlap(first, second);
      if (exact != RootOverlap::Disjoint)
      {
         return RootComparison { .overlap = exact,
                                 .casing = CaseBehaviour::NotNeeded };
      }

      // The exact verdict is Disjoint; the question is whether the two
      // spellings could name the same directory (or a nesting) once case is
      // folded. Only then does the filesystem get asked anything.
      const auto folded_first = fold_case(expanded_root(first));
      const auto folded_second = fold_case(expanded_root(second));
      const bool folded_equal = folded_first == folded_second;
      const bool first_inside_folded =
         is_component_prefix(folded_second, folded_first);
      const bool second_inside_folded =
         is_component_prefix(folded_first, folded_second);
      if (!folded_equal && !first_inside_folded && !second_inside_folded)
      {
         return RootComparison { .overlap = RootOverlap::Disjoint,
                                 .casing = CaseBehaviour::NotNeeded };
      }

      const CaseBehaviour behaviour = probe_case_behaviour(first);
      if (behaviour != CaseBehaviour::Insensitive)
      {
         // Sensitive: the spellings really are different directories.
         // Unknown: the exact verdict stands, and the tool warns.
         return RootComparison { .overlap = RootOverlap::Disjoint,
                                 .casing = behaviour };
      }
      if (folded_equal)
      {
         return RootComparison { .overlap = RootOverlap::Identical,
                                 .casing = behaviour };
      }
      return RootComparison { .overlap = first_inside_folded ?
                                            RootOverlap::FirstInsideSecond :
                                            RootOverlap::SecondInsideFirst,
                              .casing = behaviour };
   }
} // namespace fdf