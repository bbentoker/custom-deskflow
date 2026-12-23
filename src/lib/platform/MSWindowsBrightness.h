/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <condition_variable>
#include <mutex>
#include <thread>

//! Changes the brightness of a built-in display
/*!
Windows has no virtual key for brightness, so the brightness keys of another computer are applied through WMI. Only
built-in panels support this; external monitors are left alone. The calls take tens of milliseconds, so they run on a
worker thread and never hold up mouse and keyboard input.
*/
class MSWindowsBrightness
{
public:
  MSWindowsBrightness() = default;
  MSWindowsBrightness(const MSWindowsBrightness &) = delete;
  MSWindowsBrightness &operator=(const MSWindowsBrightness &) = delete;
  ~MSWindowsBrightness();

  //! One step brighter or darker. Returns at once; quick presses are added up.
  void step(bool up);

  //! The level \p steps steps away from \p current: multiples of 10, between 1 and 100
  static int levelAfter(int current, int steps);

private:
  void run();

  std::mutex m_mutex;
  std::condition_variable m_wake;
  std::thread m_thread;
  int m_pendingSteps = 0;
  bool m_stop = false;
};
