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

#include <QList>
#include <QNetworkCookie>
#include <QString>
#include <QUrl>

// Persisted choice between the local session and a remote server. Read by
// BitTorrent::Session::initInstance() before any session exists, so it must not
// depend on the rest of the remote-client code.
namespace RemoteModeConfig
{
    struct Config
    {
        bool remote = false;
        QUrl url;
        QString username;
        QString password;
        bool ignoreTls = false;
        // Cookies captured by the embedded browser after a WAF/proxy login, and its
        // User-Agent (WAF sessions are often bound to it).
        QList<QNetworkCookie> cookies;
        QString userAgent;
    };

    Config load();
    // Startup connection timeout in milliseconds (default 10s, clamped 1s..120s).
    int connectTimeoutMs();
    void saveLocal();
    void saveRemote(const QUrl &url, const QString &username, const QString &password, bool ignoreTls
        , const QList<QNetworkCookie> &cookies = {}, const QString &userAgent = {});

    QByteArray encodeCookies(const QList<QNetworkCookie> &cookies);
    QList<QNetworkCookie> decodeCookies(const QByteArray &data);
}
