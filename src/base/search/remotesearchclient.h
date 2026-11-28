/*
 * Bittorrent Client using Qt and libtorrent.
 * Copyright (C) 2026  qBittorrent contributors
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 */

#pragma once

#include <QByteArray>
#include <QJsonDocument>
#include <QString>
#include <QUrl>
#include <QUrlQuery>

class QNetworkAccessManager;
class QNetworkRequest;

// Small blocking client for the remote WebUI search API. Used only while the GUI
// is in remote mode; requests target the configured QBT_REMOTE_* server.
class RemoteSearchClient final
{
public:
    static RemoteSearchClient *instance();

    bool isConfigured() const;
    QJsonDocument get(const QString &path, const QUrlQuery &query = {});
    QJsonDocument postJson(const QString &path, const QUrlQuery &form = {});
    bool post(const QString &path, const QUrlQuery &form = {});
    bool postFile(const QString &path, const QString &fileName, const QByteArray &content);

private:
    RemoteSearchClient();
    bool ensureLoggedIn();
    QUrl endpointUrl(const QString &path) const;
    QNetworkRequest buildRequest(const QString &path, const QUrlQuery &query) const;

    QNetworkAccessManager *m_net = nullptr;
    QUrl m_base;
    QString m_user;
    QString m_pass;
    QString m_apiKey;
    bool m_ignoreTlsErrors = false;
    bool m_loggedIn = false;
};
