/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "deskflow/GestureRecognizer.h"

namespace deskflow {

//! Tells a quick sideways two-finger flick from ordinary scrolling.
/*!
Pure logic, no OS dependencies. Feed the scroll events between the fingers starting to move and lifting; the momentum
that follows is not part of it. The decision is made on the lift: short, far enough, fast, clearly sideways, and still
moving when the fingers left the trackpad. Distances are in points, times in seconds.
*/
class ScrollFlickRecognizer
{
public:
  struct Params
  {
    double minTravel = 80.0;
    double minSpeed = 500.0;  //!< points per second over the whole movement
    double maxDuration = 0.4;
    double maxRest = 0.08;    //!< longest pause before the lift
    double axisRatio = 2.0;
  };

  ScrollFlickRecognizer() = default;
  explicit ScrollFlickRecognizer(const Params &params);

  void begin(double time);
  void move(double dx, double dy, double time);

  //! Fingers lifted. dx grows to the right, so moving right gives GestureDirection::Right.
  GestureDirection end(double time);

  //! Forget the current movement
  void reset();

  // what was measured, for the log
  double travelX() const
  {
    return m_x;
  }
  double travelY() const
  {
    return m_y;
  }
  double duration() const
  {
    return m_lastMove - m_start;
  }

private:
  Params m_params;
  bool m_active = false;
  double m_x = 0.0;
  double m_y = 0.0;
  double m_start = 0.0;
  double m_lastMove = 0.0;
};

} // namespace deskflow
