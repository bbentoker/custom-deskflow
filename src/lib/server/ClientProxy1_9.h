/*
 * Custom Deskflow -- file copy and paste between computers
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "deskflow/FileTransfer.h"
#include "server/ClientProxy1_8.h"

//! Proxy for client implementing protocol version 1.9: copied files are pasted on the other computer
/*!
Files the primary copied are offered to the client with the clipboard. Files the
client copied are fetched into the staging folder before the server hears of
the new clipboard, which then holds the local copies.
*/
class ClientProxy1_9 : public ClientProxy1_8
{
public:
  ClientProxy1_9(const std::string &name, deskflow::IStream *adoptedStream, Server *server, IEventQueue *events);
  ~ClientProxy1_9() override;

  void setClipboard(ClipboardID id, const IClipboard *clipboard) override;
  bool canReceiveFileDrag() const override
  {
    return true;
  }
  void fileDragEntered(const std::string &list) override;
  std::string fetchFileDrag(const std::string &list, std::function<void(const std::string &)> done) override;

protected:
  bool parseMessage(const uint8_t *code) override;
  void clipboardReceived(ClipboardID id, uint32_t sequence) override;

private:
  FileTransfer m_files;

  // told when the files of the client's drag arrived, or that they never will
  std::function<void(const std::string &)> m_dragDone;
};
