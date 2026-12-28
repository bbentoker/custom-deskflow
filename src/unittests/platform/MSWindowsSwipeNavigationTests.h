/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: MIT
 */

#include <QTest>

class MSWindowsSwipeNavigationTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void supports_data();
  void supports();
  void swallowsUntilAPause();
};
