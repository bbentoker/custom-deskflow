/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include <QTest>

class GestureRecognizerTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void swipeDirections_data();
  void swipeDirections();
  void firesOncePerGesture();
  void firesAgainAfterLift();
  void smallMoveDoesNotFire();
  void diagonalDoesNotFire();
  void twoFingersIgnored();
  void fourFingersFire();
  void fourFingerLiftThroughThreeFiresOnce();
  void fingerLandingDoesNotFire();
  void fiveFingersIgnored();
  void nullTouchesIgnored();
};
