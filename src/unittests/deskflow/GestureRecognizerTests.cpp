/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "GestureRecognizerTests.h"

#include "deskflow/GestureRecognizer.h"

#include <vector>

using deskflow::GestureDirection;
using deskflow::GestureRecognizer;
using deskflow::GestureTouch;

Q_DECLARE_METATYPE(GestureDirection)

namespace {

//! `fingers` touches spread around (cx, cy)
std::vector<GestureTouch> hand(std::size_t fingers, float cx, float cy)
{
  std::vector<GestureTouch> touches;
  for (std::size_t i = 0; i < fingers; ++i) {
    const float offset = (static_cast<float>(i) - static_cast<float>(fingers - 1) / 2.0f) * 0.08f;
    touches.push_back({cx + offset, cy + (i % 2 == 0 ? 0.02f : -0.02f)});
  }
  return touches;
}

GestureDirection feed(GestureRecognizer &r, const std::vector<GestureTouch> &touches)
{
  return r.addFrame(touches.data(), touches.size());
}

//! Moves `fingers` touches from (x0,y0) to (x1,y1) in `steps` frames.
//! Returns every non-None result, in order.
std::vector<GestureDirection>
swipe(GestureRecognizer &r, std::size_t fingers, float x0, float y0, float x1, float y1, int steps = 20)
{
  std::vector<GestureDirection> fired;
  for (int i = 0; i <= steps; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(steps);
    const auto d = feed(r, hand(fingers, x0 + (x1 - x0) * t, y0 + (y1 - y0) * t));
    if (d != GestureDirection::None) {
      fired.push_back(d);
    }
  }
  return fired;
}

void lift(GestureRecognizer &r)
{
  QCOMPARE(r.addFrame(nullptr, 0), GestureDirection::None);
}

} // namespace

void GestureRecognizerTests::swipeDirections_data()
{
  QTest::addColumn<float>("x0");
  QTest::addColumn<float>("y0");
  QTest::addColumn<float>("x1");
  QTest::addColumn<float>("y1");
  QTest::addColumn<GestureDirection>("expected");

  QTest::newRow("left") << 0.7f << 0.5f << 0.3f << 0.52f << GestureDirection::Left;
  QTest::newRow("right") << 0.3f << 0.5f << 0.7f << 0.48f << GestureDirection::Right;
  QTest::newRow("up") << 0.5f << 0.3f << 0.52f << 0.7f << GestureDirection::Up;
  QTest::newRow("down") << 0.5f << 0.7f << 0.48f << 0.3f << GestureDirection::Down;
}

void GestureRecognizerTests::swipeDirections()
{
  QFETCH(float, x0);
  QFETCH(float, y0);
  QFETCH(float, x1);
  QFETCH(float, y1);
  QFETCH(GestureDirection, expected);

  GestureRecognizer r;
  const auto fired = swipe(r, 3, x0, y0, x1, y1);
  QCOMPARE(fired.size(), std::size_t{1});
  QCOMPARE(fired.front(), expected);
}

void GestureRecognizerTests::firesOncePerGesture()
{
  GestureRecognizer r;
  // a long swipe that travels far past the threshold, then comes back
  auto fired = swipe(r, 3, 0.9f, 0.5f, 0.1f, 0.5f);
  const auto back = swipe(r, 3, 0.1f, 0.5f, 0.9f, 0.5f);
  fired.insert(fired.end(), back.begin(), back.end());
  QCOMPARE(fired.size(), std::size_t{1});
  QCOMPARE(fired.front(), GestureDirection::Left);
}

void GestureRecognizerTests::firesAgainAfterLift()
{
  GestureRecognizer r;
  QCOMPARE(swipe(r, 3, 0.7f, 0.5f, 0.3f, 0.5f).size(), std::size_t{1});
  // one finger lifts, then all three are down again
  QCOMPARE(feed(r, hand(2, 0.3f, 0.5f)), GestureDirection::None);
  const auto fired = swipe(r, 3, 0.3f, 0.5f, 0.7f, 0.5f);
  QCOMPARE(fired.size(), std::size_t{1});
  QCOMPARE(fired.front(), GestureDirection::Right);
}

void GestureRecognizerTests::smallMoveDoesNotFire()
{
  GestureRecognizer r;
  QVERIFY(swipe(r, 3, 0.5f, 0.5f, 0.6f, 0.5f).empty());
  lift(r);
}

void GestureRecognizerTests::diagonalDoesNotFire()
{
  GestureRecognizer r;
  QVERIFY(swipe(r, 3, 0.2f, 0.2f, 0.6f, 0.6f).empty());
}

void GestureRecognizerTests::twoFingersIgnored()
{
  GestureRecognizer r;
  QVERIFY(swipe(r, 2, 0.8f, 0.5f, 0.2f, 0.5f).empty());
}

void GestureRecognizerTests::fourFingersFire()
{
  GestureRecognizer r;
  const auto fired = swipe(r, 4, 0.8f, 0.5f, 0.2f, 0.5f);
  QCOMPARE(fired.size(), std::size_t{1});
  QCOMPARE(fired.front(), GestureDirection::Left);
}

void GestureRecognizerTests::fourFingerLiftThroughThreeFiresOnce()
{
  GestureRecognizer r;
  QCOMPARE(swipe(r, 4, 0.8f, 0.5f, 0.2f, 0.5f).size(), std::size_t{1});
  // lifting one finger leaves 3 down; moving them must not count as a new swipe
  QVERIFY(swipe(r, 3, 0.2f, 0.5f, 0.8f, 0.5f).empty());
  // after lifting below 3, the next swipe works again
  lift(r);
  QCOMPARE(swipe(r, 3, 0.8f, 0.5f, 0.2f, 0.5f).size(), std::size_t{1});
}

void GestureRecognizerTests::fingerLandingDoesNotFire()
{
  GestureRecognizer r;
  // 3 fingers rest on the left; a 4th lands far right: the centroid jumps right
  std::vector<GestureTouch> touches = {{0.1f, 0.5f}, {0.15f, 0.5f}, {0.2f, 0.5f}};
  QCOMPARE(feed(r, touches), GestureDirection::None);
  QCOMPARE(feed(r, touches), GestureDirection::None);
  touches.push_back({0.95f, 0.5f});
  QCOMPARE(feed(r, touches), GestureDirection::None);
  QCOMPARE(feed(r, touches), GestureDirection::None);
  // and the 4th lifting again (centroid jumps back) does not fire either
  touches.pop_back();
  QCOMPARE(feed(r, touches), GestureDirection::None);
}

void GestureRecognizerTests::fiveFingersIgnored()
{
  GestureRecognizer r;
  QVERIFY(swipe(r, 5, 0.8f, 0.5f, 0.2f, 0.5f).empty());
  // lifting through 4 and 3 fingers does not fire
  QVERIFY(swipe(r, 4, 0.2f, 0.5f, 0.8f, 0.5f).empty());
  QVERIFY(swipe(r, 3, 0.8f, 0.5f, 0.2f, 0.5f).empty());
}

void GestureRecognizerTests::nullTouchesIgnored()
{
  GestureRecognizer r;
  QCOMPARE(r.addFrame(nullptr, 3), GestureDirection::None);
  QCOMPARE(r.addFrame(nullptr, 3), GestureDirection::None);
}

QTEST_MAIN(GestureRecognizerTests)
