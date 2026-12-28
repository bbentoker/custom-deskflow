/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "deskflow/ScrollFlickRecognizer.h"

#include <cmath>

namespace deskflow {

ScrollFlickRecognizer::ScrollFlickRecognizer(const Params &params) : m_params(params)
{
  // nothing
}

void ScrollFlickRecognizer::begin(double time)
{
  m_active = true;
  m_x = 0.0;
  m_y = 0.0;
  m_start = time;
  m_lastMove = time;
}

void ScrollFlickRecognizer::move(double dx, double dy, double time)
{
  if (!m_active || (dx == 0.0 && dy == 0.0)) {
    return;
  }
  m_x += dx;
  m_y += dy;
  m_lastMove = time;
}

GestureDirection ScrollFlickRecognizer::end(double time)
{
  if (!m_active) {
    return GestureDirection::None;
  }
  m_active = false;

  const double travel = std::fabs(m_x);
  if (travel < m_params.minTravel || travel < m_params.axisRatio * std::fabs(m_y)) {
    return GestureDirection::None;
  }
  if (duration() > m_params.maxDuration || travel < m_params.minSpeed * duration()) {
    return GestureDirection::None;
  }
  if (time - m_lastMove > m_params.maxRest) {
    return GestureDirection::None;
  }
  return m_x > 0.0 ? GestureDirection::Right : GestureDirection::Left;
}

void ScrollFlickRecognizer::reset()
{
  m_active = false;
}

} // namespace deskflow
