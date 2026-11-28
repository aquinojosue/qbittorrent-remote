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
#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>

class QNetworkAccessManager;

// A persisted remote qBittorrent instance. The embedded browser talks to the
// server's own WebUI; credentials can be supplied in the connect dialog to sign in
// automatically, and WAF/proxy portals are still handled by the browser itself.
struct RemoteServer
{
    QString name;
    QUrl url;
    // WebUI credentials. The username is persisted; the password is kept in memory
    // only and used to sign in the embedded browser.
    QString username;
    QString password;

    bool isValid() const;
    QString displayName() const;
    bool hasCredentials() const;
    // Stable directory name for the per-server WebEngine profile (cookies/cache).
    QString profileId() const;

    QByteArray toJson() const;
    static RemoteServer fromJson(const QByteArray &json);

    // Accept "host[:port][/path]" or a full "scheme://host:port/path" URL.
    // Bare input uses the given scheme. Returns an invalid QUrl on garbage.
    static QUrl parseUrl(const QString &input, bool https);
    static QUrl apiEndpoint(const QUrl &base, const QString &path);
};

namespace RemoteServerStore
{
    QList<RemoteServer> load();
    void save(const QList<RemoteServer> &servers);
    void addOrUpdate(const RemoteServer &server);
    void remove(const QUrl &url);
}

// Connectivity "pre-screen" that mirrors qbitui's NetGuard: tell the user up front
// whether the server is reachable, behind a login/VPN portal, or simply unreachable.
class RemotePreflight final : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(RemotePreflight)

public:
    enum class Result
    {
        Reachable,
        AuthenticationRequired,
        LoginPortal,
        InvalidCredentials,
        Unreachable
    };
    Q_ENUM(Result)

    explicit RemotePreflight(QObject *parent = nullptr);

    void probe(const QUrl &baseUrl, const QString &username = {}, const QString &password = {},
        bool ignoreTlsErrors = false);

signals:
    void finished(RemotePreflight::Result result, const QString &summary);

private:
    void attemptLogin(const QUrl &baseUrl, const QString &username, const QString &password);

    QNetworkAccessManager *m_net = nullptr;
    bool m_ignoreTlsErrors = false;
};
