// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file crypto.hpp
 * @brief Pure hashing logic (Service layer, blueprint §2 / §3A).
 */
#ifndef FINGERPRINT_CRYPTO_HPP
#define FINGERPRINT_CRYPTO_HPP

#include <array>
#include <cstddef>
#include <iosfwd>
#include <string>

#include "fingerprint/errors.hpp"

namespace fingerprint
{

   /// Size of a SHA-256 digest in bytes (the canonical digest, blueprint §3A).
   inline constexpr std::size_t kDigestSize = 32;

   /// Length of the printable hexadecimal rendering of a digest.
   inline constexpr std::size_t kHexDigestSize { 2 * kDigestSize };

   /// Canonical 32-byte SHA-256 digest.
   using Digest = std::array<std::byte, kDigestSize>;

   /**
    * @brief Computes the SHA-256 fingerprint of an entire input stream.
    *
    * The stream is consumed in fixed-size chunks, so arbitrarily large files
    * are supported without loading them into memory.
    *
    * @param input Open, read-only stream positioned at the start of the data.
    * @return The 32-byte digest.
    * @throws FingerprintError with `ErrorStage::Hashing` if the hash cannot be
    *         computed, or with `ErrorStage::Input` on a mid-stream read
    * failure.
    */
   [[nodiscard]] Digest calculate_fingerprint(std::istream& input);

   /**
    * @brief Serialises a digest as 64 lowercase hexadecimal characters.
    * @param digest The 32-byte canonical digest.
    * @return Exactly `kHexDigestSize` (64) characters, no whitespace, no
    * newline.
    */
   [[nodiscard]] std::string digest_to_hex_string(const Digest& digest);

   /**
    * @brief Serialises a digest as its raw 32 bytes inside a byte container.
    *
    * Provided so the binary form can travel through the same
    * `write_output_file(path, content, mode)` contract as the hex form.
    *
    * @param digest The 32-byte canonical digest.
    * @return Exactly `kDigestSize` (32) bytes.
    */
   [[nodiscard]] std::string digest_to_binary_string(const Digest& digest);

} // namespace fingerprint

#endif // FINGERPRINT_CRYPTO_HPP
