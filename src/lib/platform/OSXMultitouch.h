/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "deskflow/GestureRecognizer.h"

#include <atomic>
#include <functional>
#include <thread>

//! Trackpad swipe source for the macOS server (fork feature).
/*!
Reads raw contact frames from the private MultitouchSupport framework, loaded
with dlopen at run time, and feeds them to a deskflow::GestureRecognizer.

Fails closed: if the framework, a symbol or a device is missing, start()
returns false and nothing else changes. Frames that do not look like the
expected contact layout are dropped.

The framework delivers frames through the CFRunLoop of the thread that starts
the devices, so the devices are started on a dedicated run-loop thread (the
core's main thread waits on its event queue, not on a run loop).

Only one instance can run at a time (the framework callback has no context
pointer). The callback runs on the run-loop thread, under a lock: it must be
quick and must not call stop().
*/
class OSXMultitouch
{
public:
  using Callback = std::function<void(deskflow::GestureDirection)>;

  OSXMultitouch() = default;
  ~OSXMultitouch();
  OSXMultitouch(const OSXMultitouch &) = delete;
  OSXMultitouch &operator=(const OSXMultitouch &) = delete;

  //! Start reading all multitouch devices. Returns false if unavailable.
  bool start(Callback callback);

  //! Stop reading. Safe to call when not started.
  void stop();

  bool isRunning() const
  {
    return m_thread.joinable();
  }

private:
  std::thread m_thread;
  std::atomic<bool> m_stopRequested{false};
  void *m_runLoop = nullptr; // CFRunLoopRef of m_thread
};
