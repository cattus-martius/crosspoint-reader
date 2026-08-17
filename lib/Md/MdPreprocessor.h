#pragma once

#include <string>

// Preprocesses a Markdown file into plain text suitable for TxtReaderActivity.
// Uses md4c for parsing. Output preserves headings (with underlines),
// lists (bullet points), horizontal rules, and strips inline markup markers.
class MdPreprocessor {
 public:
  // Convert markdown file at srcPath → plain text file at dstPath.
  // Returns true on success.
  static bool convert(const std::string& srcPath, const std::string& dstPath);

  // Returns true if dstPath exists and is newer than srcPath (no re-conversion needed).
  static bool isCacheValid(const std::string& srcPath, const std::string& dstPath);
};
