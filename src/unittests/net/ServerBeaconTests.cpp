/*
 * Custom Deskflow -- auto-find: the server announces itself on the local network
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ServerBeaconTests.h"

#include "net/FingerprintDatabase.h"
#include "net/ServerBeacon.h"

#include <QJsonDocument>
#include <QJsonObject>

using deskflow::ServerBeacon;

namespace {
QByteArray sha256()
{
  return QByteArray::fromHex("00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff");
}

QByteArray beaconJson(const QString &key, const QJsonValue &value)
{
  QJsonObject obj = QJsonDocument::fromJson(ServerBeacon::encode("mac", 24800, sha256())).object();
  obj.insert(key, value);
  return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}
} // namespace

void ServerBeaconTests::test_roundTrip()
{
  const auto data = ServerBeacon::encode("my-mac", 24800, sha256());
  QVERIFY(!data.isEmpty());
  QVERIFY(data.size() <= ServerBeacon::kMaxSize);
  QVERIFY(data.contains("\"app\":\"custom-deskflow\""));
  QVERIFY(data.contains("00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff"));

  const auto beacon = ServerBeacon::parse(data);
  QVERIFY(beacon.has_value());
  QCOMPARE(beacon->name, QStringLiteral("my-mac"));
  QCOMPARE(beacon->port, quint16(24800));
  QCOMPARE(beacon->fingerprint, sha256());
}

void ServerBeaconTests::test_encodeRejectsBadInput()
{
  QVERIFY(ServerBeacon::encode("mac", 0, sha256()).isEmpty());
  QVERIFY(ServerBeacon::encode("mac", 24800, QByteArray(20, 'x')).isEmpty());
  QVERIFY(ServerBeacon::encode("mac", 24800, QByteArray()).isEmpty());
}

void ServerBeaconTests::test_parseRejects_data()
{
  QTest::addColumn<QByteArray>("data");

  QTest::newRow("empty") << QByteArray();
  QTest::newRow("not json") << QByteArray("hello");
  QTest::newRow("json array") << QByteArray("[1,2]");
  QTest::newRow("wrong app") << beaconJson("app", "deskflow");
  QTest::newRow("version 2") << beaconJson("v", 2);
  QTest::newRow("version missing type") << beaconJson("v", "1");
  QTest::newRow("port zero") << beaconJson("port", 0);
  QTest::newRow("port too big") << beaconJson("port", 70000);
  QTest::newRow("port string") << beaconJson("port", "24800");
  QTest::newRow("port missing") << QByteArray(R"({"app":"custom-deskflow","v":1,"name":"x","fp":")") + QByteArray(64, 'a') + "\"}";
  QTest::newRow("fp too short") << beaconJson("fp", "abcd");
  QTest::newRow("fp not hex") << beaconJson("fp", QString(64, 'z'));
  QTest::newRow("fp with colons") << beaconJson("fp", "00:11:22:33:44:55:66:77:88:99:aa:bb:cc:dd:ee:ff:00:11:22:33:44:55:66:77:88:99:aa:bb:cc:dd:ee:ff");
  QTest::newRow("oversize") << beaconJson("name", QString(600, 'n'));
}

void ServerBeaconTests::test_parseRejects()
{
  QFETCH(QByteArray, data);
  QVERIFY(!ServerBeacon::parse(data).has_value());
}

void ServerBeaconTests::test_fingerprintMatchesDatabase()
{
  const auto beacon = ServerBeacon::parse(ServerBeacon::encode("mac", 24800, sha256()));
  QVERIFY(beacon.has_value());

  FingerprintDatabase db;
  QVERIFY(!db.isTrusted(beacon->toFingerprint()));
  db.addTrusted(Fingerprint{QCryptographicHash::Sha256, sha256()});
  QVERIFY(db.isTrusted(beacon->toFingerprint()));

  // upper-case hex from another sender still parses to the same bytes
  const auto upper = ServerBeacon::parse(beaconJson("fp", QString::fromLatin1(sha256().toHex().toUpper())));
  QVERIFY(upper.has_value());
  QVERIFY(db.isTrusted(upper->toFingerprint()));
}

void ServerBeaconTests::test_longNameStaysUnderLimit()
{
  const auto data = ServerBeacon::encode(QString(1000, 'n'), 24800, sha256());
  QVERIFY(!data.isEmpty());
  QVERIFY(data.size() <= ServerBeacon::kMaxSize);
  const auto beacon = ServerBeacon::parse(data);
  QVERIFY(beacon.has_value());
  QCOMPARE(beacon->name.size(), ServerBeacon::kMaxNameLength);
}

QTEST_MAIN(ServerBeaconTests)
