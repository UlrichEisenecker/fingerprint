// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file crypto.cpp
 * @brief SHA-256 fingerprinting via OpenSSL's EVP interface.
 */
#include "fingerprint/crypto.hpp"

#include <openssl/evp.h>

#include <istream>
#include <memory>
#include <vector>

namespace fingerprint
{
   namespace
   {

      /// Streaming chunk size: large enough to be I/O efficient, small enough
      /// to be trivial.
      constexpr std::size_t kChunkBytes = 64u * 1024u;

      /// RAII wrapper for OpenSSL's message-digest context.
      struct EvpMdCtxDeleter
      {
            void operator()(EVP_MD_CTX* ctx) const noexcept
            {
               EVP_MD_CTX_free(ctx);
            }
      };

      using EvpMdCtxPtr = std::unique_ptr<EVP_MD_CTX, EvpMdCtxDeleter>;

      [[noreturn]] void throw_crypto(const std::string& message)
      {
         throw FingerprintError(
            ErrorStage::Hashing, ExitCode::CryptoError, message);
      }

      constexpr char kHexDigits[] { "0123456789abcdef" };

   } // namespace

   Digest calculate_fingerprint(std::istream& input)
   {
      if (input.bad())
      {
         throw FingerprintError(ErrorStage::Input,
                                ExitCode::InputError,
                                "input stream is not readable");
      }

      EvpMdCtxPtr context(EVP_MD_CTX_new());
      if (!context)
      {
         throw_crypto("could not allocate a message-digest context");
      }
      if (EVP_DigestInit_ex(context.get(), EVP_sha256(), nullptr) != 1)
      {
         throw_crypto(
            "could not initialise SHA-256 (OpenSSL provider problem?)");
      }

      std::vector<char> chunk(kChunkBytes);
      for (;;)
      {
         input.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
         const std::streamsize read_bytes { input.gcount() };
         if (read_bytes > 0 &&
             EVP_DigestUpdate(context.get(),
                              chunk.data(),
                              static_cast<std::size_t>(read_bytes)) != 1)
         {
            throw_crypto("could not hash the input");
         }
         if (input.eof())
         {
            break; // Short read that ended at end-of-file: normal termination.
         }
         if (!input)
         {
            input.clear();
            throw FingerprintError(ErrorStage::Input,
                                   ExitCode::InputError,
                                   "read error while hashing the input");
         }
      }

      Digest digest {};
      unsigned int digest_length { 0 };
      if (EVP_DigestFinal_ex(context.get(),
                             reinterpret_cast<unsigned char*>(digest.data()),
                             &digest_length) != 1)
      {
         throw_crypto("could not finalise the SHA-256 digest");
      }
      if (digest_length != kDigestSize)
      {
         throw_crypto("unexpected digest length from OpenSSL");
      }
      return digest;
   }

   std::string digest_to_hex_string(const Digest& digest)
   {
      std::string hex(kHexDigestSize, '\0');
      for (std::size_t index = 0; index < digest.size(); ++index)
      {
         const unsigned int byte = static_cast<unsigned int>(
            std::to_integer<unsigned char>(digest[index]));
         hex[2 * index] = kHexDigits[(byte >> 4U) & 0x0FU];
         hex[2 * index + 1] = kHexDigits[byte & 0x0FU];
      }
      return hex;
   }

   std::string digest_to_binary_string(const Digest& digest)
   {
      return std::string(reinterpret_cast<const char*>(digest.data()),
                         digest.size());
   }

} // namespace fingerprint
