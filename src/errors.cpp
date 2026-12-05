// SPDX-License-Identifier: MIT
/**
 * @file errors.cpp
 * @brief Diagnostic wording shared by the error path.
 */
#include "fingerprint/errors.hpp"

namespace fingerprint {

const char* to_string(ErrorStage stage) noexcept {
  switch (stage) {
    case ErrorStage::ArgumentParsing:
      return "usage";
    case ErrorStage::Input:
      return "input";
    case ErrorStage::Hashing:
      return "hashing";
    case ErrorStage::Output:
      return "output";
    case ErrorStage::Unknown:
      break;
  }
  return "error";
}

}  // namespace fingerprint
