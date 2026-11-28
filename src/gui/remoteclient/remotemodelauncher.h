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

#include "remoteclient.h"

class QWidget;

namespace RemoteModeLauncher
{
    struct DialogResult
    {
        enum class Mode
        {
            Cancel,
            Local,
            Remote
        };

        Mode mode = Mode::Cancel;
        RemoteServer server;
        bool ignoreTls = false;
        QList<QNetworkCookie> cookies;
        QString userAgent;
    };

    // Persists the chosen mode, sets the remote environment accordingly and
    // restarts the application. These functions do not return normally.
    void launchRemote(const RemoteServer &server, bool ignoreTls
        , const QList<QNetworkCookie> &cookies = {}, const QString &userAgent = {});
    void launchLocal();

    // Shows the server selection dialog (prefilled with the saved choice) with a
    // "Use Local Mode" option. Used when a persisted remote server is unreachable.
    DialogResult prompt(QWidget *parent = nullptr);

    void restartApplication();
}
