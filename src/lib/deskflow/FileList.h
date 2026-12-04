/*
 * Custom Deskflow -- file copy and paste between computers
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <chrono>
#include <filesystem>
#include <string>
#include <vector>

class Clipboard;
class IClipboard;

//! Helpers for the FileList clipboard format
/*!
A FileList clipboard holds absolute paths, UTF-8, one per line (LF). The paths
belong to the computer that copied them: the computer that pastes fetches the
files into its staging folder and puts its own paths on its clipboard.
*/
namespace deskflow::filelist {

std::vector<std::string> decode(const std::string &text);
std::string encode(const std::vector<std::string> &paths);

std::filesystem::path fromUtf8(const std::string &text);
std::string toUtf8(const std::filesystem::path &path);

//! A relative path from a peer, '/' separated: no empty, "." or ".." parts, not absolute, no ':' or '\'
bool isSafeRelativePath(const std::string &path);

//! A file name Windows can store: reserved characters become '_', no trailing dot or space, no device names
std::string windowsSafeName(const std::string &name);

//! Where received files are kept until pasted, per user (macOS) or per machine (Windows service)
std::filesystem::path stagingRoot();

//! Deletes transfer folders in \p root last changed more than \p age ago
void removeOldTransfers(const std::filesystem::path &root, std::chrono::hours age);

//! A copy of \p src for the pasting side: with \p localList, only that FileList; without, every format but FileList
void rewriteClipboard(Clipboard &dst, const IClipboard &src, const std::string &localList);

} // namespace deskflow::filelist
