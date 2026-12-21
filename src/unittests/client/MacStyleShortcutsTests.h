/*
 * Custom Deskflow -- Mac-style shortcuts for a Windows computer
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include <QTest>

class MacStyleShortcutsTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void test_cmdTabHoldsAlt();
  void test_cmdC();
  void test_cmdQ();
  void test_cmdSpace();
  void test_cmdM();
  void test_cmdTapSendsNothing();
  void test_ctrlTapIsStart();
  void test_ctrlL();
  void test_ctrlTabKeepsControl();
  void test_releaseAllOnLeave();
  void test_gestureButtonsBypass();
  void test_optionCharsGetAlt();
  void test_optionTabIsTaskView();
  void test_optionTapIsAltTap();
  void test_altGrUntouched();
  void test_cmdShiftSIsScreenshot();
  void test_cmdAndOptionTab();
  void test_releaseAllWhileOptionIsWin();
  void test_cmdAndCtrlTogether();
};
