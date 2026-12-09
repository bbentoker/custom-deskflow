/*
 * Custom Deskflow -- file copy and paste between computers
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "server/ClientProxy1_9.h"

#include "base/Log.h"
#include "deskflow/FileList.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"
#include "server/Server.h"

#include <utility>

#include <cstring>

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
  if (m_dragDone) {
    std::exchange(m_dragDone, nullptr)({});
  }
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

void ClientProxy1_9::fileDragEntered(const std::string &list)
{
  LOG_DEBUG("file drag of %zu items entered \"%s\"", deskflow::filelist::decode(list).size(), getName().c_str());
  m_files.setDragOffer(list);
  auto copy = list;
  ProtocolUtil::writef(getStream(), kMsgDFileDrag, &copy);
}

std::string ClientProxy1_9::fetchFileDrag(const std::string &list, std::function<void(const std::string &)> done)
{
  if (m_dragDone) {
    std::exchange(m_dragDone, nullptr)({});
  }
  m_dragDone = std::move(done);
  m_files.fetch(list, [this](bool ok, const std::string &localList, const std::string &) {
    if (m_dragDone) {
      std::exchange(m_dragDone, nullptr)(ok ? localList : std::string());
    }
  });
  if (!m_files.isFetching()) {
    if (m_dragDone) {
      std::exchange(m_dragDone, nullptr)({});
    }
    return {};
  }
  return m_files.plannedLocalList(list);
}

bool ClientProxy1_9::parseMessage(const uint8_t *code)
{
  if (std::memcmp(code, kMsgDFileDrag, 4) == 0) {
    std::string list;
    if (ProtocolUtil::readf(getStream(), kMsgDFileDrag + 4, &list)) {
      m_server->clientFileDragAtEdge(this, list);
    }
    return true;
  }
  return m_files.parseMessage(code) || ClientProxy1_8::parseMessage(code);
}

void ClientProxy1_9::clipboardReceived(ClipboardID id, uint32_t sequence)
{
  const auto list = id == kClipboardClipboard ? fileListOf(m_clipboard[id].m_clipboard) : std::string();
  if (list.empty()) {
    // a clipboard without files ends a clipboard fetch, never a drag's (one comes along on leave)
    if (id == kClipboardClipboard && !m_dragDone) {
      m_files.cancelFetch();
    }
    ClientProxy1_8::clipboardReceived(id, sequence);
    return;
  }

  // the server hears of the clipboard once the files are here, so a paste never finds them missing
  if (m_dragDone) {
    std::exchange(m_dragDone, nullptr)({});
  }
  m_files.fetch(list, [this, id, sequence](bool ok, const std::string &localList, const std::string &) {
    Clipboard rewritten;
    deskflow::filelist::rewriteClipboard(rewritten, m_clipboard[id].m_clipboard, ok ? localList : std::string());
    Clipboard::copy(&m_clipboard[id].m_clipboard, &rewritten);
    ClientProxy1_8::clipboardReceived(id, sequence);
  });
}
