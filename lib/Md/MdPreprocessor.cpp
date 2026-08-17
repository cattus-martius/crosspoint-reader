#include "MdPreprocessor.h"

#include <HalStorage.h>
#include <Logging.h>
#include <md4c.h>

#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// Output builder — accumulates rendered plain text
// ---------------------------------------------------------------------------
struct MdOutput {
  std::string text;
  int headingLevel = 0;    // >0 while inside a heading block
  bool inCodeBlock = false;
  bool inListItem = false;
  bool needBullet = false;

  void appendLine(const std::string& line) {
    text += line;
    text += '\n';
  }

  void flush() {}
};

// ---------------------------------------------------------------------------
// md4c callbacks
// ---------------------------------------------------------------------------

static int enterBlock(MD_BLOCKTYPE type, void* detail, void* userdata) {
  auto* out = static_cast<MdOutput*>(userdata);
  switch (type) {
    case MD_BLOCK_H: {
      auto* hd = static_cast<MD_BLOCK_H_DETAIL*>(detail);
      out->headingLevel = hd->level;
      break;
    }
    case MD_BLOCK_HR:
      out->appendLine("────────────────────");
      break;
    case MD_BLOCK_LI:
      out->needBullet = true;
      break;
    case MD_BLOCK_CODE:
      out->inCodeBlock = true;
      break;
    default:
      break;
  }
  return 0;
}

static int leaveBlock(MD_BLOCKTYPE type, void* /*detail*/, void* userdata) {
  auto* out = static_cast<MdOutput*>(userdata);
  switch (type) {
    case MD_BLOCK_H:
      // Add underline under heading
      if (out->headingLevel == 1) {
        out->appendLine("════════════════════");
      } else if (out->headingLevel == 2) {
        out->appendLine("────────────────────");
      }
      out->text += '\n';
      out->headingLevel = 0;
      break;
    case MD_BLOCK_P:
    case MD_BLOCK_LI:
      out->text += '\n';
      break;
    case MD_BLOCK_CODE:
      out->inCodeBlock = false;
      out->text += '\n';
      break;
    default:
      break;
  }
  return 0;
}

static int enterSpan(MD_SPANTYPE /*type*/, void* /*detail*/, void* /*userdata*/) {
  // Ignore span markers (bold, italic, code) — plain text output
  return 0;
}

static int leaveSpan(MD_SPANTYPE /*type*/, void* /*detail*/, void* /*userdata*/) {
  return 0;
}

static int text(MD_TEXTTYPE type, const MD_CHAR* str, MD_SIZE size, void* userdata) {
  auto* out = static_cast<MdOutput*>(userdata);

  if (type == MD_TEXT_SOFTBR || type == MD_TEXT_BR) {
    out->text += '\n';
    return 0;
  }
  if (type == MD_TEXT_NULLCHAR) {
    return 0;
  }

  // Prepend bullet for list items
  if (out->needBullet) {
    out->text += "• ";
    out->needBullet = false;
  }

  // Add heading prefix based on level
  if (out->headingLevel > 0 && out->text.size() > 0 && out->text.back() == '\n') {
    // Only prefix if at start of line
  }

  out->text.append(str, size);
  return 0;
}

static void debugLog(const char* msg, void* /*userdata*/) {
  LOG_ERR("MD", "%s", msg);
}

// ---------------------------------------------------------------------------
// MdPreprocessor implementation
// ---------------------------------------------------------------------------

bool MdPreprocessor::isCacheValid(const std::string& srcPath, const std::string& dstPath) {
  return Storage.exists(dstPath.c_str());
  // TODO: compare timestamps when HalStorage supports it
}

bool MdPreprocessor::convert(const std::string& srcPath, const std::string& dstPath) {
  // Read source file
  HalFile srcFile;
  if (!Storage.openFileForRead("MD", srcPath, srcFile)) {
    LOG_ERR("MD", "Cannot open: %s", srcPath.c_str());
    return false;
  }

  const size_t fileSize = srcFile.size();
  if (fileSize == 0) {
    srcFile.close();
    return false;
  }

  // Read entire file into buffer
  std::vector<char> buf(fileSize + 1, 0);
  srcFile.read(reinterpret_cast<uint8_t*>(buf.data()), fileSize);
  srcFile.close();

  // Parse with md4c
  MdOutput output;
  MD_PARSER parser = {};
  parser.abi_version = 0;
  parser.flags = MD_FLAG_STRIKETHROUGH | MD_FLAG_TABLES;
  parser.enter_block = enterBlock;
  parser.leave_block = leaveBlock;
  parser.enter_span = enterSpan;
  parser.leave_span = leaveSpan;
  parser.text = text;
  parser.debug_log = debugLog;

  const int result = md_parse(buf.data(), static_cast<MD_SIZE>(fileSize), &parser, &output);
  if (result != 0) {
    LOG_ERR("MD", "md4c parse error: %d", result);
    return false;
  }

  // Write output to cache file
  HalFile dstFile;
  if (!Storage.openFileForWrite("MD", dstPath, dstFile)) {
    LOG_ERR("MD", "Cannot write cache: %s", dstPath.c_str());
    return false;
  }

  dstFile.write(reinterpret_cast<const uint8_t*>(output.text.c_str()), output.text.size());
  dstFile.close();

  LOG_DBG("MD", "Converted %s → %s (%zu bytes)", srcPath.c_str(), dstPath.c_str(), output.text.size());
  return true;
}
