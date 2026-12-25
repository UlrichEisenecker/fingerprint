// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file scratch.hpp
 * @brief Self-cleaning scratch tree shared by the suite's tests.
 *
 * Kept under its own temp-directory prefix so the `fp` suite's fixtures and
 * these can never remove each other's directories, and shared through a header
 * rather than copied into every test file — four more test files are planned
 * for the core, and four copies of a fixture drift.
 */
#ifndef FDF_TESTS_SCRATCH_HPP
#define FDF_TESTS_SCRATCH_HPP

#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>

namespace fdf
{
   namespace testing
   {
      /// A directory that exists for the duration of one test and is then gone.
      class Scratch
      {
         public:
            explicit Scratch(std::string name)
            {
               path_ = std::filesystem::temp_directory_path() / "fdf-tests" /
                       std::move(name);
               std::error_code ec;
               std::filesystem::remove_all(path_, ec);
               std::filesystem::create_directories(path_, ec);
            }
            ~Scratch()
            {
               std::error_code ec;
               std::filesystem::remove_all(path_, ec);
            }
            Scratch(const Scratch&) = delete;
            Scratch& operator=(const Scratch&) = delete;

            [[nodiscard]] const std::filesystem::path& root() const
            {
               return path_;
            }

            /// Create a file of the given size under `relative`, filled with
            /// `fill`.
            void write(const std::string& relative,
                       std::size_t bytes,
                       char fill = 'x') const
            {
               write_bytes(relative, std::string(bytes, fill));
            }

            /// Create a file with exactly this content — for tests where the
            /// bytes are the subject.
            void write_bytes(const std::string& relative,
                             const std::string& content) const
            {
               const auto target = path_ / std::filesystem::path(relative);
               std::filesystem::create_directories(target.parent_path());
               std::ofstream out(target, std::ios::binary);
               out.write(content.data(),
                         static_cast<std::streamsize>(content.size()));
            }

            /// Copy `from` over `to`, whatever `to` already is.
            ///
            /// Not `copy_file` with `overwrite_existing`: MinGW-w64's
            /// implementation of that option reports "File exists" and
            /// copies nothing (measured 2026-12-19, GCC 14.2.0), which
            /// would fail tests for an environment reason. Removing the
            /// destination first is the portable spelling; a missing
            /// destination is simply copied.
            void overwrite_copy(const std::string& from,
                                const std::string& to) const
            {
               const auto source = path_ / std::filesystem::path(from);
               const auto target = path_ / std::filesystem::path(to);
               std::error_code ec;
               std::filesystem::remove(target, ec);
               std::filesystem::copy_file(source, target);
            }

         private:
            std::filesystem::path path_;
      };
   } // namespace testing
} // namespace fdf

#endif // FDF_TESTS_SCRATCH_HPP
