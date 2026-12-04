/*
 * Custom Deskflow -- file copy and paste between computers
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "FileTransferTests.h"

#include "deskflow/FileList.h"
#include "deskflow/FileTransfer.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"
#include "deskflow/ipc/CoreIpcServer.h"
#include "io/IStream.h"

#include <QTemporaryDir>

#include <fstream>
#include <optional>

namespace fs = std::filesystem;
using namespace deskflow::filelist;

namespace {

// one end of an in-memory connection: what it writes, the other end reads
class PipeEnd : public deskflow::IStream
{
public:
  PipeEnd *peer = nullptr;
  std::string input;

  void close() override
  {
  }
  uint32_t read(void *buffer, uint32_t n) override
  {
    const auto take = std::min<size_t>(n, input.size());
    if (buffer != nullptr) {
      std::memcpy(buffer, input.data(), take);
    }
    input.erase(0, take);
    return static_cast<uint32_t>(take);
  }
  void write(const void *buffer, uint32_t n) override
  {
    peer->input.append(static_cast<const char *>(buffer), n);
  }
  void flush() override
  {
  }
  void shutdownInput() override
  {
  }
  void shutdownOutput() override
  {
  }
  void *getEventTarget() const override
  {
    return const_cast<PipeEnd *>(this);
  }
  bool isReady() const override
  {
    return !input.empty();
  }
  uint32_t getSize() const override
  {
    return static_cast<uint32_t>(input.size());
  }
};

struct Result
{
  bool called = false;
  bool ok = false;
  std::string list;
  std::string error;
};

struct Link
{
  PipeEnd pasteEnd;
  PipeEnd copyEnd;
  std::optional<FileTransfer> paste;
  std::optional<FileTransfer> copy;

  Link(const fs::path &staging, uint64_t limit = 1ull << 30)
  {
    pasteEnd.peer = &copyEnd;
    copyEnd.peer = &pasteEnd;
    paste.emplace(&pasteEnd, nullptr, staging, limit);
    copy.emplace(&copyEnd, nullptr, staging / "unused", limit);
  }

  static bool deliver(PipeEnd &end, FileTransfer &transfer)
  {
    bool any = false;
    while (end.input.size() >= 4) {
      uint8_t code[4];
      end.read(code, 4);
      if (!transfer.parseMessage(code)) {
        return false;
      }
      any = true;
    }
    return any;
  }

  bool pump()
  {
    for (int round = 0; round < 100000; ++round) {
      bool progressed = false;
      progressed |= deliver(copyEnd, *copy);
      progressed |= deliver(pasteEnd, *paste);
      progressed |= copy->sendNext();
      if (!progressed) {
        return true;
      }
    }
    return false;
  }

  Result fetch(const std::string &list)
  {
    Result result;
    paste->fetch(list, [&result](bool ok, const std::string &localList, const std::string &error) {
      result = {true, ok, localList, error};
    });
    pump();
    return result;
  }
};

void writeFile(const fs::path &path, const std::string &data)
{
  fs::create_directories(path.parent_path());
  std::ofstream(path, std::ios::binary).write(data.data(), static_cast<std::streamsize>(data.size()));
}

std::string readFile(const fs::path &path)
{
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), {});
}

fs::path dirPath(const QTemporaryDir &dir, const char *name)
{
  return fromUtf8(dir.filePath(QString::fromUtf8(name)).toStdString());
}

bool isEmptyDir(const fs::path &path)
{
  std::error_code ec;
  return !fs::exists(path, ec) || fs::is_empty(path, ec);
}

} // namespace

void FileTransferTests::initTestCase()
{
  m_log.setFilter(LogLevel::Level::Debug);
  // transfers tell the app what they do
  new deskflow::core::ipc::CoreIpcServer(this);
}

void FileTransferTests::listRoundTrip()
{
  const std::vector<std::string> expected = {"/a b/c.txt", "C:\\Users\\x\\d.png", "/ü/ş.txt"};
  QCOMPARE(decode("/a b/c.txt\r\nC:\\Users\\x\\d.png\n\n/ü/ş.txt\n"), expected);
  QCOMPARE(decode(encode(expected)), expected);
  QVERIFY(decode("").empty());
}

void FileTransferTests::safeRelativePaths()
{
  QVERIFY(isSafeRelativePath("a.txt"));
  QVERIFY(isSafeRelativePath("folder/sub/b.bin"));
  QVERIFY(isSafeRelativePath("..hidden/x"));
  for (const char *bad : {"", "/etc/passwd", "a/../b", "..", ".", "a//b", "a/", "./a", "a\\b", "C:/x", "a/./b"}) {
    QVERIFY2(!isSafeRelativePath(bad), bad);
  }
}

void FileTransferTests::windowsSafeNames()
{
  QCOMPARE(windowsSafeName("a:b?.txt"), std::string("a_b_.txt"));
  QCOMPARE(windowsSafeName("name. "), std::string("name"));
  QCOMPARE(windowsSafeName("con.txt"), std::string("_con.txt"));
  QCOMPARE(windowsSafeName("Lpt1"), std::string("_Lpt1"));
  QCOMPARE(windowsSafeName("console.txt"), std::string("console.txt"));
  QCOMPARE(windowsSafeName("..."), std::string("_"));
  QCOMPARE(windowsSafeName("ş ü.png"), std::string("ş ü.png"));
}

void FileTransferTests::copiesFilesAndFolders()
{
  QTemporaryDir source;
  QTemporaryDir staging;
  std::string big(200 * 1024 + 17, '\0');
  for (size_t i = 0; i < big.size(); ++i) {
    big[i] = static_cast<char>(i * 31 + 7);
  }
  const auto file = dirPath(source, "photo ş.bin");
  const auto folder = dirPath(source, "Folder");
  writeFile(file, big);
  writeFile(folder / "sub" / "b.txt", "hello");
  writeFile(folder / "empty.txt", "");
  writeFile(folder / ".DS_Store", "junk");
  fs::create_directories(folder / "nothing");

  Link link(dirPath(staging, "in"));
  const auto list = encode({toUtf8(file), toUtf8(folder)});
  link.copy->setOffer(list);
  const auto result = link.fetch(list);

  QVERIFY(result.called);
  QVERIFY2(result.ok, result.error.c_str());
  const auto paths = decode(result.list);
  QCOMPARE(paths.size(), size_t(2));
  const auto localFile = fromUtf8(paths[0]);
  const auto localFolder = fromUtf8(paths[1]);
  QCOMPARE(toUtf8(localFile.filename()), std::string("photo ş.bin"));
  QCOMPARE(readFile(localFile), big);
  QCOMPARE(readFile(localFolder / "sub" / "b.txt"), std::string("hello"));
  QVERIFY(fs::exists(localFolder / "empty.txt"));
  QVERIFY(fs::is_directory(localFolder / "nothing"));
  QVERIFY(!fs::exists(localFolder / ".DS_Store"));
  QVERIFY(!link.copy->isServing());
  QVERIFY(!link.paste->isFetching());
}

void FileTransferTests::sameNamesGetNumbered()
{
  QTemporaryDir source;
  QTemporaryDir staging;
  writeFile(dirPath(source, "a") / "x.txt", "one");
  writeFile(dirPath(source, "b") / "x.txt", "two");

  Link link(dirPath(staging, "in"));
  const auto list = encode({toUtf8(dirPath(source, "a") / "x.txt"), toUtf8(dirPath(source, "b") / "x.txt")});
  link.copy->setOffer(list);
  const auto result = link.fetch(list);

  QVERIFY2(result.ok, result.error.c_str());
  const auto paths = decode(result.list);
  QCOMPARE(paths.size(), size_t(2));
  QCOMPARE(toUtf8(fromUtf8(paths[1]).filename()), std::string("x (2).txt"));
  QCOMPARE(readFile(fromUtf8(paths[1])), std::string("two"));
}

void FileTransferTests::refusesListNotOffered()
{
  QTemporaryDir source;
  QTemporaryDir staging;
  writeFile(dirPath(source, "secret.txt"), "no");
  writeFile(dirPath(source, "offered.txt"), "yes");

  Link link(dirPath(staging, "in"));
  link.copy->setOffer(toUtf8(dirPath(source, "offered.txt")));
  const auto result = link.fetch(toUtf8(dirPath(source, "secret.txt")));

  QVERIFY(result.called);
  QVERIFY(!result.ok);
  QVERIFY(isEmptyDir(dirPath(staging, "in")));
}

void FileTransferTests::refusesOverLimitAndStopsSender()
{
  QTemporaryDir source;
  QTemporaryDir staging;
  writeFile(dirPath(source, "big.bin"), std::string(1000, 'x'));

  Link link(dirPath(staging, "in"), 100);
  const auto list = toUtf8(dirPath(source, "big.bin"));
  link.copy->setOffer(list);
  const auto result = link.fetch(list);

  QVERIFY(result.called);
  QVERIFY(!result.ok);
  QVERIFY(result.error.find("limit") != std::string::npos);
  QVERIFY(!link.copy->isServing());
  QVERIFY(isEmptyDir(dirPath(staging, "in")));
}

void FileTransferTests::refusesUnsafePathFromPeer()
{
  QTemporaryDir staging;
  Link link(dirPath(staging, "in"));
  Result result;
  link.paste->fetch("/x", [&result](bool ok, const std::string &, const std::string &error) {
    result = {true, ok, {}, error};
  });
  link.copyEnd.input.clear();

  std::string path = "../escaped.txt";
  ProtocolUtil::writef(&link.copyEnd, kMsgDFileStart, 1u, 1u, 0u, 5u);
  ProtocolUtil::writef(&link.copyEnd, kMsgDFileEntry, 1u, 0u, 0u, 0u, 5u, &path);
  link.pump();

  QVERIFY(result.called);
  QVERIFY(!result.ok);
  QVERIFY(!fs::exists(dirPath(staging, "escaped.txt")));
}

void FileTransferTests::newFetchReplacesOldSilently()
{
  QTemporaryDir source;
  QTemporaryDir staging;
  writeFile(dirPath(source, "a.txt"), "a");
  const auto list = toUtf8(dirPath(source, "a.txt"));

  Link link(dirPath(staging, "in"));
  link.copy->setOffer(list);
  int oldCalls = 0;
  link.paste->fetch(list, [&oldCalls](bool, const std::string &, const std::string &) { ++oldCalls; });
  const auto result = link.fetch(list);

  QCOMPARE(oldCalls, 0);
  QVERIFY2(result.ok, result.error.c_str());
  QCOMPARE(readFile(fromUtf8(result.list)), std::string("a"));
}

QTEST_MAIN(FileTransferTests)
