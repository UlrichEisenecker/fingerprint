// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file test_support.hpp
 * @brief Fixtures shared by the tests: a self-cleaning scratch directory plus
 *        whole-file read and write helpers.
 *
 * Extracted verbatim from `tests/test_io.cpp` when `tests/test_main_guards.cpp`
 * needed the same scratch directory. One definition, so the two test binaries
 * cannot drift apart; everything is `inline` because this header has more than
 * one translation unit.
 */
#pragma once

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>

namespace fingerprint::testing
{

   /**
    * @brief Self-cleaning scratch directory under the system temp folder.
    *
    * The directory is removed on construction (so a crashed earlier run cannot
    * leave stale files behind) and again on destruction.
    */
   class TempDir
   {
      public:
         explicit TempDir(std::string_view name)
             : directory_(std::filesystem::temp_directory_path() /
                          "fingerprint-tests" / std::string(name))
         {
            std::error_code ignored;
            std::filesystem::remove_all(directory_, ignored);
            std::filesystem::create_directories(directory_);
         }

         TempDir(const TempDir&) = delete;
         TempDir& operator=(const TempDir&) = delete;

         ~TempDir()
         {
            std::error_code ignored;
            std::filesystem::remove_all(directory_, ignored);
         }

         [[nodiscard]] const std::filesystem::path& path() const noexcept
         {
            return directory_;
         }

         [[nodiscard]] std::filesystem::path file(std::string_view name) const
         {
            return directory_ / std::string(name);
         }

      private:
         std::filesystem::path directory_;
   };

   /// Writes @p text to @p path, truncating it; fails the test if that is not
   /// possible.
   inline void write_text_file(const std::filesystem::path& path,
                               std::string_view text)
   {
      std::ofstream stream(path, std::ios::binary | std::ios::trunc);
      REQUIRE(stream.is_open());
      stream.write(text.data(), static_cast<std::streamsize>(text.size()));
      REQUIRE(stream.good());
   }

   /// Returns the whole file as a string; fails the test if it cannot be read.
   inline std::string read_whole_file(const std::filesystem::path& path)
   {
      std::ifstream stream(path, std::ios::binary);
      REQUIRE(stream.is_open());
      std::ostringstream buffer;
      buffer << stream.rdbuf();
      return buffer.str();
   }

} // namespace fingerprint::testing
