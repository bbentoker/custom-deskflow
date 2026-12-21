/*
 * Custom Deskflow -- auto-find: the server announces itself on the local network
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "net/ServerBeaconAnnouncer.h"

#include "base/Log.h"
#include "net/SecureUtils.h"
#include "net/ServerBeacon.h"

#include <QHostAddress>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>
#include <QTimer>
#include <QUdpSocket>

namespace deskflow {

ServerBeaconAnnouncer::ServerBeaconAnnouncer(
    const QString &name, quint16 tcpPort, const QByteArray &sha256, quint16 udpPort
)
    : m_datagram(ServerBeacon::encode(name, tcpPort, sha256)),
      m_udpPort(udpPort)
{
  // do nothing
}

ServerBeaconAnnouncer::~ServerBeaconAnnouncer()
{
  stop();
}

Fingerprint ServerBeaconAnnouncer::certFileFingerprint(const QString &pemPath)
{
  return sslCertFileFingerprint(pemPath);
}

void ServerBeaconAnnouncer::start()
{
  if (m_socket != nullptr || m_datagram.isEmpty())
    return;

  m_socket = new QUdpSocket(this);
  m_timer = new QTimer(this);
  connect(m_timer, &QTimer::timeout, this, &ServerBeaconAnnouncer::announce);
  m_timer->start(2000);
  announce();
  LOG_INFO("auto-find: announcing this server on UDP port %u", static_cast<unsigned>(m_udpPort));
}

void ServerBeaconAnnouncer::stop()
{
  if (m_timer != nullptr) {
    m_timer->stop();
    delete m_timer;
    m_timer = nullptr;
  }
  if (m_socket != nullptr) {
    delete m_socket;
    m_socket = nullptr;
    LOG_DEBUG("auto-find: stopped announcing");
  }
}

void ServerBeaconAnnouncer::announce()
{
  if (m_socket == nullptr)
    return;

  QList<QHostAddress> targets{QHostAddress::Broadcast};
  for (const auto &iface : QNetworkInterface::allInterfaces()) {
    const auto flags = iface.flags();
    if (!flags.testFlag(QNetworkInterface::IsUp) || !flags.testFlag(QNetworkInterface::IsRunning) ||
        flags.testFlag(QNetworkInterface::IsLoopBack))
      continue;
    for (const auto &entry : iface.addressEntries()) {
      if (entry.ip().protocol() != QAbstractSocket::IPv4Protocol)
        continue;
      if (const auto broadcast = entry.broadcast(); !broadcast.isNull() && !targets.contains(broadcast))
        targets.append(broadcast);
    }
  }

  for (const auto &target : targets) {
    if (m_socket->writeDatagram(m_datagram, target, m_udpPort) < 0)
      LOG_DEBUG("auto-find: announce to %s failed: %s", qPrintable(target.toString()), qPrintable(m_socket->errorString()));
  }
}

} // namespace deskflow
