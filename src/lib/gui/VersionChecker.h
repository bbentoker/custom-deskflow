/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;

class VersionChecker : public QObject
{
  Q_OBJECT
public:
  explicit VersionChecker(QObject *parent = nullptr);
  void checkLatest() const;

  /**
   * \brief Reads the release label from a GitHub "latest release" JSON reply
   * \return The value of "tag_name", or an empty string if there is none
   */
  static QString releaseLabelFromReply(const QByteArray &reply);

  /**
   * \brief Compares two release labels of the form v?MAJOR.MINOR.PATCH-custom.N
   * \return True only if both labels are valid and latest is greater than current
   */
  static bool isNewerRelease(const QString &current, const QString &latest);

public Q_SLOTS:
  void replyFinished(QNetworkReply *reply);
Q_SIGNALS:
  void updateFound(const QString &version);

private:
  QNetworkAccessManager *m_network = nullptr;
};
