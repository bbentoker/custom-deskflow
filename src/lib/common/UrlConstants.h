/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2024 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QString>

// important: this is used for settings paths on some platforms,
// and must not be a url. qt automatically converts this to reverse domain
// notation (rdn), e.g. org.deskflow
const auto kOrgDomain = QStringLiteral("deskflow.org");

const auto kUrlRepo = QStringLiteral("https://github.com/bbentoker/custom-deskflow");
const auto kUrlHelp = QStringLiteral("%1/issues/new/choose").arg(kUrlRepo);
const auto kUrlDownload = QStringLiteral("%1/releases/latest").arg(kUrlRepo);
const auto kUrlWiki = QStringLiteral("%1#readme").arg(kUrlRepo);
const auto kUrlUpdateCheck = QStringLiteral("https://api.github.com/repos/bbentoker/custom-deskflow/releases/latest");

#if defined(Q_OS_LINUX)
const auto kUrlGnomeTrayFix = QStringLiteral("https://extensions.gnome.org/extension/615/appindicator-support/");
#endif
