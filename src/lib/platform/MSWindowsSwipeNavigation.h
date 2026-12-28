/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <chrono>
#include <string>

//! Decides where a two-finger flick goes back or forward
/*!
Only web browsers and File Explorer windows: other programs keep plain sideways scrolling.
*/
class MSWindowsSwipeNavigation
{
public:
  using Clock = std::chrono::steady_clock;

  //! True if this program (full path or file name) and top-level window class go back and forward
  static bool supports(const std::wstring &program, const std::wstring &windowClass);

  //! True if the window under the cursor goes back and forward
  static bool isSupportedUnderCursor();

  //! A page was just changed: the rest of that flick must not scroll the new page
  void navigated(Clock::time_point now);

  //! True if this sideways scrolling still belongs to the flick. It ends with the first short pause.
  bool swallowsScroll(Clock::time_point now);

private:
  bool m_swallowing = false;
  Clock::time_point m_last;
};
