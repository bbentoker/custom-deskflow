/*
 * Custom Deskflow -- file copy and paste between computers
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "server/ClientProxy1_9.h"

#include "base/Log.h"
#include "deskflow/FileList.h"
#include "server/Server.h"

namespace {

std::string fileListOf(const IClipboard &clipboard)
{
  std::string list;
  if (clipboard.open(0)) {
    if (clipboard.has(IClipboard::Format::FileList)) {
      list = clipboard.get(IClipboard::Format::FileList);
    }
    clipboard.close();
  }
  return list;
}

} // namespace

ClientProxy1_9::ClientProxy1_9(
    const std::string &name, deskflow::IStream *adoptedStream, Server *server, IEventQueue *events
)
    : ClientProxy1_8(name, adoptedStream, server, events),
      m_files(
          getStream(), [this] { clipboardSender().wakeIdleWork(); }, deskflow::filelist::stagingRoot(),
          FileTransfer::configuredLimitBytes()
      )
{
  clipboardSender().setIdleWork([this] { return m_files.sendNext(); });
}

ClientProxy1_9::~ClientProxy1_9()
{
  clipboardSender().setIdleWork({});
}

void ClientProxy1_9::setClipboard(ClipboardID id, const IClipboard *clipboard)
{
  const bool sending = m_clipboard[id].m_dirty;
  ClientProxy1_8::setClipboard(id, clipboard);
  if (!sending || id != kClipboardClipboard) {
    return;
  }

  // another client's files would have to pass through here, which this fork does not do
  if (m_server->isClipboardOwnedByPrimary(id)) {
    m_files.setOffer(fileListOf(m_clipboard[id].m_clipboard));
  } else {
    m_files.setOffer({});
  }
}

bool ClientProxy1_9::parseMessage(const uint8_t *code)
{
  return m_files.parseMessage(code) || ClientProxy1_8::parseMessage(code);
}

void ClientProxy1_9::clipboardReceived(ClipboardID id, uint32_t sequence)
{
  const auto list = id == kClipboardClipboard ? fileListOf(m_clipboard[id].m_clipboard) : std::string();
  if (list.empty()) {
    if (id == kClipboardClipboard) {
      m_files.cancelFetch();
    }
    ClientProxy1_8::clipboardReceived(id, sequence);
    return;
  }

  // the server hears of the clipboard once the files are here, so a paste never finds them missing
  m_files.fetch(list, [this, id, sequence](bool ok, const std::string &localList, const std::string &) {
    Clipboard rewritten;
    deskflow::filelist::rewriteClipboard(rewritten, m_clipboard[id].m_clipboard, ok ? localList : std::string());
    Clipboard::copy(&m_clipboard[id].m_clipboard, &rewritten);
    ClientProxy1_8::clipboardReceived(id, sequence);
  });
}
