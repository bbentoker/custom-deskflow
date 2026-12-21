/*
 * Custom Deskflow -- auto-find: the server announces itself on the local network
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "net/ServerFinder.h"

#include "base/Log.h"
#include "net/FingerprintDatabase.h"

#include <QNetworkDatagram>
#include <QUdpSocket>

namespace deskflow {

ServerFinder::ServerFinder(quint16 udpPort, const QString &trustedServersDb)
    : m_udpPort(udpPort),
      m_dbPath(trustedServersDb)
{
  // do nothing
}

ServerFinder::~ServerFinder()
{
  stop();
}

bool ServerFinder::isTrusted(const ServerBeacon &beacon, const QString &trustedServersDb)
{
  FingerprintDatabase db;
  db.read(trustedServersDb);
  return db.isTrusted(beacon.toFingerprint());
}

std::optional<ServerFinder::Found> ServerFinder::takeFound()
{
  std::scoped_lock lock{m_mutex};
  auto result = m_found;
  m_found.reset();
  return result;
}

void ServerFinder::start()
{
  if (m_socket != nullptr)
    return;

  m_socket = new QUdpSocket(this);
  if (!m_socket->bind(QHostAddress::AnyIPv4, m_udpPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
    LOG_WARN("auto-find: cannot listen on UDP port %u: %s", static_cast<unsigned>(m_udpPort), qPrintable(m_socket->errorString()));
    delete m_socket;
    m_socket = nullptr;
    return;
  }
  connect(m_socket, &QUdpSocket::readyRead, this, &ServerFinder::readPending);
}

void ServerFinder::stop()
{
  if (m_socket != nullptr) {
    delete m_socket;
    m_socket = nullptr;
  }
  std::scoped_lock lock{m_mutex};
  m_found.reset();
}

void ServerFinder::readPending()
{
  while (m_socket != nullptr && m_socket->hasPendingDatagrams()) {
    const auto datagram = m_socket->receiveDatagram();
    const auto beacon = ServerBeacon::parse(datagram.data());
    if (!beacon)
      continue;

    bool ok = false;
    const auto ip4 = datagram.senderAddress().toIPv4Address(&ok);
    if (!ok)
      continue;

    if (!isTrusted(*beacon, m_dbPath)) {
      LOG_DEBUG("auto-find: ignoring beacon from an untrusted server '%s'", qPrintable(beacon->name));
      continue;
    }

    std::scoped_lock lock{m_mutex};
    m_found = Found{QHostAddress(ip4).toString(), *beacon};
  }
}

} // namespace deskflow
