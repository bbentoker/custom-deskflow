/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <cstddef>

namespace deskflow {

//! Direction of a recognised multi-finger swipe (the direction the fingers moved).
enum class GestureDirection
{
  None,
  Left,
  Right,
  Up,
  Down
};

const char *gestureDirectionName(GestureDirection direction);

//! One touch on the trackpad, in normalised pad coordinates.
/*!
x grows to the right, y grows upwards; both are 0..1 over the pad.
*/
struct GestureTouch
{
  float x = 0.0f;
  float y = 0.0f;
};

//! Turns trackpad contact frames into swipe gestures.
/*!
Pure logic, no OS dependencies. Feed every contact frame with addFrame().

Rules:
- Only frames with \c minFingers to \c maxFingers touches are tracked. The
  start point is the centroid of the first such frame. When the touch count
  changes inside that range (a finger lands or lifts), the start point is set
  again, so the centroid jump of a landing finger never counts as travel.
- A swipe fires when the centroid has moved at least \c minTravel along one
  axis and that axis dominates the other by \c axisRatio.
- A gesture fires at most once. After it fires (or after more than
  \c maxFingers touches were seen) nothing fires until the touch count drops
  below \c minFingers.
*/
class GestureRecognizer
{
public:
  struct Params
  {
    std::size_t minFingers = 3;
    std::size_t maxFingers = 4;
    float minTravel = 0.15f;
    float axisRatio = 2.0f;
  };

  GestureRecognizer() = default;
  explicit GestureRecognizer(const Params &params);

  //! Feed one frame. Returns the swipe direction on the frame it is
  //! recognised, otherwise GestureDirection::None.
  GestureDirection addFrame(const GestureTouch *touches, std::size_t count);

  //! Forget the current gesture (e.g. when the touch source restarts).
  void reset();

private:
  enum class State
  {
    Idle,     //!< waiting for minFingers..maxFingers touches
    Tracking, //!< in range, measuring travel
    Done      //!< fired or cancelled; waiting for touches < minFingers
  };

  Params m_params;
  State m_state = State::Idle;
  float m_startX = 0.0f;
  float m_startY = 0.0f;
  std::size_t m_startCount = 0;
};

} // namespace deskflow
