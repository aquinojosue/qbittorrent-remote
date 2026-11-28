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

#include <functional>

#include <QJsonDocument>
#include <QNetworkCookie>
#include <QObject>
#include <QUrl>
#include <QUrlQuery>

class QNetworkAccessManager;
class QNetworkReply;
class QNetworkRequest;

namespace BitTorrent
{
    // Minimal client for the qBittorrent WebUI JSON API (/api/v2). Handles the SID
    // cookie, the mandatory same-origin Referer/Origin headers, redirects and TLS
    // opt-in. Requests are callback based so they never block the GUI thread.
    class RemoteApiClient final : public QObject
    {
        Q_OBJECT
        Q_DISABLE_COPY_MOVE(RemoteApiClient)

    public:
        using JsonCallback = std::function<void(bool ok, const QJsonDocument &data, const QString &error)>;
        using VoidCallback = std::function<void(bool ok, const QString &error)>;

        explicit RemoteApiClient(QObject *parent = nullptr);

        void configure(const QUrl &baseUrl, const QString &username, const QString &password, bool ignoreTlsErrors);
        QUrl baseUrl() const;
        void setCookies(const QList<QNetworkCookie> &cookies);
        void setUserAgent(const QString &userAgent);
        static QString loginPortalError();
        static QString authRequiredError();

        void login(const VoidCallback &callback);
        void get(const QString &path, const QUrlQuery &query, const JsonCallback &callback);
        void post(const QString &path, const QUrlQuery &form, const VoidCallback &callback);
        void postFile(const QString &path, const QUrlQuery &fields, const QString &fileName,
            const QByteArray &content, const VoidCallback &callback);

    private:
        void loginWithCredentials(const VoidCallback &callback);
        QNetworkRequest buildRequest(const QString &path, const QUrlQuery &query) const;
        QUrl endpointUrl(const QString &path) const;
        void handleJson(QNetworkReply *reply, const JsonCallback &callback);
        void handleVoid(QNetworkReply *reply, const VoidCallback &callback);
        static bool isHtml(const QByteArray &body, const QByteArray &contentType);

        QNetworkAccessManager *m_net = nullptr;
        QUrl m_base;
        QString m_user;
        QString m_pass;
        QString m_apiKey;
        bool m_ignoreTlsErrors = false;
        bool m_hasCookies = false;
        QString m_userAgent;
    };
}
