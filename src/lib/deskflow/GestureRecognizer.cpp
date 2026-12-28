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
  case Back:
    return "back";
  case Forward:
    return "forward";
  case None:
    break;
  }
  return "none";
}

namespace {

GestureDirection opposite(GestureDirection direction)
{
  switch (direction) {
    using enum GestureDirection;
  case Left:
    return Right;
  case Right:
    return Left;
  case Up:
    return Down;
  case Down:
    return Up;
  case Back:
    return Forward;
  case Forward:
    return Back;
  case None:
    break;
  }
  return GestureDirection::None;
}

} // namespace

GestureRecognizer::GestureRecognizer(const Params &params) : m_params(params)
{
  // nothing
}

GestureDirection GestureRecognizer::classify(float dx, float dy, float minTravel) const
{
  const float ax = std::fabs(dx);
  const float ay = std::fabs(dy);
  if (ax >= minTravel && ax >= m_params.axisRatio * ay) {
    return dx < 0 ? GestureDirection::Left : GestureDirection::Right;
  }
  if (ay >= minTravel && ay >= m_params.axisRatio * ax) {
    return dy < 0 ? GestureDirection::Down : GestureDirection::Up;
  }
  return GestureDirection::None;
}

void GestureRecognizer::reset()
{
  m_state = State::Idle;
}

GestureDirection GestureRecognizer::addFrame(const GestureTouch *touches, std::size_t count)
{
  if (count < m_params.minFingers) {
    // fingers lifted: a short flick still counts; then the next gesture may start
    GestureDirection flick = GestureDirection::None;
    if (m_state == State::Tracking) {
      flick = classify(m_lastX - m_startX, m_lastY - m_startY, m_params.flickTravel);
    }
    m_state = State::Idle;
    return flick;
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

  if (m_state == State::Idle || (m_state == State::Tracking && count != m_startCount)) {
    // new gesture, or a finger landed/lifted before anything fired: measure from here
    m_state = State::Tracking;
    m_startCount = count;
    m_startX = cx;
    m_startY = cy;
    m_lastX = cx;
    m_lastY = cy;
    return GestureDirection::None;
  }
  m_lastX = cx;
  m_lastY = cy;
  if (m_state == State::Fired && count != m_startCount) {
    // a finger lifted or landed after firing: the hand is leaving, end this gesture
    m_state = State::Done;
    return GestureDirection::None;
  }

  if (m_state == State::Fired) {
    // keep the anchor at the turning point while the fingers go further the fired way
    const bool further = (m_fired == GestureDirection::Left && cx < m_startX) ||
                         (m_fired == GestureDirection::Right && cx > m_startX) ||
                         (m_fired == GestureDirection::Down && cy < m_startY) ||
                         (m_fired == GestureDirection::Up && cy > m_startY);
    if (further) {
      m_startX = cx;
      m_startY = cy;
      return GestureDirection::None;
    }
  }

  const GestureDirection result = classify(cx - m_startX, cy - m_startY, m_params.minTravel);

  if (m_state == State::Fired && result != opposite(m_fired)) {
    return GestureDirection::None;
  }

  if (result != GestureDirection::None) {
    m_state = State::Fired;
    m_fired = result;
    m_startX = cx;
    m_startY = cy;
  }
  return result;
}

} // namespace deskflow
