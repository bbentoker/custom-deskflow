/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2013 - 2016, 2026 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "deskflow/ClipboardTypes.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include <QElapsedTimer>
#include <QString>

class IEventQueue;

namespace deskflow {
class IStream;
}

class ClipboardSender
{
public:
  ClipboardSender(IEventQueue *events, deskflow::IStream *stream, const QString &peerName);
  ClipboardSender(ClipboardSender const &) = delete;
  ClipboardSender(ClipboardSender &&) = delete;
  ~ClipboardSender();

  ClipboardSender &operator=(ClipboardSender const &) = delete;
  ClipboardSender &operator=(ClipboardSender &&) = delete;

  void sendClipboard(std::string data, ClipboardID id, uint32_t sequence);
  void sendRemaining();

  //! Called after each flush while no clipboard is being sent, to send other paced data (fork: file transfers)
  void setIdleWork(std::function<bool()> work);

  //! Runs the idle work now unless a clipboard is being sent, whose last flush will run it
  void wakeIdleWork();

private:
  struct Transfer
  {
    std::string data;
    uint32_t sequence = 0;
  };

  void beginTransfer(ClipboardID id, Transfer transfer);
  void sendNextChunk();

  static constexpr size_t kChunkSize = 64 * 1024;

  IEventQueue *m_events;
  deskflow::IStream *m_stream;
  void *m_streamTarget;
  QString m_peerName;
  Transfer m_current;
  ClipboardID m_currentId = 0;
  size_t m_sent = 0;
  bool m_sending = false;
  std::array<std::optional<Transfer>, kClipboardEnd> m_queued;
  QElapsedTimer m_sinceStart;
  std::function<bool()> m_idleWork;
};
