/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: MIT
 */

#include "ScrollFlickRecognizerTests.h"

#include "deskflow/ScrollFlickRecognizer.h"

using deskflow::GestureDirection;
using deskflow::ScrollFlickRecognizer;

namespace {

//! Moves in 10 even steps from \p start and lifts \p rest seconds after the last one
GestureDirection
scroll(ScrollFlickRecognizer &flick, double x, double y, double seconds, double start = 100.0, double rest = 0.01)
{
  flick.begin(start);
  for (int i = 1; i <= 10; ++i) {
    flick.move(x / 10.0, y / 10.0, start + seconds * i / 10.0);
  }
  return flick.end(start + seconds + rest);
}

} // namespace

void ScrollFlickRecognizerTests::decidesOnTheLift_data()
{
  QTest::addColumn<double>("x");
  QTest::addColumn<double>("y");
  QTest::addColumn<double>("seconds");
  QTest::addColumn<int>("expected");

  const int none = static_cast<int>(GestureDirection::None);
  const int left = static_cast<int>(GestureDirection::Left);
  const int right = static_cast<int>(GestureDirection::Right);

  QTest::newRow("quick right") << 200.0 << 10.0 << 0.15 << right;
  QTest::newRow("quick left") << -200.0 << 10.0 << 0.15 << left;
  QTest::newRow("slow") << 200.0 << 0.0 << 0.8 << none;
  QTest::newRow("far but long") << 900.0 << 0.0 << 1.0 << none;
  QTest::newRow("too short") << 40.0 << 0.0 << 0.05 << none;
  QTest::newRow("short and slow") << 100.0 << 0.0 << 0.3 << none;
  QTest::newRow("diagonal") << 200.0 << 150.0 << 0.15 << none;
  QTest::newRow("up and down") << 5.0 << 300.0 << 0.15 << none;
}

void ScrollFlickRecognizerTests::decidesOnTheLift()
{
  QFETCH(double, x);
  QFETCH(double, y);
  QFETCH(double, seconds);
  QFETCH(int, expected);

  ScrollFlickRecognizer flick;
  QCOMPARE(static_cast<int>(scroll(flick, x, y, seconds)), expected);
}

void ScrollFlickRecognizerTests::restingBeforeTheLiftIsNotAFlick()
{
  ScrollFlickRecognizer flick;
  QCOMPARE(scroll(flick, 200.0, 0.0, 0.15, 100.0, 0.3), GestureDirection::None);
}

void ScrollFlickRecognizerTests::eachMovementStartsAgain()
{
  ScrollFlickRecognizer flick;
  QCOMPARE(scroll(flick, 200.0, 0.0, 0.15, 100.0), GestureDirection::Right);
  QCOMPARE(scroll(flick, 40.0, 0.0, 0.05, 101.0), GestureDirection::None);
  QCOMPARE(scroll(flick, -200.0, 0.0, 0.15, 102.0), GestureDirection::Left);
}

void ScrollFlickRecognizerTests::endWithoutBeginIsIgnored()
{
  ScrollFlickRecognizer flick;
  flick.move(500.0, 0.0, 100.0);
  QCOMPARE(flick.end(100.01), GestureDirection::None);

  flick.begin(101.0);
  flick.move(500.0, 0.0, 101.1);
  flick.reset();
  QCOMPARE(flick.end(101.11), GestureDirection::None);
}

QTEST_MAIN(ScrollFlickRecognizerTests)
