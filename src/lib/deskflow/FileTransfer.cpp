/*
 * Custom Deskflow -- file copy and paste between computers
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "deskflow/FileTransfer.h"

#include "base/Log.h"
#include "common/Settings.h"
#include "deskflow/ClipboardChunk.h"
#include "deskflow/FileList.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"
#include "deskflow/IClipboard.h"
#include "deskflow/ipc/CoreIpc.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <set>
#include <memory>
#include <thread>
#include <future>

namespace fs = std::filesystem;
using namespace deskflow::filelist;

namespace {

constexpr auto kKeepTransfers = std::chrono::hours(24);
constexpr uint64_t kFreeSpaceMargin = 64ull * 1024 * 1024;
constexpr int kMaxMessagesPerSend = 256;

uint64_t join(uint32_t hi, uint32_t lo)
{
  return (static_cast<uint64_t>(hi) << 32) | lo;
}

uint32_t high(uint64_t v)
{
  return static_cast<uint32_t>(v >> 32);
}

uint32_t low(uint64_t v)
{
  return static_cast<uint32_t>(v & 0xffffffffu);
}

bool isJunk(const std::string &name)
{
  return name == ".DS_Store" || name == "Thumbs.db" || name == "desktop.ini";
}

// a name the peer accepts as one path part: '/' separates parts, ':' and '\' are refused
std::string wireName(const fs::path &name)
{
  auto text = toUtf8(name);
  std::ranges::replace_if(text, [](char c) { return c == ':' || c == '\\' || c == '/'; }, '_');
  return text;
}

std::string uniqueTopLevel(const std::string &name, std::set<std::string> &taken)
{
  auto candidate = name;
  const auto dot = name.find('.', 1);
  const auto stem = name.substr(0, dot);
  const auto ext = dot == std::string::npos ? std::string() : name.substr(dot);
  for (int n = 2; taken.contains(candidate); ++n) {
    candidate = stem + " (" + std::to_string(n) + ")" + ext;
  }
  taken.insert(candidate);
  return candidate;
}

QByteArray describe(uint64_t bytes, qint64 ms)
{
  return ClipboardChunk::describeTransfer(static_cast<size_t>(bytes), ms);
}

// opens each file, or lists each folder, on another thread; false if that takes longer than a moment,
// which on macOS means it is waiting for the user to allow it
bool readableWithoutWaiting(const std::vector<std::string> &paths)
{
  auto done = std::make_shared<std::promise<void>>();
  auto future = done->get_future();
  std::thread([paths, done] {
    for (const auto &path : paths) {
      std::error_code ec;
      const auto p = fromUtf8(path);
      if (fs::is_directory(p, ec)) {
        fs::directory_iterator it(p, ec);
      } else {
        std::ifstream probe(p, std::ios::binary);
      }
    }
    done->set_value();
  }).detach();
  return future.wait_for(std::chrono::milliseconds(1500)) == std::future_status::ready;
}

} // namespace

FileTransfer::FileTransfer(
    deskflow::IStream *stream, std::function<void()> wake, std::filesystem::path stagingRoot, uint64_t limitBytes
)
    : m_stream(stream),
      m_wake(std::move(wake)),
      m_stagingRoot(std::move(stagingRoot)),
      m_limitBytes(limitBytes)
{
}

FileTransfer::~FileTransfer()
{
  discardFetch();
}

uint64_t FileTransfer::configuredLimitBytes()
{
  return Settings::value(Settings::Core::FileTransferLimit).toULongLong() * 1024 * 1024;
}

bool FileTransfer::isMessage(const uint8_t *code)
{
  for (const char *message : {kMsgDFileRequest, kMsgDFileStart, kMsgDFileEntry, kMsgDFileChunk, kMsgDFileDone,
                              kMsgDFileError, kMsgDFileCancel}) {
    if (std::memcmp(code, message, 4) == 0) {
      return true;
    }
  }
  return false;
}

void FileTransfer::setOffer(const std::string &list)
{
  if (list != m_offer) {
    LOG_DEBUG("offering %zu copied files", decode(list).size());
    m_offer = list;
  }
}

bool FileTransfer::parseMessage(const uint8_t *code)
{
  if (std::memcmp(code, kMsgDFileChunk, 4) == 0) {
    onChunk();
  } else if (std::memcmp(code, kMsgDFileEntry, 4) == 0) {
    onEntry();
  } else if (std::memcmp(code, kMsgDFileRequest, 4) == 0) {
    onRequest();
  } else if (std::memcmp(code, kMsgDFileStart, 4) == 0) {
    onStart();
  } else if (std::memcmp(code, kMsgDFileDone, 4) == 0) {
    onDone();
  } else if (std::memcmp(code, kMsgDFileError, 4) == 0) {
    onError();
  } else if (std::memcmp(code, kMsgDFileCancel, 4) == 0) {
    onCancel();
  } else {
    return false;
  }
  return true;
}

//
// serving side
//

bool FileTransfer::buildEntries(
    const std::vector<std::string> &paths, std::vector<Entry> &entries, std::string &error
) const
{
  std::set<std::string> taken;
  for (const auto &text : paths) {
    const auto root = fromUtf8(text);
    std::error_code ec;
    const auto status = fs::symlink_status(root, ec);
    if (ec || !fs::exists(status)) {
      error = "copied file is gone: " + text;
      return false;
    }
    if (fs::is_symlink(status)) {
      LOG_DEBUG("not sending link %s", text.c_str());
      continue;
    }

    const auto top = uniqueTopLevel(wireName(root.filename()), taken);
    if (fs::is_regular_file(status)) {
      entries.push_back({root, top, false, fs::file_size(root, ec)});
      if (ec) {
        error = "cannot read size of " + text;
        return false;
      }
      continue;
    }
    if (!fs::is_directory(status)) {
      LOG_DEBUG("not sending special file %s", text.c_str());
      continue;
    }

    entries.push_back({root, top, true, 0});
    fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec);
    if (ec) {
      error = "cannot read folder " + text;
      return false;
    }
    for (const fs::recursive_directory_iterator end; it != end; it.increment(ec)) {
      if (ec) {
        error = "cannot read folder " + text + ": " + ec.message();
        return false;
      }
      const auto entryStatus = it->symlink_status(ec);
      const auto name = toUtf8(it->path().filename());
      if (ec || fs::is_symlink(entryStatus) || isJunk(name)) {
        if (fs::is_directory(entryStatus) && !fs::is_symlink(entryStatus)) {
          it.disable_recursion_pending();
        }
        continue;
      }
      std::string relative = top;
      for (const auto &part : fs::relative(it->path(), root, ec)) {
        relative += "/" + wireName(part);
      }
      if (fs::is_directory(entryStatus)) {
        entries.push_back({it->path(), relative, true, 0});
      } else if (fs::is_regular_file(entryStatus)) {
        entries.push_back({it->path(), relative, false, it->file_size(ec)});
        if (ec) {
          error = "cannot read size of " + toUtf8(it->path());
          return false;
        }
      }
    }
  }
  return true;
}

void FileTransfer::setDragOffer(const std::string &list)
{
  if (list != m_dragOffer) {
    LOG_DEBUG("offering %zu dragged files", decode(list).size());
    m_dragOffer = list;
  }
}

std::string FileTransfer::plannedLocalList(const std::string &list) const
{
  if (!m_fetch.active) {
    return {};
  }
  // the same names the sending side gives (buildEntries) and this side writes (onEntry)
  std::set<std::string> taken;
  std::vector<std::string> paths;
  for (const auto &text : decode(list)) {
    // the peer's path: Windows separates with '\\', which a Mac would read as part of the name
    const auto slash = text.find_last_of("/\\");
    const auto base = slash == std::string::npos ? text : text.substr(slash + 1);
    auto name = uniqueTopLevel(wireName(fromUtf8(base)), taken);
#if defined(_WIN32)
    name = windowsSafeName(name);
#endif
    paths.push_back(toUtf8(m_fetch.dir / fromUtf8(name)));
  }
  return encode(paths);
}

void FileTransfer::onRequest()
{
  uint32_t id = 0;
  std::string list;
  if (!ProtocolUtil::readf(m_stream, kMsgDFileRequest + 4, &id, &list)) {
    return;
  }

  if (m_serve.active) {
    LOG_DEBUG("file transfer %u replaced by a new request", m_serve.id);
    stopServing({});
  }

  // macOS may stop to ask the user before files in Downloads, Desktop or Documents are read; waiting
  // here would stop this whole program (and on a Mac with the cursor away, the input to answer it)
  if (!list.empty() && !readableWithoutWaiting(decode(list))) {
    LOG_WARN("reading the copied files waits for a permission, not sending them now");
    std::string reason = "the computer that copied them is asking for permission to read them: allow it there, then "
                         "copy again";
    ProtocolUtil::writef(m_stream, kMsgDFileError, id, &reason);
    return;
  }

  if (list.empty() || (list != m_offer && list != m_dragOffer)) {
    LOG_WARN("peer asked for files that are no longer copied");
    std::string reason = "the files are no longer copied";
    ProtocolUtil::writef(m_stream, kMsgDFileError, id, &reason);
    return;
  }

  std::vector<Entry> entries;
  std::string error;
  if (!buildEntries(decode(list), entries, error)) {
    LOG_WARN("cannot send copied files: %s", error.c_str());
    ProtocolUtil::writef(m_stream, kMsgDFileError, id, &error);
    return;
  }

  uint64_t total = 0;
  for (const auto &entry : entries) {
    total += entry.size;
  }

  m_serve = {};
  m_serve.active = true;
  m_serve.id = id;
  m_serve.entries = std::move(entries);
  m_serve.total = total;
  m_serve.timer.start();
  LOG_INFO(
      "sending copied files, transfer %u: %zu entries, %s", id, m_serve.entries.size(),
      IClipboard::formatSize(total).constData()
  );
  ProtocolUtil::writef(
      m_stream, kMsgDFileStart, id, static_cast<uint32_t>(m_serve.entries.size()), high(total), low(total)
  );
  if (m_wake) {
    m_wake();
  }
}

bool FileTransfer::sendNext()
{
  if (!m_serve.active) {
    return false;
  }

  size_t written = 0;
  for (int messages = 0; m_serve.active && written < kChunkSize && messages < kMaxMessagesPerSend; ++messages) {
    if (m_serve.index == m_serve.entries.size()) {
      ProtocolUtil::writef(m_stream, kMsgDFileDone, m_serve.id);
      LOG_INFO(
          "sent copied files, transfer %u: %s", m_serve.id, describe(m_serve.total, m_serve.timer.elapsed()).constData()
      );
      m_serve = {};
      break;
    }

    auto &entry = m_serve.entries[m_serve.index];
    const auto index = static_cast<uint32_t>(m_serve.index);
    if (!m_serve.announced) {
      LOG_VERBOSE("sending %s (%llu bytes)", entry.path.c_str(), static_cast<unsigned long long>(entry.size));
      ProtocolUtil::writef(
          m_stream, kMsgDFileEntry, m_serve.id, index, static_cast<uint32_t>(entry.isDir ? 1 : 0), high(entry.size),
          low(entry.size), &entry.path
      );
      if (entry.isDir || entry.size == 0) {
        ++m_serve.index;
        continue;
      }
      m_serve.in.open(entry.source, std::ios::binary);
      if (!m_serve.in) {
        stopServing("cannot open " + toUtf8(entry.source));
        break;
      }
      m_serve.announced = true;
      m_serve.sent = 0;
    }

    const auto size = static_cast<size_t>(std::min<uint64_t>(kChunkSize - written, entry.size - m_serve.sent));
    std::string data(size, '\0');
    m_serve.in.read(data.data(), static_cast<std::streamsize>(size));
    if (static_cast<size_t>(m_serve.in.gcount()) != size) {
      stopServing("file changed while sending: " + toUtf8(entry.source));
      break;
    }
    ProtocolUtil::writef(m_stream, kMsgDFileChunk, m_serve.id, index, &data);
    written += size;
    m_serve.sent += size;
    if (m_serve.sent == entry.size) {
      m_serve.in.close();
      m_serve.announced = false;
      ++m_serve.index;
    }
  }
  return true;
}

void FileTransfer::stopServing(const std::string &reason)
{
  if (!reason.empty()) {
    LOG_WARN("file transfer %u failed: %s", m_serve.id, reason.c_str());
    auto copy = reason;
    ProtocolUtil::writef(m_stream, kMsgDFileError, m_serve.id, &copy);
  }
  m_serve = {};
}

void FileTransfer::onCancel()
{
  uint32_t id = 0;
  if (!ProtocolUtil::readf(m_stream, kMsgDFileCancel + 4, &id)) {
    return;
  }
  if (m_serve.active && m_serve.id == id) {
    LOG_INFO("peer stopped file transfer %u", id);
    m_serve = {};
  }
}

//
// fetching side
//

void FileTransfer::fetch(const std::string &list, FetchDone done)
{
  cancelFetch();

  std::error_code ec;
  fs::create_directories(m_stagingRoot, ec);
  removeOldTransfers(m_stagingRoot, kKeepTransfers);

  const auto id = m_nextId++;
  const auto stamp = std::chrono::duration_cast<std::chrono::seconds>(
                         std::chrono::system_clock::now().time_since_epoch()
  )
                         .count();
  const auto dir = m_stagingRoot / (std::to_string(stamp) + "-" + std::to_string(id));
  if (!fs::create_directories(dir, ec) || ec) {
    const auto reason = "cannot create folder " + toUtf8(dir) + ": " + ec.message();
    LOG_WARN("cannot receive copied files: %s", reason.c_str());
    done(false, {}, reason);
    return;
  }

  m_fetch = {};
  m_fetch.active = true;
  m_fetch.id = id;
  m_fetch.dir = dir;
  m_fetch.done = std::move(done);
  m_fetch.items = decode(list).size();
  m_fetch.timer.start();
  LOG_INFO("fetching %zu copied files, transfer %u", decode(list).size(), id);
  auto copy = list;
  ProtocolUtil::writef(m_stream, kMsgDFileRequest, id, &copy);
}

void FileTransfer::cancelFetch()
{
  if (m_fetch.active) {
    LOG_DEBUG("cancelling file transfer %u", m_fetch.id);
    ProtocolUtil::writef(m_stream, kMsgDFileCancel, m_fetch.id);
    discardFetch();
  }
}

void FileTransfer::discardFetch()
{
  if (!m_fetch.active) {
    return;
  }
  m_fetch.out.close();
  std::error_code ec;
  fs::remove_all(m_fetch.dir, ec);
  m_fetch = {};
}

void FileTransfer::failFetch(const std::string &reason, bool tellPeer)
{
  LOG_WARN("could not receive copied files, transfer %u: %s", m_fetch.id, reason.c_str());
  if (tellPeer) {
    ProtocolUtil::writef(m_stream, kMsgDFileCancel, m_fetch.id);
  }
  auto done = std::move(m_fetch.done);
  discardFetch();
  ipcSendToClient(QStringLiteral("filesFailed"), QString::fromStdString(reason));
  if (done) {
    done(false, {}, reason);
  }
}

void FileTransfer::onStart()
{
  uint32_t id = 0;
  uint32_t count = 0;
  uint32_t totalHigh = 0;
  uint32_t totalLow = 0;
  if (!ProtocolUtil::readf(m_stream, kMsgDFileStart + 4, &id, &count, &totalHigh, &totalLow) || !m_fetch.active ||
      id != m_fetch.id) {
    return;
  }
  if (m_fetch.started) {
    failFetch("transfer started twice", true);
    return;
  }

  const auto total = join(totalHigh, totalLow);
  if (total > m_limitBytes) {
    failFetch(
        std::string("the files are ") + IClipboard::formatSize(total).constData() + ", over the limit of " +
            IClipboard::formatSize(m_limitBytes).constData(),
        true
    );
    return;
  }
  std::error_code ec;
  const auto space = fs::space(m_fetch.dir, ec);
  if (!ec && space.available < total + kFreeSpaceMargin) {
    failFetch(std::string("not enough free disk space for ") + IClipboard::formatSize(total).constData(), true);
    return;
  }

  LOG_DEBUG("receiving %u entries, %s", count, IClipboard::formatSize(total).constData());
  m_fetch.started = true;
  m_fetch.count = count;
  m_fetch.total = total;
  ipcSendToClient(QStringLiteral("filesReceiving"), QStringLiteral("%1,%2").arg(m_fetch.items).arg(total));
}

void FileTransfer::onEntry()
{
  uint32_t id = 0;
  uint32_t index = 0;
  uint8_t isDir = 0;
  uint32_t sizeHigh = 0;
  uint32_t sizeLow = 0;
  std::string path;
  if (!ProtocolUtil::readf(m_stream, kMsgDFileEntry + 4, &id, &index, &isDir, &sizeHigh, &sizeLow, &path) ||
      !m_fetch.active || id != m_fetch.id) {
    return;
  }

  const auto size = join(sizeHigh, sizeLow);
  if (!m_fetch.started || index != m_fetch.next || index >= m_fetch.count || m_fetch.remaining != 0) {
    failFetch("entries out of order", true);
    return;
  }
  if (!isSafeRelativePath(path)) {
    failFetch("unsafe path from peer: " + path, true);
    return;
  }
  m_fetch.announced += size;
  if (m_fetch.announced > m_fetch.total) {
    failFetch("more data than announced", true);
    return;
  }

  fs::path local = m_fetch.dir;
  std::string localName;
  for (size_t start = 0; start <= path.size();) {
    auto end = path.find('/', start);
    if (end == std::string::npos) {
      end = path.size();
    }
#if defined(_WIN32)
    localName = windowsSafeName(path.substr(start, end - start));
#else
    localName = path.substr(start, end - start);
#endif
    local /= fromUtf8(localName);
    start = end + 1;
  }

  std::error_code ec;
  if (isDir) {
    fs::create_directories(local, ec);
  } else {
    fs::create_directories(local.parent_path(), ec);
    if (!ec) {
      m_fetch.out.open(local, std::ios::binary | std::ios::trunc);
      if (!m_fetch.out) {
        failFetch("cannot write " + toUtf8(local), true);
        return;
      }
      m_fetch.remaining = size;
      if (size == 0) {
        m_fetch.out.close();
      }
    }
  }
  if (ec) {
    failFetch("cannot create " + toUtf8(local) + ": " + ec.message(), true);
    return;
  }

  if (path.find('/') == std::string::npos) {
    m_fetch.topLevel.push_back(toUtf8(local));
  }
  ++m_fetch.next;
}

void FileTransfer::onChunk()
{
  uint32_t id = 0;
  uint32_t index = 0;
  std::string data;
  if (!ProtocolUtil::readf(m_stream, kMsgDFileChunk + 4, &id, &index, &data) || !m_fetch.active ||
      id != m_fetch.id) {
    return;
  }

  if (m_fetch.next == 0 || index != m_fetch.next - 1 || !m_fetch.out.is_open() || data.size() > m_fetch.remaining) {
    failFetch("file data out of order", true);
    return;
  }
  m_fetch.out.write(data.data(), static_cast<std::streamsize>(data.size()));
  if (!m_fetch.out) {
    failFetch("cannot write received file (disk full?)", true);
    return;
  }
  m_fetch.remaining -= data.size();
  m_fetch.received += data.size();
  if (m_fetch.remaining == 0) {
    m_fetch.out.close();
    if (m_fetch.out.fail()) {
      failFetch("cannot finish writing a received file", true);
    }
  }
}

void FileTransfer::onDone()
{
  uint32_t id = 0;
  if (!ProtocolUtil::readf(m_stream, kMsgDFileDone + 4, &id) || !m_fetch.active || id != m_fetch.id) {
    return;
  }
  if (!m_fetch.started || m_fetch.next != m_fetch.count || m_fetch.remaining != 0) {
    failFetch("transfer ended early", false);
    return;
  }

  LOG_INFO(
      "received copied files, transfer %u: %s into %s", id,
      describe(m_fetch.received, m_fetch.timer.elapsed()).constData(), toUtf8(m_fetch.dir).c_str()
  );
  ipcSendToClient(QStringLiteral("filesReceived"), QString::number(m_fetch.items));
  auto done = std::move(m_fetch.done);
  const auto list = encode(m_fetch.topLevel);
  // the files stay until the next fetch older than a day removes them
  m_fetch = {};
  if (done) {
    done(true, list, {});
  }
}

void FileTransfer::onError()
{
  uint32_t id = 0;
  std::string reason;
  if (!ProtocolUtil::readf(m_stream, kMsgDFileError + 4, &id, &reason) || !m_fetch.active || id != m_fetch.id) {
    return;
  }
  failFetch("the other computer could not send the files: " + reason, false);
}
