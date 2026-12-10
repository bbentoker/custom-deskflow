/*
 * Custom Deskflow -- tests for the free screen layout
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include <QTest>

class ScreenLayoutTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void wholeEdge();
  void partOfAnEdge();
  void cornerOnly();
  void apartScreensDoNotCross();
  void gridBecomesLayout();
  void resizeKeepsTouchingEdge();

private:
  inline static const QString m_settingsPath = QStringLiteral("tmp/test");
  inline static const QString m_settingsFile = QStringLiteral("%1/ScreenLayout.conf").arg(m_settingsPath);
  inline static const QString m_stateFile = QStringLiteral("%1/ScreenLayout.state").arg(m_settingsPath);
};
