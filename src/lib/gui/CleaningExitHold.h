/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <atomic>
#include <cstdint>

namespace deskflow::gui {

//! Decides when both Command keys were held alone for long enough to leave cleaning mode.
/*! Fed from the event tap thread, read from the GUI thread. Times are milliseconds of any steady clock. */
class CleaningExitHold
{
public:
  static constexpr int64_t kHoldMs = 2000;

  //! The modifier keys that are down changed
  void onModifiers(bool leftCommand, bool rightCommand, bool anyOther, int64_t nowMs)
  {
    if (!leftCommand || !rightCommand || anyOther) {
      m_since = kNotHeld;
    } else if (m_since == kNotHeld) {
      m_since = nowMs;
    }
  }

  //! Any other key went down: a cloth on the keyboard, so the hold starts over
  void onOtherKey(int64_t nowMs)
  {
    if (m_since != kNotHeld) {
      m_since = nowMs;
    }
  }

  void reset()
  {
    m_since = kNotHeld;
  }

  //! 0 when not held, 1 when held for long enough
  double progress(int64_t nowMs) const
  {
    const int64_t since = m_since;
    if (since == kNotHeld || nowMs <= since) {
      return 0.0;
    }
    return nowMs - since >= kHoldMs ? 1.0 : static_cast<double>(nowMs - since) / kHoldMs;
  }

private:
  static constexpr int64_t kNotHeld = -1;
  std::atomic<int64_t> m_since{kNotHeld};
};

} // namespace deskflow::gui
