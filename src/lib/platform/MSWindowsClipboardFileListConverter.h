/*
 * Custom Deskflow -- file copy and paste between computers
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "platform/MSWindowsClipboard.h"

//! Converts copied files: CF_HDROP to and from the FileList format
class MSWindowsClipboardFileListConverter : public IMSWindowsClipboardConverter
{
public:
  MSWindowsClipboardFileListConverter() = default;
  ~MSWindowsClipboardFileListConverter() override = default;

  IClipboard::Format getFormat() const override;
  UINT getWin32Format() const override;
  HANDLE fromIClipboard(const std::string &) const override;
  std::string toIClipboard(HANDLE) const override;
};
