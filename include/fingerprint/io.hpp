// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file io.hpp
 * @brief Operating-system interaction: opening input, writing results
 *        (Service layer, blueprint §2 / §3A).
 */
#ifndef FINGERPRINT_IO_HPP
#define FINGERPRINT_IO_HPP

#include <fstream>
#include <string>

#include "fingerprint/errors.hpp"

namespace fingerprint
{

   /// Interpretation of the `content` argument to `write_output_file`.
   enum class OutputMode : int
   {
      Binary, ///< Content is the raw 32-byte digest.
      Hex,    ///< Content is the 64-character hexadecimal rendering.
   };

   /**
    * @brief Opens @p path for binary reading and returns the ready stream.
    *
    * The blueprint contract ("returns an open `std::istream&`") is realised as
    * an owning `std::ifstream` returned by move: a reference to a stream owned
    * by the callee would dangle, so ownership is transferred to the caller
    * instead.
    *
    * @param path Filesystem path of the file to fingerprint.
    * @return An open input stream positioned at the start of the file.
    * @throws FingerprintError with `ErrorStage::Input` if the file cannot be
    *         opened or read (empty files are valid and do not throw).
    */
   [[nodiscard]] std::ifstream read_input_file(const std::string& path);

   /**
    * @brief Writes @p content to @p path, replacing any existing file.
    *
    * @param path Destination file path.
    * @param content Payload: 32 raw bytes for `OutputMode::Binary`, or 64 hex
    *                characters for `OutputMode::Hex`.
    * @param mode Declares which payload form @p content holds; the size is
    *             validated against it before anything is written. Hex output
    * gets a trailing newline (it is meant to be read by humans and tools such
    * as `shasum -c`); binary output is written with no padding.
    * @throws FingerprintError with `ErrorStage::Output` if the payload does not
    *         match @p mode, or if the file cannot be created or fully written.
    */
   void write_output_file(const std::string& path,
                          const std::string& content,
                          OutputMode mode);

} // namespace fingerprint

#endif // FINGERPRINT_IO_HPP
