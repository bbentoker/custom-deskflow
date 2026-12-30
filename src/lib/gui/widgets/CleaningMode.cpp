/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "CleaningMode.h"

#include <QGuiApplication>
#include <QKeyEvent>
#include <QPainter>
#include <QPropertyAnimation>
#include <QScreen>

namespace deskflow::gui {

namespace {
constexpr int kFadeMs = 250;
constexpr int kTickMs = 33;

void fade(QWidget *window, double to)
{
  const auto running = window->findChildren<QPropertyAnimation *>();
  for (auto *other : running) {
    other->stop();
  }
  auto *animation = new QPropertyAnimation(window, "windowOpacity", window);
  animation->setDuration(kFadeMs);
  animation->setStartValue(window->windowOpacity());
  animation->setEndValue(to);
  animation->setEasingCurve(QEasingCurve::InOutQuad);
  if (to == 0.0) {
    QObject::connect(animation, &QPropertyAnimation::finished, window, &QWidget::deleteLater);
  }
  animation->start(QAbstractAnimation::DeleteWhenStopped);
}

int secondsLeft(qint64 ms)
{
  return static_cast<int>((qMax<qint64>(0, ms) + 999) / 1000);
}
} // namespace

CleaningScreen::CleaningScreen(QWidget *parent)
    : QWidget(parent, Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
{
  setAttribute(Qt::WA_OpaquePaintEvent);
  // The main window may be hidden in the tray: closing this one must not quit the app.
  setAttribute(Qt::WA_QuitOnClose, false);
  setFocusPolicy(Qt::StrongFocus);
}

void CleaningScreen::showCountdown(int seconds)
{
  if (!m_locked && m_seconds == seconds) {
    return;
  }
  m_locked = false;
  m_seconds = seconds;
  update();
}

void CleaningScreen::showLocked(int seconds, double exitProgress)
{
  if (m_locked && m_seconds == seconds && m_exitProgress == exitProgress) {
    return;
  }
  m_locked = true;
  m_seconds = seconds;
  m_exitProgress = exitProgress;
  update();
}

void CleaningScreen::paintEvent(QPaintEvent *)
{
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.fillRect(rect(), Qt::black);

  const int middle = height() / 2;
  const auto line = [&](int top, int size, int weight, const QColor &color, const QString &text) {
    QFont font = this->font();
    font.setPixelSize(size);
    font.setWeight(static_cast<QFont::Weight>(weight));
    font.setFeature("tnum", 1);
    painter.setFont(font);
    painter.setPen(color);
    painter.drawText(QRect(0, top, width(), size * 3 / 2), Qt::AlignCenter, text);
  };

  const QColor quiet(0x8a, 0x8a, 0x8e);
  line(middle - 92, 17, QFont::Medium, quiet, tr("Cleaning mode"));
  line(
      middle - 58, 60, QFont::Light, QColor(0xd8, 0xd8, 0xdc),
      m_locked ? QStringLiteral("%1:%2").arg(m_seconds / 60).arg(m_seconds % 60, 2, 10, QLatin1Char('0'))
               : QString::number(m_seconds)
  );
  line(
      middle + 50, 15, QFont::Normal, quiet,
      m_locked ? tr("Hold both ⌘ keys for 2 seconds to leave")
               : tr("Keyboard and trackpad turn off. Press any key to cancel.")
  );

  if (m_locked && m_exitProgress > 0.0) {
    const QRectF track(width() / 2.0 - 90, middle + 92, 180, 3);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0x2c, 0x2c, 0x2e));
    painter.drawRoundedRect(track, 1.5, 1.5);
    painter.setBrush(QColor(0xd8, 0xd8, 0xdc));
    painter.drawRoundedRect(QRectF(track.topLeft(), QSizeF(track.width() * m_exitProgress, 3)), 1.5, 1.5);
  }
}

void CleaningScreen::keyPressEvent(QKeyEvent *event)
{
  event->accept();
  if (!m_locked) {
    Q_EMIT cancelled();
  }
}

void CleaningScreen::mousePressEvent(QMouseEvent *)
{
  if (!m_locked) {
    Q_EMIT cancelled();
  }
}

CleaningMode::CleaningMode(Blocker blocker, QObject *parent, int countdownMs, int lockedMs)
    : QObject(parent),
      m_blocker(std::move(blocker)),
      m_countdownMs(countdownMs),
      m_lockedMs(lockedMs)
{
  m_timer.setInterval(kTickMs);
  m_timer.setTimerType(Qt::PreciseTimer);
  connect(&m_timer, &QTimer::timeout, this, &CleaningMode::tick);
}

CleaningMode::~CleaningMode()
{
  if (m_locked) {
    m_blocker.stop();
  }
  qDeleteAll(m_screens);
}

bool CleaningMode::isActive() const
{
  return m_timer.isActive();
}

void CleaningMode::start()
{
  if (isActive()) {
    return;
  }

  m_locked = false;
  const auto displays = QGuiApplication::screens();
  for (auto *display : displays) {
    auto *screen = new CleaningScreen;
    screen->setGeometry(display->geometry());
    screen->setWindowOpacity(0.0);
    screen->showCountdown(secondsLeft(m_countdownMs));
    connect(screen, &CleaningScreen::cancelled, this, &CleaningMode::finish);
    screen->show();
    m_blocker.raise(screen);
    fade(screen, 1.0);
    m_screens.append(screen);
  }
  if (!m_screens.isEmpty()) {
    m_screens.first()->raise();
    m_screens.first()->activateWindow();
  }

  m_elapsed.start();
  m_timer.start();
}

void CleaningMode::tick()
{
  if (!m_locked) {
    const auto left = m_countdownMs - m_elapsed.elapsed();
    if (left > 0) {
      for (auto *screen : std::as_const(m_screens)) {
        screen->showCountdown(secondsLeft(left));
      }
      return;
    }
    if (!m_blocker.start()) {
      finish();
      Q_EMIT blocked();
      return;
    }
    m_locked = true;
    m_elapsed.restart();
  }

  const auto left = m_lockedMs - m_elapsed.elapsed();
  const auto progress = m_blocker.exitProgress();
  if (left <= 0 || progress >= 1.0) {
    finish();
    return;
  }
  for (auto *screen : std::as_const(m_screens)) {
    screen->showLocked(secondsLeft(left), progress);
  }
}

void CleaningMode::finish()
{
  if (!isActive()) {
    return;
  }
  m_timer.stop();
  if (m_locked) {
    m_blocker.stop();
    m_locked = false;
  }
  for (auto *screen : std::as_const(m_screens)) {
    fade(screen, 0.0); // deletes it
  }
  m_screens.clear();
}

} // namespace deskflow::gui
