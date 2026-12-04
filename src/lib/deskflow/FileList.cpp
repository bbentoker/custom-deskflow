/*
 * Custom Deskflow -- file copy and paste between computers
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "deskflow/FileList.h"

#include "base/Log.h"
#include "common/Settings.h"
#include "deskflow/Clipboard.h"

#include <algorithm>
#include <array>
#include <cctype>

#include <QDir>

namespace deskflow::filelist {

std::vector<std::string> decode(const std::string &text)
{
  std::vector<std::string> paths;
  size_t start = 0;
  while (start <= text.size()) {
    auto end = text.find('\n', start);
    if (end == std::string::npos) {
      end = text.size();
    }
    auto line = text.substr(start, end - start);
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    if (!line.empty()) {
      paths.push_back(std::move(line));
    }
    start = end + 1;
  }
  return paths;
}

std::string encode(const std::vector<std::string> &paths)
{
  std::string text;
  for (const auto &path : paths) {
    if (!text.empty()) {
      text += '\n';
    }
    text += path;
  }
  return text;
}

std::filesystem::path fromUtf8(const std::string &text)
{
  return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

std::string toUtf8(const std::filesystem::path &path)
{
  const auto text = path.u8string();
  return std::string(text.begin(), text.end());
}

bool isSafeRelativePath(const std::string &path)
{
  if (path.empty() || path.front() == '/' || path.find_first_of(":\\") != std::string::npos ||
      path.find('\0') != std::string::npos) {
    return false;
  }
  size_t start = 0;
  while (start <= path.size()) {
    auto end = path.find('/', start);
    if (end == std::string::npos) {
      end = path.size();
    }
    const auto part = path.substr(start, end - start);
    if (part.empty() || part == "." || part == "..") {
      return false;
    }
    start = end + 1;
  }
  return true;
}

std::string windowsSafeName(const std::string &name)
{
  std::string safe;
  safe.reserve(name.size());
  for (const char c : name) {
    const auto u = static_cast<unsigned char>(c);
    safe += (u < 0x20 || std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos) ? '_' : c;
  }
  while (!safe.empty() && (safe.back() == '.' || safe.back() == ' ')) {
    safe.pop_back();
  }
  if (safe.empty()) {
    return "_";
  }

  // device names are reserved with any extension
  static constexpr std::array<std::string_view, 22> kReserved = {
      "CON",  "PRN",  "AUX",  "NUL",  "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7",
      "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"
  };
  std::string stem = safe.substr(0, safe.find('.'));
  std::ranges::transform(stem, stem.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  if (std::ranges::find(kReserved, stem) != kReserved.end()) {
    safe = "_" + safe;
  }
  return safe;
}

std::filesystem::path stagingRoot()
{
#if defined(Q_OS_WIN)
  // the core runs as the system account under the service, so a per-user folder would be the system's
  return fromUtf8((Settings::SystemDir + QStringLiteral("/incoming")).toStdString());
#elif defined(Q_OS_MACOS)
  return fromUtf8(QStringLiteral("%1/Library/Caches/%2/incoming").arg(QDir::homePath(), kAppName).toStdString());
#else
  return fromUtf8(QStringLiteral("%1/.cache/%2/incoming").arg(QDir::homePath(), kAppName).toStdString());
#endif
}

void removeOldTransfers(const std::filesystem::path &root, std::chrono::hours age)
{
  std::error_code error;
  const auto now = std::filesystem::file_time_type::clock::now();
  for (const auto &entry : std::filesystem::directory_iterator(root, error)) {
    std::error_code entryError;
    const auto changed = entry.last_write_time(entryError);
    if (!entryError && now - changed > age) {
      std::filesystem::remove_all(entry.path(), entryError);
      if (entryError) {
        LOG_DEBUG("could not remove old transfer %s: %s", toUtf8(entry.path()).c_str(), entryError.message().c_str());
      } else {
        LOG_DEBUG("removed old transfer %s", toUtf8(entry.path()).c_str());
      }
    }
  }
}

void rewriteClipboard(Clipboard &dst, const IClipboard &src, const std::string &localList)
{
  using enum IClipboard::Format;
  dst.open(0);
  dst.empty();
  if (!localList.empty()) {
    dst.add(FileList, localList);
  } else if (src.open(0)) {
    for (int index = 0; index < static_cast<int>(TotalFormats); ++index) {
      const auto format = static_cast<IClipboard::Format>(index);
      if (format != FileList && src.has(format)) {
        dst.add(format, src.get(format));
      }
    }
    src.close();
  }
  dst.close();
}

} // namespace deskflow::filelist
