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

#include <QObject>
#include <QPointer>
#include <QNetworkCookie>
#include <QList>

class QWidget;
struct RemoteServer;

// Opens the remote-server dialog and, on success, restarts qBittorrent in remote
// mode (QBT_REMOTE_* environment). The native GUI then operates the remote instance
// through the WebUI API instead of a local libtorrent session.
class RemoteClientManager final : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(RemoteClientManager)

public:
    explicit RemoteClientManager(QWidget *dialogParent, QObject *parent = nullptr);

public slots:
    void showConnectDialog();
    void restartInLocalMode();

private:
    void restartInRemoteMode(const RemoteServer &server, bool ignoreTlsErrors
        , const QList<QNetworkCookie> &cookies, const QString &userAgent);

    QPointer<QWidget> m_dialogParent;
};
