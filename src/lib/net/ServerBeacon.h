/*
 * Custom Deskflow -- auto-find: the server announces itself on the local network
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "net/Fingerprint.h"

#include <QByteArray>
#include <QString>

#include <optional>

namespace deskflow {

/**
 * @brief A server announcement ("beacon") sent by UDP broadcast, so a client can find a server whose IP changed.
 *
 * Wire format: compact JSON, UTF-8, at most kBeaconMaxSize bytes:
 * {"app":"custom-deskflow","v":1,"name":"<computer name>","port":24800,"fp":"<sha256 hex, lowercase>"}
 */
struct ServerBeacon
{
  static constexpr int kMaxSize = 512;
  static constexpr int kVersion = 1;
  static constexpr int kMaxNameLength = 64;

  QString name;
  quint16 port = 0;
  /// SHA-256 fingerprint of the server certificate (32 raw bytes)
  QByteArray fingerprint;

  /// The fingerprint in the form FingerprintDatabase stores and compares
  Fingerprint toFingerprint() const;

  /// Encode a beacon. An empty result means the input was invalid (port 0 or fingerprint not 32 bytes).
  static QByteArray encode(const QString &name, quint16 port, const QByteArray &sha256);

  /// Parse and validate a datagram. Returns nothing for any malformed or foreign datagram.
  static std::optional<ServerBeacon> parse(const QByteArray &datagram);
};

} // namespace deskflow
