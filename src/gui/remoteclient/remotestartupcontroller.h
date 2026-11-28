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

class QTimer;

// On startup in remote mode, waits for the session to restore (log in + first
// sync). If that does not happen within the timeout, the server selection dialog
// is shown so the user can pick another remote server or return to local mode.
class RemoteStartupController final : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(RemoteStartupController)

public:
    explicit RemoteStartupController(QObject *parent = nullptr);

    void start(int timeoutMs = 10000);
    void stop();

signals:
    void timedOut();

private:
    void onTimeout();

    QTimer *m_timer = nullptr;
    bool m_handled = false;
};
