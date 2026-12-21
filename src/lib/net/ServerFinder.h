/*
 * Custom Deskflow -- auto-find: the server announces itself on the local network
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "net/ServerBeacon.h"

#include <QHostAddress>
#include <QObject>

#include <atomic>
#include <mutex>
#include <optional>

class QUdpSocket;

namespace deskflow {

/**
 * @brief Listens for server beacons (UDP) and remembers the newest one from a trusted server.
 *
 * Lives on the Qt main thread (start() and stop() are called through queued invocations). The core thread reads
 * the result with takeFound(), which is guarded by a mutex.
 */
class ServerFinder : public QObject
{
  Q_OBJECT
public:
  struct Found
  {
    QString address; ///< dotted IPv4 address of the sender
    ServerBeacon beacon;
  };

  ServerFinder(quint16 udpPort, const QString &trustedServersDb);
  ~ServerFinder() override;

  /// Thread-safe. Returns the newest trusted beacon seen since the last call, if any.
  std::optional<Found> takeFound();

  /// True when the beacon fingerprint is in the trusted servers database.
  static bool isTrusted(const ServerBeacon &beacon, const QString &trustedServersDb);

public Q_SLOTS:
  void start();
  void stop();

private Q_SLOTS:
  void readPending();

private:
  quint16 m_udpPort;
  QString m_dbPath;
  QUdpSocket *m_socket = nullptr;
  std::mutex m_mutex;
  std::optional<Found> m_found;
};

} // namespace deskflow
