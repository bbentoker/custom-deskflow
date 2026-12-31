/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "VersionCheckerTests.h"

#include "gui/VersionChecker.h"

void VersionCheckerTests::isNewerRelease_data()
{
  QTest::addColumn<QString>("current");
  QTest::addColumn<QString>("latest");
  QTest::addColumn<bool>("newer");

  const QString base = "v1.27.0-custom.2";
  QTest::newRow("newer") << base << "v1.27.0-custom.3" << true;
  QTest::newRow("older") << base << "v1.27.0-custom.1" << false;
  QTest::newRow("equal") << base << base << false;
  QTest::newRow("equal without v") << base << "1.27.0-custom.2" << false;
  QTest::newRow("custom 10 after 9") << "v1.27.0-custom.9" << "v1.27.0-custom.10" << true;
  QTest::newRow("custom 9 before 10") << "v1.27.0-custom.10" << "v1.27.0-custom.9" << false;
  QTest::newRow("newer patch") << base << "v1.27.1-custom.1" << true;
  QTest::newRow("newer minor") << base << "v1.28.0-custom.1" << true;
  QTest::newRow("newer major") << base << "v2.0.0-custom.1" << true;
  QTest::newRow("older base, higher custom") << base << "v1.26.9-custom.99" << false;
  QTest::newRow("empty current") << "" << base << false;
  QTest::newRow("empty latest") << base << "" << false;
  QTest::newRow("upstream current") << "v1.27.0" << "v1.28.0-custom.1" << false;
  QTest::newRow("upstream latest") << base << "v1.28.0" << false;
  QTest::newRow("malformed current") << "unknown" << base << false;
  QTest::newRow("malformed latest") << base << "v1.28-custom.1" << false;
  QTest::newRow("trailing text") << base << "v1.28.0-custom.1-rc1" << false;
  QTest::newRow("trailing newline") << base << "v1.28.0-custom.1\n" << false;
  QTest::newRow("number too big") << base << "v1.28.0-custom.99999999999" << false;
}

void VersionCheckerTests::isNewerRelease()
{
  QFETCH(QString, current);
  QFETCH(QString, latest);
  QFETCH(bool, newer);

  QCOMPARE(VersionChecker::isNewerRelease(current, latest), newer);
}

void VersionCheckerTests::releaseLabelFromReply_data()
{
  QTest::addColumn<QByteArray>("reply");
  QTest::addColumn<QString>("label");

  QTest::newRow("valid") << QByteArray(R"({"tag_name":"v1.27.0-custom.1","draft":false})") << "v1.27.0-custom.1";
  QTest::newRow("no tag_name") << QByteArray(R"({"message":"Not Found"})") << "";
  QTest::newRow("tag_name not a string") << QByteArray(R"({"tag_name":127})") << "";
  QTest::newRow("not json") << QByteArray("1.28.0") << "";
  QTest::newRow("empty") << QByteArray() << "";
}

void VersionCheckerTests::releaseLabelFromReply()
{
  QFETCH(QByteArray, reply);
  QFETCH(QString, label);

  QCOMPARE(VersionChecker::releaseLabelFromReply(reply), label);
}

QTEST_GUILESS_MAIN(VersionCheckerTests)
