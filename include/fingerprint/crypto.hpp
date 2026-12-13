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
   inline constexpr std::size_t kDigestSize { 32 };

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
    * @brief Serialises a digest as its canonical printable form: 64 lowercase
    *        hexadecimal characters.
    *
    * Hexadecimal is the only representation worth naming, so the function name
    * does not repeat it — this joins the `to_string` family that C++ code
    * already expects by name.
    *
    * It is deliberately **not** an overload of `std::to_string`: adding a
    * declaration to namespace `std` is ill-formed ([namespace.std] admits only
    * certain specialisations).
    *
    * **Unlike `to_string(ErrorStage)`, this overload is not reachable by ADL.**
    * Measured: an unqualified call from outside this namespace does not compile
    * for a `Digest`, because the alias is `std::array<std::byte, kDigestSize>`
    * and its only associated namespace is `std` — never `fingerprint`. Callers
    * outside this namespace must qualify (`fingerprint::to_string`) or write
    * `using fingerprint::to_string;`, as the tests do. Inside the library,
    * ordinary unqualified lookup finds it. The enum overload needs neither: a
    * scoped enum declared in `fingerprint` makes that an associated
    * namespace, so ADL does reach `to_string(ErrorStage)` from anywhere.
    *
    * Renamed from `digest_to_hex_string` on 2026-12-10 by owner decision (D12);
    * a breaking change to the public interface, accepted while the surface is
    * still small.
    *
    * @param digest The 32-byte canonical digest.
    * @return Exactly `kHexDigestSize` (64) characters, no whitespace, no
    * newline.
    */
   [[nodiscard]] std::string to_string(const Digest& digest);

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
