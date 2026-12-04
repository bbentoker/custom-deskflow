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
  void firesOncePerDirection();
  void reverseWithoutLiftFiresOpposite();
  void reverseNeedsTravelFromTurningPoint();
  void otherAxisAfterFireDoesNotFire();
  void firesAgainAfterLift();
  void smallMoveDoesNotFire();
  void diagonalDoesNotFire();
  void twoFingersIgnored();
  void fourFingersFire();
  void fourFingerLiftThroughThreeFiresOnce();
  void fingerLandingDoesNotFire();
  void sixFingersIgnored();
  void brushingFifthTouchDoesNotCancel();
  void flickFiresOnLift();
  void tinyFlickDoesNotFire();
  void nullTouchesIgnored();
};
