/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QTest>

class VersionCheckerTests : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void isNewerRelease_data();
  void isNewerRelease();
  void releaseLabelFromReply_data();
  void releaseLabelFromReply();
};
