/*
 * Custom Deskflow -- file copy and paste between computers
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "base/Log.h"

#include <QTest>

class FileTransferTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void listRoundTrip();
  void safeRelativePaths();
  void windowsSafeNames();
  void copiesFilesAndFolders();
  void sameNamesGetNumbered();
  void refusesListNotOffered();
  void refusesOverLimitAndStopsSender();
  void refusesUnsafePathFromPeer();
  void newFetchReplacesOldSilently();

private:
  Log m_log;
};
