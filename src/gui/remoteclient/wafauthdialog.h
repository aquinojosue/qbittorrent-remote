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

#include <QDialog>
#include <QList>
#include <QNetworkCookie>
#include <QUrl>

class QWebEngineProfile;
class QWebEngineView;

// Embedded browser used to complete a WAF/proxy login (NetBird, Cloudflare Access,
// reverse-proxy forms, ...). The resulting cookies and User-Agent are handed to the
// API session so the native UI can talk to the protected server.
class WafAuthDialog final : public QDialog
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(WafAuthDialog)

public:
    explicit WafAuthDialog(const QUrl &serverUrl, bool ignoreTlsErrors, QWidget *parent = nullptr);
    ~WafAuthDialog() override;

    QList<QNetworkCookie> cookies() const;
    QString userAgent() const;

private:
    void addCookie(const QNetworkCookie &cookie);
    void removeCookie(const QNetworkCookie &cookie);

    QUrl m_serverUrl;
    bool m_ignoreTlsErrors = false;
    QWebEngineProfile *m_profile = nullptr;
    QWebEngineView *m_view = nullptr;
    QList<QNetworkCookie> m_cookies;
};
