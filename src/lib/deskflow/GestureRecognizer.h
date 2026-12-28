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
  Down,
  Back,   //!< quick two-finger flick to the right, see ScrollFlickRecognizer
  Forward //!< the same to the left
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
- A quick flick that lifts before \c minTravel still fires on the lift if it
  moved at least \c flickTravel (same axis rule).
- After a swipe fires, the fingers may stay down and reverse: moving
  \c minTravel back from the turning point fires the opposite direction
  (right then left, up then down), like going back on macOS. Moving further
  the same way, or along the other axis, never fires again in that touch.
  A touch count change after firing ends the gesture (the hand is lifting).
- After more than \c maxFingers touches were seen nothing fires until the
  touch count drops below \c minFingers.
*/
class GestureRecognizer
{
public:
  struct Params
  {
    std::size_t minFingers = 3;
    std::size_t maxFingers = 5; // a brushing thumb briefly adds a 5th touch to a 4-finger swipe
    float minTravel = 0.10f;
    float flickTravel = 0.05f; //!< smaller travel that still counts when the fingers lift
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
  GestureDirection classify(float dx, float dy, float minTravel) const;

  enum class State
  {
    Idle,     //!< waiting for minFingers..maxFingers touches
    Tracking, //!< in range, measuring travel from the start point
    Fired,    //!< fired m_fired; only the opposite direction may fire next
    Done      //!< cancelled or ended; waiting for touches < minFingers
  };

  Params m_params;
  State m_state = State::Idle;
  float m_startX = 0.0f;
  float m_startY = 0.0f;
  std::size_t m_startCount = 0;
  GestureDirection m_fired = GestureDirection::None;
  float m_lastX = 0.0f; //!< centroid of the last frame in range
  float m_lastY = 0.0f;
};

} // namespace deskflow
