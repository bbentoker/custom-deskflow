/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: MIT
 */

#include <QTest>

class MSWindowsBrightnessTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void levelAfter_data();
  void levelAfter();
};
