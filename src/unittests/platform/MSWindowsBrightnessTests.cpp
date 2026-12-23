/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: MIT
 */

#include "MSWindowsBrightnessTests.h"

#include "platform/MSWindowsBrightness.h"

void MSWindowsBrightnessTests::levelAfter_data()
{
  QTest::addColumn<int>("current");
  QTest::addColumn<int>("steps");
  QTest::addColumn<int>("expected");

  QTest::newRow("down") << 80 << -1 << 70;
  QTest::newRow("up") << 80 << 1 << 90;
  QTest::newRow("several presses") << 80 << -3 << 50;
  QTest::newRow("presses cancel out") << 75 << 0 << 75;
  QTest::newRow("between steps, down") << 75 << -1 << 70;
  QTest::newRow("between steps, up") << 75 << 1 << 80;
  QTest::newRow("stays at the top") << 100 << 1 << 100;
  QTest::newRow("never fully off") << 10 << -1 << 1;
  QTest::newRow("stays at the bottom") << 1 << -1 << 1;
  QTest::newRow("up from the bottom") << 1 << 1 << 10;
}

void MSWindowsBrightnessTests::levelAfter()
{
  QFETCH(int, current);
  QFETCH(int, steps);
  QFETCH(int, expected);
  QCOMPARE(MSWindowsBrightness::levelAfter(current, steps), expected);
}

QTEST_MAIN(MSWindowsBrightnessTests)
