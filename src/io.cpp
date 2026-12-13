// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file io.cpp
 * @brief File opening and result writing (Service layer).
 *
 * C++23-baseline dependency: std::ranges::all_of for payload validation
 * (docs/CPP23-COMPATIBILITY.md).
 */
#include "fingerprint/io.hpp"

#include <algorithm>
#include <cerrno>
#include <fstream>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>

#include "fingerprint/crypto.hpp"

namespace fingerprint
{
   namespace
   {

      /// Formats an errno-based reason for diagnostics, e.g. "No such file or
      /// directory".
      std::string system_reason()
      {
         return std::error_code(errno, std::generic_category()).message();
      }

      [[noreturn]] void throw_output(const std::string& message)
      {
         throw FingerprintError(
            ErrorStage::Output, ExitCode::OutputError, message);
      }

      constexpr bool is_hex_character(char character) noexcept
      {
         const bool digit { (character >= '0' && character <= '9') };
         const bool lower_hex_letter { (character >= 'a' && character <= 'f') };
         const bool upper_hex_letter { (character >= 'A' && character <= 'F') };
         return digit || lower_hex_letter || upper_hex_letter;
      }

      // Ranges-based validation: part of the recorded C++23 baseline (see file
      // header).
      bool is_hex_payload(std::string_view content)
      {
         return content.size() == kHexDigestSize &&
                std::ranges::all_of(content, is_hex_character);
      }

   } // namespace

   std::ifstream read_input_file(const std::string& path)
   {
      errno = 0;
      std::ifstream stream(path, std::ios::binary);
      if (!stream.is_open())
      {
         throw FingerprintError(ErrorStage::Input,
                                ExitCode::InputError,
                                "cannot open '" + path + "' (" +
                                   system_reason() + ")");
      }

      // Probe the first byte so permission and I/O problems surface here rather
      // than mid-hash. An empty file legitimately reports eof without failing.
      stream.peek();
      if (stream.bad() || stream.fail())
      {
         const std::string reason { system_reason() };
         stream.clear();
         throw FingerprintError(ErrorStage::Input,
                                ExitCode::InputError,
                                "cannot read '" + path + "' (" + reason + ")");
      }
      stream.clear();
      return stream;
   }

   void write_output_file(const std::string& path,
                          const std::string& content,
                          OutputMode mode)
   {
      if (mode == OutputMode::Binary && content.size() != kDigestSize)
      {
         throw_output("binary payload must be " + std::to_string(kDigestSize) +
                      " bytes, got " + std::to_string(content.size()));
      }
      if (mode == OutputMode::Hex && !is_hex_payload(content))
      {
         throw_output("hex payload must be " + std::to_string(kHexDigestSize) +
                      " hexadecimal characters");
      }

      errno = 0;
      std::ofstream stream(path, std::ios::binary | std::ios::trunc);
      if (!stream.is_open())
      {
         throw_output("cannot create '" + path + "' (" + system_reason() + ")");
      }

      stream.write(content.data(),
                   static_cast<std::streamsize>(content.size()));
      if (mode == OutputMode::Hex)
      {
         stream.put(
            '\n'); // Trailing newline only for the human/tool-readable form.
      }
      stream.flush();
      if (!stream.good())
      {
         throw_output("cannot write '" + path + "' (" + system_reason() + ")");
      }
      stream.close();
      if (stream.fail())
      {
         throw_output("cannot finish writing '" + path + "' (" +
                      system_reason() + ")");
      }
   }

} // namespace fingerprint
