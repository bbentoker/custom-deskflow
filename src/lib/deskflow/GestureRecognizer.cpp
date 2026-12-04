/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "deskflow/GestureRecognizer.h"

#include <cmath>

namespace deskflow {

const char *gestureDirectionName(GestureDirection direction)
{
  switch (direction) {
    using enum GestureDirection;
  case Left:
    return "left";
  case Right:
    return "right";
  case Up:
    return "up";
  case Down:
    return "down";
  case None:
    break;
  }
  return "none";
}

GestureRecognizer::GestureRecognizer(const Params &params) : m_params(params)
{
  // nothing
}

void GestureRecognizer::reset()
{
  m_state = State::Idle;
}

GestureDirection GestureRecognizer::addFrame(const GestureTouch *touches, std::size_t count)
{
  if (count < m_params.minFingers) {
    // fingers lifted: the next gesture may start
    m_state = State::Idle;
    return GestureDirection::None;
  }

  if (count > m_params.maxFingers || touches == nullptr) {
    // e.g. a 5-finger gesture passing through 4 and 3 fingers: never fire for it
    m_state = State::Done;
    return GestureDirection::None;
  }

  if (m_state == State::Done) {
    return GestureDirection::None;
  }

  float cx = 0.0f;
  float cy = 0.0f;
  for (std::size_t i = 0; i < count; ++i) {
    cx += touches[i].x;
    cy += touches[i].y;
  }
  cx /= static_cast<float>(count);
  cy /= static_cast<float>(count);

  if (m_state == State::Idle || count != m_startCount) {
    m_state = State::Tracking;
    m_startCount = count;
    m_startX = cx;
    m_startY = cy;
    return GestureDirection::None;
  }

  const float dx = cx - m_startX;
  const float dy = cy - m_startY;
  const float ax = std::fabs(dx);
  const float ay = std::fabs(dy);

  GestureDirection result = GestureDirection::None;
  if (ax >= m_params.minTravel && ax >= m_params.axisRatio * ay) {
    result = dx < 0 ? GestureDirection::Left : GestureDirection::Right;
  } else if (ay >= m_params.minTravel && ay >= m_params.axisRatio * ax) {
    result = dy < 0 ? GestureDirection::Down : GestureDirection::Up;
  }

  if (result != GestureDirection::None) {
    m_state = State::Done;
  }
  return result;
}

} // namespace deskflow
