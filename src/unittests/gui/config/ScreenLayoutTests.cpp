/*
 * Custom Deskflow -- tests for the free screen layout
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ScreenLayoutTests.h"

#include "common/Settings.h"
#include "gui/config/Computer.h"
#include "gui/config/ScreenLayout.h"

using namespace deskflow::gui::layout;

namespace {

Computer screen(const QString &name, const QRect &rect)
{
  Computer c(name);
  c.setLayout(rect);
  return c;
}

} // namespace

void ScreenLayoutTests::initTestCase()
{
  QDir dir;
  QVERIFY(dir.mkpath(m_settingsPath));
  Settings::setSettingsFile(m_settingsFile);
  Settings::setStateFile(m_stateFile);
}

void ScreenLayoutTests::wholeEdge()
{
  // the Windows screen exactly on top of the Mac
  const QList<Computer> computers{screen("mac", {0, 1080, 1920, 1080}), screen("win", {0, 0, 1920, 1080})};
  QCOMPARE(
      linksSection(computers), QStringLiteral("\tmac:\n\t\tup = win\n\twin:\n\t\tdown = mac\n")
  );
}

void ScreenLayoutTests::partOfAnEdge()
{
  // Windows up and to the left: its right half sits over the Mac's left half
  const QList<Computer> computers{screen("mac", {1000, 1000, 2000, 1000}), screen("win", {0, 0, 2000, 1000})};
  QCOMPARE(
      linksSection(computers),
      QStringLiteral("\tmac:\n\t\tup(0,50) = win(50,100)\n\twin:\n\t\tdown(50,100) = mac(0,50)\n")
  );
}

void ScreenLayoutTests::cornerOnly()
{
  // Windows diagonally up-left: the two meet only at the Mac's top-left corner
  const QList<Computer> computers{screen("mac", {1920, 1080, 1920, 1080}), screen("win", {0, 0, 1920, 1080})};
  QCOMPARE(linksSection(computers), QStringLiteral("\tmac:\n\t\tup-left = win\n\twin:\n\t\tdown-right = mac\n"));
  const auto all = crossings(computers);
  QCOMPARE(all.size(), 2);
  QCOMPARE(all[0].p1, QPoint(1920, 1080));
}

void ScreenLayoutTests::apartScreensDoNotCross()
{
  const QList<Computer> computers{screen("mac", {0, 0, 1920, 1080}), screen("win", {3000, 0, 1920, 1080})};
  QCOMPARE(linksSection(computers), QStringLiteral("\tmac:\n\twin:\n"));
}

void ScreenLayoutTests::gridBecomesLayout()
{
  // a 3-column grid: server in the middle, a client on its left
  QList<Computer> computers(6);
  computers[0] = Computer("win");
  computers[1] = Computer("mac");
  placeUnplaced(computers, 3);
  QCOMPARE(computers[0].layout(), QRect(QPoint(0, 0), kDefaultScreenSize));
  QCOMPARE(computers[1].layout(), QRect(QPoint(kDefaultScreenSize.width(), 0), kDefaultScreenSize));
  QCOMPARE(
      linksSection(computers), QStringLiteral("\twin:\n\t\tright = mac\n\tmac:\n\t\tleft = win\n")
  );
}

void ScreenLayoutTests::resizeKeepsTouchingEdge()
{
  // win is left of mac: when win turns out narrower, its right edge stays against mac
  QList<Computer> computers{screen("win", {0, 0, 1920, 1080}), screen("mac", {1920, 0, 1470, 956})};
  QVERIFY(resizeScreen(computers, "win", QSize(1600, 900)));
  QCOMPARE(computers[0].layout(), QRect(320, 0, 1600, 900));
  QVERIFY(!resizeScreen(computers, "win", QSize(1600, 900)));
}

QTEST_MAIN(ScreenLayoutTests)
