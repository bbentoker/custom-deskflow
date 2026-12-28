/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "platform/MSWindowsSwipeNavigation.h"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include <algorithm>
#include <array>

namespace {

// momentum events arrive every 10-20 ms
constexpr auto kPause = std::chrono::milliseconds(200);

std::wstring programOf(HWND window)
{
  DWORD processId = 0;
  GetWindowThreadProcessId(window, &processId);
  HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
  if (process == nullptr) {
    return {};
  }
  std::array<wchar_t, 1024> path{};
  auto size = static_cast<DWORD>(path.size());
  const bool ok = QueryFullProcessImageNameW(process, 0, path.data(), &size) != 0;
  CloseHandle(process);
  return ok ? std::wstring(path.data(), size) : std::wstring();
}

} // namespace

bool MSWindowsSwipeNavigation::supports(const std::wstring &program, const std::wstring &windowClass)
{
  static const std::array<const wchar_t *, 9> kBrowsers = {L"brave.exe",   L"chrome.exe", L"msedge.exe",
                                                           L"firefox.exe", L"opera.exe",  L"vivaldi.exe",
                                                           L"arc.exe",     L"zen.exe",    L"chromium.exe"};

  const auto slash = program.find_last_of(L"\\/");
  const std::wstring name = slash == std::wstring::npos ? program : program.substr(slash + 1);

  // the desktop and the taskbar belong to explorer.exe too
  if (_wcsicmp(name.c_str(), L"explorer.exe") == 0) {
    return windowClass == L"CabinetWClass";
  }
  return std::any_of(kBrowsers.begin(), kBrowsers.end(), [&name](const wchar_t *browser) {
    return _wcsicmp(name.c_str(), browser) == 0;
  });
}

bool MSWindowsSwipeNavigation::isSupportedUnderCursor()
{
  POINT cursor{};
  if (!GetCursorPos(&cursor)) {
    return false;
  }
  HWND window = GetAncestor(WindowFromPoint(cursor), GA_ROOT);
  if (window == nullptr) {
    return false;
  }
  std::array<wchar_t, 256> windowClass{};
  GetClassNameW(window, windowClass.data(), static_cast<int>(windowClass.size()));
  return supports(programOf(window), windowClass.data());
}

void MSWindowsSwipeNavigation::navigated(Clock::time_point now)
{
  m_swallowing = true;
  m_last = now;
}

bool MSWindowsSwipeNavigation::swallowsScroll(Clock::time_point now)
{
  if (m_swallowing && now - m_last > kPause) {
    m_swallowing = false;
  }
  m_last = now;
  return m_swallowing;
}
