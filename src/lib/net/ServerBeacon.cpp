/*
 * Custom Deskflow -- auto-find: the server announces itself on the local network
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "net/ServerBeacon.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

namespace deskflow {

namespace {
const auto kApp = QStringLiteral("custom-deskflow");
constexpr int kSha256Size = 32;
} // namespace

Fingerprint ServerBeacon::toFingerprint() const
{
  return Fingerprint{QCryptographicHash::Sha256, fingerprint};
}

QByteArray ServerBeacon::encode(const QString &name, quint16 port, const QByteArray &sha256)
{
  if (port == 0 || sha256.size() != kSha256Size)
    return {};

  QJsonObject obj;
  obj.insert(QStringLiteral("app"), kApp);
  obj.insert(QStringLiteral("v"), kVersion);
  obj.insert(QStringLiteral("name"), name.left(kMaxNameLength));
  obj.insert(QStringLiteral("port"), static_cast<int>(port));
  obj.insert(QStringLiteral("fp"), QString::fromLatin1(sha256.toHex().toLower()));

  const auto data = QJsonDocument(obj).toJson(QJsonDocument::Compact);
  return data.size() > kMaxSize ? QByteArray() : data;
}

std::optional<ServerBeacon> ServerBeacon::parse(const QByteArray &datagram)
{
  if (datagram.isEmpty() || datagram.size() > kMaxSize)
    return std::nullopt;

  QJsonParseError error;
  const auto doc = QJsonDocument::fromJson(datagram, &error);
  if (error.error != QJsonParseError::NoError || !doc.isObject())
    return std::nullopt;

  const auto obj = doc.object();
  if (obj.value(QStringLiteral("app")).toString() != kApp)
    return std::nullopt;

  const auto version = obj.value(QStringLiteral("v"));
  if (!version.isDouble() || version.toInt(-1) != kVersion)
    return std::nullopt;

  const auto portValue = obj.value(QStringLiteral("port"));
  if (!portValue.isDouble())
    return std::nullopt;
  const auto port = portValue.toInt(0);
  if (port < 1 || port > 65535)
    return std::nullopt;

  const auto fpValue = obj.value(QStringLiteral("fp"));
  if (!fpValue.isString())
    return std::nullopt;
  const auto fpHex = fpValue.toString().toLatin1();
  if (fpHex.size() != kSha256Size * 2)
    return std::nullopt;
  for (const char c : fpHex) {
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
      return std::nullopt;
  }

  ServerBeacon beacon;
  beacon.name = obj.value(QStringLiteral("name")).toString().left(kMaxNameLength);
  beacon.port = static_cast<quint16>(port);
  beacon.fingerprint = QByteArray::fromHex(fpHex);
  return beacon;
}

} // namespace deskflow
