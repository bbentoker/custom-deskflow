/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: MIT
 */

#include "MSWindowsSwipeNavigationTests.h"

#include "platform/MSWindowsSwipeNavigation.h"

using namespace std::chrono_literals;

void MSWindowsSwipeNavigationTests::supports_data()
{
  QTest::addColumn<QString>("program");
  QTest::addColumn<QString>("windowClass");
  QTest::addColumn<bool>("expected");

  QTest::newRow("browser") << "C:\\Program Files\\Brave\\brave.exe" << "Chrome_WidgetWin_1" << true;
  QTest::newRow("any case") << "C:\\X\\Chrome.EXE" << "Chrome_WidgetWin_1" << true;
  QTest::newRow("explorer window") << "C:\\Windows\\explorer.exe" << "CabinetWClass" << true;
  QTest::newRow("desktop") << "C:\\Windows\\explorer.exe" << "Progman" << false;
  QTest::newRow("taskbar") << "C:\\Windows\\explorer.exe" << "Shell_TrayWnd" << false;
  QTest::newRow("excel") << "C:\\Office\\EXCEL.EXE" << "XLMAIN" << false;
  QTest::newRow("electron app") << "C:\\X\\Code.exe" << "Chrome_WidgetWin_1" << false;
  QTest::newRow("unknown program") << "" << "" << false;
}

void MSWindowsSwipeNavigationTests::supports()
{
  QFETCH(QString, program);
  QFETCH(QString, windowClass);
  QFETCH(bool, expected);
  QCOMPARE(MSWindowsSwipeNavigation::supports(program.toStdWString(), windowClass.toStdWString()), expected);
}

void MSWindowsSwipeNavigationTests::swallowsUntilAPause()
{
  MSWindowsSwipeNavigation swipe;
  const auto t = MSWindowsSwipeNavigation::Clock::now();
  QVERIFY(!swipe.swallowsScroll(t));

  swipe.navigated(t);
  QVERIFY(swipe.swallowsScroll(t + 20ms));
  QVERIFY(swipe.swallowsScroll(t + 200ms));
  QVERIFY(swipe.swallowsScroll(t + 390ms));
  QVERIFY(!swipe.swallowsScroll(t + 700ms));
  QVERIFY(!swipe.swallowsScroll(t + 710ms));
}

QTEST_MAIN(MSWindowsSwipeNavigationTests)
