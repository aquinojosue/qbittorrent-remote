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

#include "remoteclientmanager.h"

#include <QCoreApplication>
#include <QDialog>
#include <QMessageBox>
#include <QWidget>

#include "remoteclient.h"
#include "remotemodelauncher.h"
#include "remoteconnectdialog.h"

using namespace Qt::Literals::StringLiterals;

RemoteClientManager::RemoteClientManager(QWidget *dialogParent, QObject *parent)
    : QObject(parent)
    , m_dialogParent(dialogParent)
{
}

void RemoteClientManager::showConnectDialog()
{
    auto *dialog = new RemoteConnectDialog(m_dialogParent.data());
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog]
    {
        restartInRemoteMode(dialog->server(), dialog->ignoreTlsErrors()
            , dialog->wafCookies(), dialog->wafUserAgent());
    });
    dialog->open();
}

void RemoteClientManager::restartInRemoteMode(const RemoteServer &server, const bool ignoreTlsErrors
    , const QList<QNetworkCookie> &cookies, const QString &userAgent)
{
    QMessageBox::information(m_dialogParent.data(), tr("Remote mode"),
        tr("qBittorrent will restart and display the remote instance with its native interface."));
    RemoteModeLauncher::launchRemote(server, ignoreTlsErrors, cookies, userAgent);
}

void RemoteClientManager::restartInLocalMode()
{
    QMessageBox::information(m_dialogParent.data(), tr("Local mode"),
        tr("qBittorrent will restart with the local session."));
    RemoteModeLauncher::launchLocal();
}
