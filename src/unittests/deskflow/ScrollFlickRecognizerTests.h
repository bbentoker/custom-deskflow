/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: MIT
 */

#include <QTest>

class ScrollFlickRecognizerTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void decidesOnTheLift_data();
  void decidesOnTheLift();
  void restingBeforeTheLiftIsNotAFlick();
  void eachMovementStartsAgain();
  void endWithoutBeginIsIgnored();
};
