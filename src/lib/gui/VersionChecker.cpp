/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "VersionChecker.h"

#include "common/Settings.h"
#include "common/VersionInfo.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>

#include <array>
#include <optional>

namespace {
using ReleaseNumbers = std::array<uint, 4>;

std::optional<ReleaseNumbers> parseReleaseLabel(const QString &label)
{
  static const QRegularExpression re(
      QRegularExpression::anchoredPattern(R"(v?(\d+)\.(\d+)\.(\d+)-custom\.(\d+))")
  );
  const auto match = re.match(label);
  if (!match.hasMatch())
    return std::nullopt;

  ReleaseNumbers numbers;
  for (int i = 0; i < static_cast<int>(numbers.size()); ++i) {
    bool ok = false;
    numbers[i] = match.captured(i + 1).toUInt(&ok);
    if (!ok)
      return std::nullopt;
  }
  return numbers;
}
} // namespace

VersionChecker::VersionChecker(QObject *parent) : QObject(parent), m_network{new QNetworkAccessManager(this)}
{
  connect(m_network, &QNetworkAccessManager::finished, this, &VersionChecker::replyFinished, Qt::UniqueConnection);
}

void VersionChecker::checkLatest() const
{
  const QString url = Settings::value(Settings::Gui::UpdateCheckUrl).toString();
  qDebug("checking for updates at: %s", qPrintable(url));
  auto request = QNetworkRequest(url);
  auto userAgent = QString("%1 %2").arg(kAppName, kVersion);
  request.setHeader(QNetworkRequest::UserAgentHeader, userAgent);
  m_network->get(request);
}

void VersionChecker::replyFinished(QNetworkReply *reply)
{
  reply->deleteLater();

  const auto httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
  if (reply->error() != QNetworkReply::NoError) {
    qWarning("version check server error: %s", qPrintable(reply->errorString()));
    qWarning("version check server response: %s", qPrintable(QString(reply->readAll())));
    qWarning("error checking for updates, http status: %d", httpStatus);
    return;
  }

  qDebug("version check server success, http status: %d", httpStatus);

  const auto response = reply->readAll();
  qDebug("version check response: %s", response.constData());

  auto latest = releaseLabelFromReply(response);
  if (isNewerRelease(kReleaseLabel, latest)) {
    qWarning().noquote() //
        << QStringLiteral("current version %1 out of date, update available: %2").arg(kReleaseLabel, latest);
    if (latest.startsWith('v'))
      latest.remove(0, 1);
    Q_EMIT updateFound(latest);
  }
}

QString VersionChecker::releaseLabelFromReply(const QByteArray &reply)
{
  const auto label = QJsonDocument::fromJson(reply).object().value("tag_name").toString();
  if (label.isEmpty())
    qWarning("version check response has no tag_name");
  return label;
}

bool VersionChecker::isNewerRelease(const QString &current, const QString &latest)
{
  const auto currentNumbers = parseReleaseLabel(current);
  const auto latestNumbers = parseReleaseLabel(latest);
  if (!currentNumbers || !latestNumbers) {
    qWarning().noquote() //
        << QStringLiteral("can not compare release labels, current: '%1', latest: '%2'").arg(current, latest);
    return false;
  }
  return *latestNumbers > *currentNumbers;
}
