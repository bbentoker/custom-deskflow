/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "CleaningExitHold.h"

#include <memory>

class QWidget;

namespace deskflow::gui {

//! Swallows every key, click, scroll and trackpad gesture of this Mac while it is active.
/*! The event tap lives in this process: if the app quits or crashes, macOS removes it and input works again. */
class OSXInputBlocker
{
public:
  OSXInputBlocker();
  ~OSXInputBlocker();
  OSXInputBlocker(const OSXInputBlocker &) = delete;
  OSXInputBlocker &operator=(const OSXInputBlocker &) = delete;

  //! False when macOS does not let this app block input (Accessibility permission)
  bool start();
  void stop();

  //! How far both Command keys have been held to leave, 0 to 1
  double exitProgress() const;

private:
  struct Private;
  std::unique_ptr<Private> d;
};

//! Puts a window above everything, full screen apps, the Dock and the menu bar included
void raiseAboveEverything(QWidget *window);

} // namespace deskflow::gui
