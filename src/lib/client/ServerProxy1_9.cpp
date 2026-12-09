/*
 * Custom Deskflow -- file copy and paste between computers
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "client/ServerProxy1_9.h"

#include "base/Log.h"
#include "client/Client.h"
#include "deskflow/Clipboard.h"
#include "deskflow/FileList.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"

#include <cstring>

#include <memory>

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

ServerProxy1_9::ServerProxy1_9(Client *client, deskflow::IStream *stream, IEventQueue *events)
    : ServerProxy1_8(client, stream, events),
      m_files(
          stream, [this] { clipboardSender().wakeIdleWork(); }, deskflow::filelist::stagingRoot(),
          FileTransfer::configuredLimitBytes()
      )
{
  clipboardSender().setIdleWork([this] { return m_files.sendNext(); });
}

ServerProxy1_9::~ServerProxy1_9()
{
  clipboardSender().setIdleWork({});
}

void ServerProxy1_9::onClipboardChanged(ClipboardID id, const IClipboard *clipboard)
{
  if (id == kClipboardClipboard) {
    m_files.setOffer(fileListOf(*clipboard));
  }
  ServerProxy1_8::onClipboardChanged(id, clipboard);
}

void ServerProxy1_9::onFileDragAtEdge(const std::string &list)
{
  if (list == m_edgeDragFiles) {
    return;
  }
  LOG_DEBUG("drag of %zu files %s the screen edge", deskflow::filelist::decode(list).size(), list.empty() ? "left" : "reached");
  m_edgeDragFiles = list;
  if (!list.empty()) {
    m_files.setDragOffer(list);
  }
  auto copy = list;
  ProtocolUtil::writef(getStream(), kMsgDFileDrag, &copy);
}

ServerProxy::ConnectionResult ServerProxy1_9::parseMessage(const uint8_t *code)
{
  if (!m_edgeDragFiles.empty() && std::memcmp(code, kMsgCLeave, 4) == 0) {
    // the drag goes on on the server: release it here over the edge, where nothing takes it
    LOG_INFO("drag of files went on to the server, dropping it here on nothing");
    m_edgeDragFiles.clear();
    getClient()->mouseUp(kButtonLeft);
  }
  if (std::memcmp(code, kMsgDFileDrag, 4) == 0) {
    fileDragEntered();
    return ConnectionResult::Okay;
  }
  if (m_dragArriving && std::memcmp(code, kMsgDMouseUp, 4) == 0) {
    int8_t id = 0;
    ProtocolUtil::readf(getStream(), kMsgDMouseUp + 4, &id);
    if (static_cast<ButtonID>(id) == kButtonLeft) {
      LOG_INFO("drop waits for the dragged files to arrive");
      m_dropWaiting = true;
    } else {
      getClient()->mouseUp(static_cast<ButtonID>(id));
    }
    return ConnectionResult::Okay;
  }
  if (FileTransfer::isMessage(code)) {
    // file data can hold keep-alives back, but shows the server is alive
    resetKeepAliveAlarm();
    m_files.parseMessage(code);
    return ConnectionResult::Okay;
  }
  return ServerProxy1_8::parseMessage(code);
}

void ServerProxy1_9::fileDragEntered()
{
  std::string list;
  if (!ProtocolUtil::readf(getStream(), kMsgDFileDrag + 4, &list)) {
    return;
  }
  if (m_dragArriving) {
    finishFileDrag(false, {});
  }

  LOG_INFO("file drag of %zu items entered, fetching them", deskflow::filelist::decode(list).size());
  m_dragArriving = true;
  m_dropWaiting = false;
  m_files.fetch(list, [this](bool ok, const std::string &localList, const std::string &) {
    finishFileDrag(ok, localList);
  });
  if (m_files.isFetching()) {
    getClient()->startFileDrag(m_files.plannedLocalList(list));
  }
}

void ServerProxy1_9::finishFileDrag(bool ok, const std::string &localList)
{
  if (!m_dragArriving) {
    return;
  }
  m_dragArriving = false;
  getClient()->finishFileDrag(ok ? localList : std::string());
  if (m_dropWaiting) {
    m_dropWaiting = false;
    LOG_INFO("dragged files %s, dropping", ok ? "arrived" : "did not arrive");
    getClient()->mouseUp(kButtonLeft);
  }
}

void ServerProxy1_9::clipboardReceived(ClipboardID id, const Clipboard &clipboard)
{
  const auto list = id == kClipboardClipboard ? fileListOf(clipboard) : std::string();
  // a clipboard of files fetches them instead of a drag's files, which then never arrive
  if (m_dragArriving && !list.empty()) {
    finishFileDrag(false, {});
  }

  if (list.empty()) {
    // a clipboard without files ends a clipboard fetch, never a drag's (one is sent along on enter)
    if (id == kClipboardClipboard && !m_dragArriving) {
      m_files.cancelFetch();
    }
    ServerProxy1_8::clipboardReceived(id, clipboard);
    return;
  }

  // the clipboard is set once the files are here, so a paste never finds them missing
  auto received = std::make_shared<Clipboard>();
  Clipboard::copy(received.get(), &clipboard);
  m_files.fetch(list, [this, id, received](bool ok, const std::string &localList, const std::string &) {
    Clipboard rewritten;
    deskflow::filelist::rewriteClipboard(rewritten, *received, ok ? localList : std::string());
    getClient()->setClipboard(id, &rewritten);
    LOG_INFO("clipboard was updated with %s", ok ? "the copied files" : "the copy without its files");
  });
}
