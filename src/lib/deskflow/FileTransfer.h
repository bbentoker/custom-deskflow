/*
 * Custom Deskflow -- file copy and paste between computers
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

#include <QElapsedTimer>

namespace deskflow {
class IStream;
}

//! Copies the files of a FileList clipboard over a connection, in both directions
/*!
One per connection. The computer that copied files offers their list; the
computer that pastes fetches every file and folder in it into a new folder in
its staging root, then puts the received paths on its clipboard.

Only the list offered last is served, and only the files in it and in its
folders. Data goes out a chunk at a time, from sendNext(), which the
connection's clipboard sender calls each time the stream has flushed, so
input keeps flowing while files are copied.

Messages (protocol 1.9):
- DFRQ id list: fetch the offered list
- DFST id count total: the transfer has count entries and total bytes
- DFEN id index isDir size path: the next entry, path relative and '/' separated
- DFCH id index data: data of the current file
- DFDN id: every entry sent
- DFER id reason: the transfer failed on the sending side
- DFCA id: the fetching side gave up
*/
class FileTransfer
{
public:
  //! \p ok with the paste side's FileList text, or not ok with a reason
  using FetchDone = std::function<void(bool ok, const std::string &localList, const std::string &error)>;

  FileTransfer(
      deskflow::IStream *stream, std::function<void()> wake, std::filesystem::path stagingRoot, uint64_t limitBytes
  );
  FileTransfer(FileTransfer const &) = delete;
  FileTransfer &operator=(FileTransfer const &) = delete;
  ~FileTransfer();

  //! The core's limit for one paste, from the settings
  static uint64_t configuredLimitBytes();

  //! True when \p code (4 bytes) is a file transfer message
  static bool isMessage(const uint8_t *code);

  //! Serves \p list from now on, an empty list serves nothing
  void setOffer(const std::string &list);

  //! Also serves \p list, the files of a drag that crossed to the peer, until the next drag
  void setDragOffer(const std::string &list);

  //! Where the files of the running fetch of \p list will be (FileList text), before they arrive
  std::string plannedLocalList(const std::string &list) const;

  //! Fetches the files in the peer's \p list, replacing a fetch still running (which never calls back)
  void fetch(const std::string &list, FetchDone done);

  //! Stops the current fetch without calling back and deletes what it received
  void cancelFetch();

  //! Reads the rest of a file transfer message, returns false when \p code is not one
  bool parseMessage(const uint8_t *code);

  //! Writes up to one chunk of a served transfer, returns false when nothing is being served
  bool sendNext();

  bool isFetching() const
  {
    return m_fetch.active;
  }

  bool isServing() const
  {
    return m_serve.active;
  }

  static constexpr size_t kChunkSize = 64 * 1024;

private:
  struct Entry
  {
    std::filesystem::path source;
    std::string path;
    bool isDir = false;
    uint64_t size = 0;
  };

  struct Serve
  {
    bool active = false;
    uint32_t id = 0;
    std::vector<Entry> entries;
    uint64_t total = 0;
    size_t index = 0;
    bool announced = false;
    uint64_t sent = 0;
    std::ifstream in;
    QElapsedTimer timer;
  };

  struct Fetch
  {
    bool active = false;
    uint32_t id = 0;
    std::filesystem::path dir;
    FetchDone done;
    bool started = false;
    uint32_t count = 0;
    uint64_t total = 0;
    uint64_t announced = 0;
    uint64_t received = 0;
    uint32_t next = 0;
    std::ofstream out;
    uint64_t remaining = 0;
    std::vector<std::string> topLevel;
    size_t items = 0;
    QElapsedTimer timer;
  };

  void onRequest();
  void onStart();
  void onEntry();
  void onChunk();
  void onDone();
  void onError();
  void onCancel();

  bool buildEntries(const std::vector<std::string> &paths, std::vector<Entry> &entries, std::string &error) const;
  void stopServing(const std::string &reason);
  void failFetch(const std::string &reason, bool tellPeer);
  void discardFetch();

  deskflow::IStream *m_stream;
  std::function<void()> m_wake;
  std::filesystem::path m_stagingRoot;
  uint64_t m_limitBytes;
  std::string m_offer;
  std::string m_dragOffer;
  uint32_t m_nextId = 1;
  Serve m_serve;
  Fetch m_fetch;
};
