// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file digest.cpp
 * @brief Head-probe hashing (spec §5) on OpenSSL's EVP interface.
 */
#include <fdf/digest.hpp>

#include <openssl/evp.h>

#include <fstream>
#include <memory>
#include <vector>

namespace
{
   /// EVP contexts are reference-counted C objects; this makes the cleanup
   /// unconditional.
   struct ContextDeleter
   {
         void operator()(EVP_MD_CTX* ctx) const
         {
            EVP_MD_CTX_free(ctx);
         }
   };
   using ContextPtr = std::unique_ptr<EVP_MD_CTX, ContextDeleter>;

   /// Read at most `limit` bytes and feed them to `ctx`; false if reading
   /// failed part-way.
   bool feed_head(std::istream& in,
                  EVP_MD_CTX* ctx,
                  std::size_t limit,
                  std::uintmax_t& read)
   {
      std::vector<char> buffer(64 * 1024);
      std::size_t remaining = limit;
      while (remaining > 0 && in.good())
      {
         const std::streamsize want = static_cast<std::streamsize>(
            remaining < buffer.size() ? remaining : buffer.size());
         in.read(buffer.data(), want);
         const std::streamsize got = in.gcount();
         if (got > 0)
         {
            EVP_DigestUpdate(ctx, buffer.data(), static_cast<std::size_t>(got));
            remaining -= static_cast<std::size_t>(got);
            read += static_cast<std::uintmax_t>(got);
         }
         if (in.bad())
         {
            return false;
         }
      }
      return true;
   }
   std::optional<fdf::HashResult>
   hash_limited(const std::filesystem::path& path, std::size_t head_bytes)
   {
      std::ifstream in { path, std::ios::binary };
      if (!in.is_open())
      {
         return std::nullopt;
      }
      std::uintmax_t read = 0;

      ContextPtr ctx { EVP_MD_CTX_new() };
      if (ctx == nullptr ||
          EVP_DigestInit_ex(ctx.get(), EVP_sha256(), nullptr) != 1)
      {
         return std::nullopt;
      }
      if (head_bytes > 0 && !feed_head(in, ctx.get(), head_bytes, read))
      {
         return std::nullopt;
      }

      // OpenSSL writes unsigned char; the core's identity type is std::byte.
      // The conversion is done here rather than by a cast that would hide where
      // the representation changes.
      unsigned char raw[EVP_MAX_MD_SIZE] {};
      unsigned int length = 0;
      if (EVP_DigestFinal_ex(ctx.get(), raw, &length) != 1 ||
          length != fdf::kDigestSize)
      {
         return std::nullopt;
      }

      fdf::Digest digest {};
      for (std::size_t i = 0; i < fdf::kDigestSize; ++i)
      {
         digest[i] = static_cast<std::byte>(raw[i]);
      }
      return fdf::HashResult { .digest = digest, .bytes_read = read };
   }
} // namespace

namespace fdf
{
   std::optional<HashResult> head_digest(const std::filesystem::path& path,
                                         std::size_t head_bytes)
   {
      return hash_limited(path, head_bytes);
   }

   std::optional<HashResult> full_digest(const std::filesystem::path& path)
   {
      // Largest representable limit: the loop stops at end of file, so this
      // reads the whole file and costs exactly what reading the whole file
      // costs.
      return hash_limited(path, static_cast<std::size_t>(-1));
   }
} // namespace fdf
