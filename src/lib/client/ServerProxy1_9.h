/*
 * Custom Deskflow -- file copy and paste between computers
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "client/ServerProxy1_8.h"
#include "deskflow/FileTransfer.h"

//! Proxy for server implementing protocol version 1.9: copied files are pasted on the other computer
/*!
Files this client copied are offered with its clipboard. Files the server
copied are fetched into the staging folder before the clipboard is set, which
then holds the local copies.
*/
class ServerProxy1_9 : public ServerProxy1_8
{
public:
  ServerProxy1_9(Client *client, deskflow::IStream *stream, IEventQueue *events);
  ~ServerProxy1_9() override;

  void onClipboardChanged(ClipboardID id, const IClipboard *clipboard) override;
  void onFileDragAtEdge(const std::string &list) override;

protected:
  ConnectionResult parseMessage(const uint8_t *code) override;
  void clipboardReceived(ClipboardID id, const Clipboard &clipboard) override;

private:
  void fileDragEntered();
  void finishFileDrag(bool ok, const std::string &localList);

  FileTransfer m_files;

  // a drag of the server's files is on this computer while they arrive; the drop (left button
  // up) waits for them
  bool m_dragArriving = false;
  bool m_dropWaiting = false;

  // files of this computer's drag at the screen edge, which the server may take over
  std::string m_edgeDragFiles;
};
