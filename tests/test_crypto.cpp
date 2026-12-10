// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file test_crypto.cpp
 * @brief Unit tests for the pure hashing logic (NIST / canonical SHA-256
 * vectors).
 */
#include <catch2/catch_test_macros.hpp>

#include <sstream>
#include <string>
#include <string_view>

#include "fingerprint/crypto.hpp"

namespace
{

   using fingerprint::calculate_fingerprint;
   using fingerprint::Digest;
   using fingerprint::digest_to_binary_string;
   using fingerprint::digest_to_hex_string;
   using fingerprint::kDigestSize;
   using fingerprint::kHexDigestSize;

   Digest digest_of(std::string_view text)
   {
      std::istringstream stream { std::string(text) };
      return calculate_fingerprint(stream);
   }

} // namespace

TEST_CASE("empty input matches the canonical SHA-256 vector")
{
   REQUIRE(digest_to_hex_string(digest_of("")) ==
           "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
}

TEST_CASE("\"abc\" matches the canonical SHA-256 vector")
{
   REQUIRE(digest_to_hex_string(digest_of("abc")) ==
           "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

TEST_CASE("input larger than the streaming chunk is hashed in full")
{
   // NIST-style long vector: one million repetitions of 'a'.
   const std::string input(1000000U, 'a');
   REQUIRE(digest_to_hex_string(digest_of(input)) ==
           "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

TEST_CASE("digest_to_hex_string yields 64 lowercase hexadecimal characters")
{
   const std::string hex = digest_to_hex_string(digest_of("fingerprint"));
   REQUIRE(hex.size() == kHexDigestSize);
   for (const char character : hex)
   {
      const bool valid = (character >= '0' && character <= '9') ||
                         (character >= 'a' && character <= 'f');
      REQUIRE(valid);
   }
}

TEST_CASE("digest_to_binary_string yields the raw digest bytes")
{
   const Digest digest = digest_of("abc");
   const std::string raw { digest_to_binary_string(digest) };
   REQUIRE(raw.size() == kDigestSize);
   // First byte of SHA-256("abc") is 0xba.
   REQUIRE(std::to_integer<int>(digest[0]) == 0xba);
   REQUIRE(static_cast<unsigned char>(raw[0]) == 0xba);
}

TEST_CASE(
   "identical content produces identical digests, different content does not")
{
   REQUIRE(digest_to_hex_string(digest_of("same")) ==
           digest_to_hex_string(digest_of("same")));
   REQUIRE(digest_to_hex_string(digest_of("same")) !=
           digest_to_hex_string(digest_of("other")));
}
