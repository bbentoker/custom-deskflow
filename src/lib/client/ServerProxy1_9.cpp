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

ServerProxy::ConnectionResult ServerProxy1_9::parseMessage(const uint8_t *code)
{
  if (FileTransfer::isMessage(code)) {
    // file data can hold keep-alives back, but shows the server is alive
    resetKeepAliveAlarm();
    m_files.parseMessage(code);
    return ConnectionResult::Okay;
  }
  return ServerProxy1_8::parseMessage(code);
}

void ServerProxy1_9::clipboardReceived(ClipboardID id, const Clipboard &clipboard)
{
  const auto list = id == kClipboardClipboard ? fileListOf(clipboard) : std::string();
  if (list.empty()) {
    if (id == kClipboardClipboard) {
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
