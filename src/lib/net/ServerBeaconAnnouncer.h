/*
 * Custom Deskflow -- auto-find: the server announces itself on the local network
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "net/Fingerprint.h"

#include <QByteArray>
#include <QObject>
#include <QString>

class QTimer;
class QUdpSocket;

namespace deskflow {

/**
 * @brief Sends the server beacon by UDP broadcast every 2 seconds.
 *
 * Needs a thread with a Qt event loop: move it to the Qt main thread, then call start() and stop() through
 * queued invocations.
 */
class ServerBeaconAnnouncer : public QObject
{
  Q_OBJECT
public:
  ServerBeaconAnnouncer(const QString &name, quint16 tcpPort, const QByteArray &sha256, quint16 udpPort);
  ~ServerBeaconAnnouncer() override;

  /// SHA-256 fingerprint of the first certificate in a PEM file; invalid when the file is unreadable
  static Fingerprint certFileFingerprint(const QString &pemPath);

public Q_SLOTS:
  void start();
  void stop();

private Q_SLOTS:
  void announce();

private:
  QByteArray m_datagram;
  quint16 m_udpPort;
  QUdpSocket *m_socket = nullptr;
  QTimer *m_timer = nullptr;
};

} // namespace deskflow
