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

#include <QMainWindow>

#include "remoteclient.h"

class QCloseEvent;
class QLabel;
class QLineEdit;
class QWebEngineProfile;
class QWebEngineView;

// A desktop window that embeds the remote server's own WebUI. This gives full
// feature parity with the server's WebUI (and qbitui's feature set) without
// reimplementing the API, and handles WAF/NetBird/VPN login portals natively
// because it is a real browser.
class RemoteClientWindow final : public QMainWindow
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(RemoteClientWindow)

public:
    explicit RemoteClientWindow(const RemoteServer &server, bool ignoreTlsErrors, QWidget *parent = nullptr);
    ~RemoteClientWindow() override;

    const RemoteServer &server() const;

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void createToolBar();
    void navigate(const QUrl &url);
    void runAutoLogin();
    void updateAddressBar(const QUrl &url);
    void updateWindowTitle(const QString &pageTitle);
    void openExternal();

    RemoteServer m_server;
    bool m_ignoreTlsErrors = false;
    bool m_autoLoginAttempted = false;
    QWebEngineProfile *m_profile = nullptr;
    QWebEngineView *m_view = nullptr;
    QLineEdit *m_addressBar = nullptr;
    QLabel *m_statusLabel = nullptr;
};
