/*
 * Custom Deskflow -- auto-find: the server announces itself on the local network
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include <QTest>

class ServerBeaconTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void test_roundTrip();
  void test_encodeRejectsBadInput();
  void test_parseRejects_data();
  void test_parseRejects();
  void test_fingerprintMatchesDatabase();
  void test_longNameStaysUnderLimit();
};
