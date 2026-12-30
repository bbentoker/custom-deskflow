/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>

#include <functional>

namespace deskflow::gui {

//! The black screen of cleaning mode, one per display. Only draws what it is told.
class CleaningScreen : public QWidget
{
  Q_OBJECT

public:
  explicit CleaningScreen(QWidget *parent = nullptr);

  //! Before input is off: seconds until it is
  void showCountdown(int seconds);
  //! Input is off: seconds until it is back, and how far the exit keys have been held (0 to 1)
  void showLocked(int seconds, double exitProgress);

Q_SIGNALS:
  void cancelled();

protected:
  void paintEvent(QPaintEvent *event) override;
  void keyPressEvent(QKeyEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;

private:
  bool m_locked = false;
  int m_seconds = 0;
  double m_exitProgress = 0.0;
};

//! Runs cleaning mode: countdown, input off, input back by itself or by the exit keys
class CleaningMode : public QObject
{
  Q_OBJECT

public:
  static constexpr int kCountdownMs = 3000;
  static constexpr int kLockedMs = 60000;

  struct Blocker
  {
    std::function<bool()> start;
    std::function<void()> stop;
    std::function<double()> exitProgress;
    std::function<void(QWidget *)> raise;
  };

  explicit CleaningMode(
      Blocker blocker, QObject *parent = nullptr, int countdownMs = kCountdownMs, int lockedMs = kLockedMs
  );
  ~CleaningMode() override;

  void start();
  bool isActive() const;

Q_SIGNALS:
  //! macOS did not let the app switch input off
  void blocked();

private:
  void tick();
  void finish();

  Blocker m_blocker;
  int m_countdownMs;
  int m_lockedMs;
  QList<CleaningScreen *> m_screens;
  QTimer m_timer;
  QElapsedTimer m_elapsed;
  bool m_locked = false;
};

} // namespace deskflow::gui
