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
#include <QNetworkCookie>

#include "remoteclient.h"

class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

class RemoteConnectDialog final : public QDialog
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(RemoteConnectDialog)

public:
    explicit RemoteConnectDialog(QWidget *parent = nullptr);

    RemoteServer server() const;
    bool ignoreTlsErrors() const;
    bool useLocalMode() const;
    QList<QNetworkCookie> wafCookies() const;
    QString wafUserAgent() const;
    void setServer(const RemoteServer &server);
    void setIgnoreTls(bool ignore);

private:
    void reloadServers();
    void selectServerFromInput();
    void connectClicked();
    void removeSelectedServer();
    void acceptServer();

    QListWidget *m_serverList = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QLineEdit *m_urlEdit = nullptr;
    QLineEdit *m_userEdit = nullptr;
    QLineEdit *m_passEdit = nullptr;
    QCheckBox *m_httpsCheck = nullptr;
    QCheckBox *m_ignoreTlsCheck = nullptr;
    QLabel *m_statusLabel = nullptr;
    QPushButton *m_connectButton = nullptr;
    RemotePreflight *m_preflight = nullptr;
    RemoteServer m_server;
    bool m_ignoreTls = false;
    bool m_useLocalMode = false;
    QList<QNetworkCookie> m_wafCookies;
    QString m_wafUserAgent;
};
