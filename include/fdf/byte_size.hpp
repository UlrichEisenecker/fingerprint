// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file byte_size.hpp
 * @brief Parsing a byte count from a command-line word, with binary suffixes.
 *
 * Shared because the suite's tools take tunable sizes and a parser written
 * three times is a parser that disagrees three ways about "512K".
 */
#ifndef FDF_BYTE_SIZE_HPP
#define FDF_BYTE_SIZE_HPP

#include <charconv>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <system_error>

namespace fdf
{
   /**
    * @brief Parse a byte count: `512`, `512K`, `4M`, `2G`, case-insensitive
    * suffix.
    *
    * Suffixes are binary (1024), matching how memory and block sizes are
    * usually meant rather than the decimal reading `du` would give. Refusing
    * anything malformed is the point: a mistyped size that silently became 0
    * would turn a tuning run into a full re-read of the tree, and the owner
    * would not be told.
    *
    * @param text The word to parse.
    * @return The byte count, or nothing when the word is not a byte count.
    */
   [[nodiscard]] inline std::optional<std::size_t>
   parse_byte_size(std::string_view text)
   {
      if (text.empty())
      {
         return std::nullopt;
      }

      unsigned long long value = 0;
      const auto parsed =
         std::from_chars(text.data(), text.data() + text.size(), value);
      if (parsed.ec != std::errc {} || parsed.ptr == text.data())
      {
         return std::nullopt;
      }
      std::size_t consumed = static_cast<std::size_t>(parsed.ptr - text.data());

      unsigned long long multiplier = 1;
      if (consumed < text.size())
      {
         const char suffix = text[consumed];
         const char lowered = (suffix >= 'A' && suffix <= 'Z') ?
                                 static_cast<char>(suffix - 'A' + 'a') :
                                 suffix;
         switch (lowered)
         {
            case 'k':
               multiplier = 1024ULL;
               break;
            case 'm':
               multiplier = 1024ULL * 1024ULL;
               break;
            case 'g':
               multiplier = 1024ULL * 1024ULL * 1024ULL;
               break;
            default:
               return std::nullopt;
         }
         ++consumed;
         if (consumed != text.size())
         {
            return std::nullopt;
         }
         if (value >
             std::numeric_limits<unsigned long long>::max() / multiplier)
         {
            return std::nullopt; // would have overflowed before the cast
         }
         value *= multiplier;
      }

      if (value > std::numeric_limits<std::size_t>::max())
      {
         return std::nullopt;
      }
      return static_cast<std::size_t>(value);
   }
} // namespace fdf

#endif // FDF_BYTE_SIZE_HPP
