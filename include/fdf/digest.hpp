// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file digest.hpp
 * @brief The core's hash interface: a fixed-size identity, and how to obtain
 * one (§6).
 *
 * `Digest` is the key everything else is grouped by. Hex strings are never used
 * as keys — they are a rendering of a digest, three times the size, and
 * comparing them would put formatting decisions in the middle of the algorithm.
 */
#ifndef FDF_DIGEST_HPP
#define FDF_DIGEST_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>

namespace fdf
{
   /// SHA-256 result, as the 32 bytes it is.
   using Digest = std::array<std::byte, 32>;

   /// Length of a digest in bytes.
   inline constexpr std::size_t kDigestSize { 32 };

   /// The result of hashing a file: its digest, and what it cost to obtain.
   ///
   /// Shared by the head probe and the full hash so that the two cannot be
   /// reported differently — the cost of a run is only comparable if both
   /// stages count bytes the same way.
   struct HashResult
   {
         Digest digest {};                ///< SHA-256 of the bytes read.
         std::uintmax_t bytes_read { 0 }; ///< Actually read, not requested.
   };

   /**
    * @brief Hash the first `head_bytes` of a file, reading no further.
    *
    * This is the head probe of §5: its job is to discard files that cannot be
    * duplicates *cheaply*, so a file larger than the probe is never read whole
    * here. Two files that share a prefix share this digest whether or not they
    * are equal — which is precisely why §5 follows up with a full hash for
    * whatever survives, rather than trusting the probe to decide.
    *
    * @param path File to read.
    * @param head_bytes How much of it to read; zero reads nothing.
    * @return The probe and its cost, or nothing if the file could not be
    * read at all.
    *
    * The byte count is reported rather than inferred because a run's cost is
    * the number one would compare against a different window, and an estimate
    * built from file sizes would disagree with it on every short and unreadable
    * file.
    */
   [[nodiscard]] std::optional<HashResult>
   head_digest(const std::filesystem::path& path, std::size_t head_bytes);

   /**
    * @brief Hash an entire file.
    *
    * §5 reserves this for what survives the funnel, and the reason is
    * arithmetic rather than architecture: reading every file whole is the cost
    * the rest of the design exists to avoid.
    *
    * @param path File to read in full.
    * @return The digest and the bytes it cost, or nothing if the file could not
    * be read.
    */
   [[nodiscard]] std::optional<HashResult>
   full_digest(const std::filesystem::path& path);
} // namespace fdf

#endif // FDF_DIGEST_HPP
