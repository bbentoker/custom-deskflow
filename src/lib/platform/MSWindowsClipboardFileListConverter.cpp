/*
 * Custom Deskflow -- file copy and paste between computers
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "platform/MSWindowsClipboardFileListConverter.h"

#include "base/Log.h"
#include "deskflow/FileList.h"

#include <shlobj.h>

#include <algorithm>
#include <cstring>

namespace {

std::wstring toWide(const std::string &text, UINT codePage)
{
  const int size = MultiByteToWideChar(codePage, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
  std::wstring wide(size, L'\0');
  MultiByteToWideChar(codePage, 0, text.data(), static_cast<int>(text.size()), wide.data(), size);
  return wide;
}

std::string toUtf8(const std::wstring &wide)
{
  const int size =
      WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
  std::string text(size, '\0');
  WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), text.data(), size, nullptr, nullptr);
  return text;
}

} // namespace

IClipboard::Format MSWindowsClipboardFileListConverter::getFormat() const
{
  return IClipboard::Format::FileList;
}

UINT MSWindowsClipboardFileListConverter::getWin32Format() const
{
  return CF_HDROP;
}

HANDLE MSWindowsClipboardFileListConverter::fromIClipboard(const std::string &data) const
{
  // DROPFILES, then each path as wide characters ending in a null, then one more null
  std::wstring paths;
  for (const auto &path : deskflow::filelist::decode(data)) {
    auto wide = toWide(path, CP_UTF8);
    std::ranges::replace(wide, L'/', L'\\');
    paths += wide;
    paths += L'\0';
  }
  if (paths.empty()) {
    return nullptr;
  }
  paths += L'\0';

  const size_t bytes = sizeof(DROPFILES) + paths.size() * sizeof(wchar_t);
  HGLOBAL global = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes);
  if (global == nullptr) {
    return nullptr;
  }
  auto *drop = static_cast<DROPFILES *>(GlobalLock(global));
  if (drop == nullptr) {
    GlobalFree(global);
    return nullptr;
  }
  drop->pFiles = sizeof(DROPFILES);
  drop->fWide = TRUE;
  std::memcpy(reinterpret_cast<char *>(drop) + sizeof(DROPFILES), paths.data(), paths.size() * sizeof(wchar_t));
  GlobalUnlock(global);
  return global;
}

std::string MSWindowsClipboardFileListConverter::toIClipboard(HANDLE data) const
{
  const auto *drop = static_cast<const DROPFILES *>(GlobalLock(data));
  if (drop == nullptr) {
    LOG_WARN("failed to lock copied files on the clipboard");
    return {};
  }

  const size_t size = GlobalSize(data);
  std::vector<std::string> paths;
  if (drop->pFiles >= sizeof(DROPFILES) && drop->pFiles < size) {
    const auto *start = reinterpret_cast<const char *>(drop) + drop->pFiles;
    const auto *end = reinterpret_cast<const char *>(drop) + size;
    if (drop->fWide) {
      const auto *p = reinterpret_cast<const wchar_t *>(start);
      const auto *last = reinterpret_cast<const wchar_t *>(end);
      while (p < last && *p != L'\0') {
        const auto *stop = std::find(p, last, L'\0');
        paths.push_back(toUtf8(std::wstring(p, stop)));
        p = stop + 1;
      }
    } else {
      const auto *p = start;
      while (p < end && *p != '\0') {
        const auto *stop = std::find(p, end, '\0');
        paths.push_back(toUtf8(toWide(std::string(p, stop), CP_ACP)));
        p = stop + 1;
      }
    }
  }
  GlobalUnlock(data);
  return deskflow::filelist::encode(paths);
}
