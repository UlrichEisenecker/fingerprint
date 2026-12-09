// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file test_io.cpp
 * @brief Unit tests for the OS-facing service functions (open input, write
 * result).
 */
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>

#include "fingerprint/crypto.hpp"
#include "fingerprint/errors.hpp"
#include "fingerprint/io.hpp"

namespace
{

   using fingerprint::calculate_fingerprint;
   using fingerprint::digest_to_binary_string;
   using fingerprint::digest_to_hex_string;
   using fingerprint::ErrorStage;
   using fingerprint::ExitCode;
   using fingerprint::FingerprintError;
   using fingerprint::OutputMode;
   using fingerprint::read_input_file;
   using fingerprint::write_output_file;

   /// Self-cleaning scratch directory under the system temp folder.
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

         [[nodiscard]] std::filesystem::path file(std::string_view name) const
         {
            return directory_ / std::string(name);
         }

      private:
         std::filesystem::path directory_;
   };

   void write_text_file(const std::filesystem::path& path,
                        std::string_view text)
   {
      std::ofstream stream(path, std::ios::binary | std::ios::trunc);
      REQUIRE(stream.is_open());
      stream.write(text.data(), static_cast<std::streamsize>(text.size()));
      REQUIRE(stream.good());
   }

   std::string read_whole_file(const std::filesystem::path& path)
   {
      std::ifstream stream(path, std::ios::binary);
      REQUIRE(stream.is_open());
      std::ostringstream buffer;
      buffer << stream.rdbuf();
      return buffer.str();
   }

   fingerprint::Digest digest_of(std::string_view text)
   {
      std::istringstream stream { std::string(text) };
      return calculate_fingerprint(stream);
   }

   std::string hex_of_file(const std::filesystem::path& path)
   {
      std::ifstream stream = read_input_file(path.string());
      return digest_to_hex_string(calculate_fingerprint(stream));
   }

} // namespace

TEST_CASE("read_input_file returns a stream over the file contents")
{
   const TempDir scratch("read");
   const auto path = scratch.file("payload.bin");
   write_text_file(path, "hello fingerprint");

   std::ifstream stream = read_input_file(path.string());
   REQUIRE(stream.is_open());

   std::ostringstream buffer;
   buffer << stream.rdbuf();
   REQUIRE(buffer.str() == "hello fingerprint");
}

TEST_CASE("read_input_file throws a typed Input error for a missing file")
{
   const TempDir scratch("missing");
   const auto path = scratch.file("does-not-exist.bin");

   REQUIRE_THROWS_AS(read_input_file(path.string()), FingerprintError);
   try
   {
      (void)read_input_file(path.string());
      FAIL("expected FingerprintError");
   }
   catch (const FingerprintError& error)
   {
      CHECK(error.stage() == ErrorStage::Input);
      CHECK(error.exit_code() == ExitCode::InputError);
      CHECK_THAT(std::string(error.what()),
                 Catch::Matchers::ContainsSubstring(path.string()));
   }
}

TEST_CASE("an empty file is a valid input")
{
   const TempDir scratch("empty");
   const auto path = scratch.file("empty.bin");
   write_text_file(path, "");

   std::ifstream probe;
   REQUIRE_NOTHROW(probe = read_input_file(path.string()));
   REQUIRE(hex_of_file(path) ==
           "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
}

TEST_CASE("write_output_file writes exactly the 32 binary bytes")
{
   const TempDir scratch("binary-out");
   const auto path = scratch.file("digest.bin");

   const std::string payload = digest_to_binary_string(digest_of("abc"));
   write_output_file(path.string(), payload, OutputMode::Binary);

   const std::string written = read_whole_file(path);
   REQUIRE(written.size() == fingerprint::kDigestSize);
   REQUIRE(written == payload);
}

TEST_CASE("write_output_file writes hex plus one trailing newline")
{
   const TempDir scratch("hex-out");
   const auto path = scratch.file("digest.txt");
   const std::string hex = digest_to_hex_string(digest_of("abc"));

   write_output_file(path.string(), hex, OutputMode::Hex);

   REQUIRE(read_whole_file(path) == hex + "\n");
}

TEST_CASE(
   "write_output_file rejects payloads that do not match the declared mode")
{
   const TempDir scratch("bad-payload");
   const auto path = scratch.file("digest.bin");

   REQUIRE_THROWS_AS(
      write_output_file(path.string(), "too-short", OutputMode::Binary),
      FingerprintError);
   REQUIRE_THROWS_AS(
      write_output_file(path.string(), std::string(64U, 'z'), OutputMode::Hex),
      FingerprintError);
   REQUIRE_FALSE(std::filesystem::exists(path));
}

TEST_CASE(
   "write_output_file reports an uncreatable destination as an Output error")
{
   const auto path = std::filesystem::temp_directory_path() /
                     "fingerprint-tests-definitely-missing" / "digest.bin";

   try
   {
      write_output_file(path.string(),
                        std::string(fingerprint::kDigestSize, '\0'),
                        OutputMode::Binary);
      FAIL("expected FingerprintError");
   }
   catch (const FingerprintError& error)
   {
      CHECK(error.stage() == ErrorStage::Output);
      CHECK(error.exit_code() == ExitCode::OutputError);
   }
}
