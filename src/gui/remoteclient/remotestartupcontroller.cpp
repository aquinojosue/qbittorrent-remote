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

#include "remotestartupcontroller.h"

#include <QCoreApplication>
#include <QTimer>

#include "base/bittorrent/session.h"
#include "remotemodelauncher.h"

using namespace Qt::Literals::StringLiterals;

RemoteStartupController::RemoteStartupController(QObject *parent)
    : QObject(parent)
    , m_timer {new QTimer(this)}
{
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &RemoteStartupController::onTimeout);
}

void RemoteStartupController::start(const int timeoutMs)
{
    const BitTorrent::Session *session = BitTorrent::Session::instance();
    if (!session || session->isRestored())
        return;

    connect(session, &BitTorrent::Session::restored, m_timer, &QTimer::stop);
    m_timer->start(timeoutMs);
}

void RemoteStartupController::stop()
{
    m_timer->stop();
}

void RemoteStartupController::onTimeout()
{
    if (m_handled)
        return;

    const BitTorrent::Session *session = BitTorrent::Session::instance();
    if (session && session->isRestored())
        return;

    m_handled = true;
    emit timedOut();

    const RemoteModeLauncher::DialogResult result = RemoteModeLauncher::prompt(nullptr);
    switch (result.mode)
    {
    case RemoteModeLauncher::DialogResult::Mode::Remote:
        RemoteModeLauncher::launchRemote(result.server, result.ignoreTls);
        break;
    case RemoteModeLauncher::DialogResult::Mode::Local:
        RemoteModeLauncher::launchLocal();
        break;
    case RemoteModeLauncher::DialogResult::Mode::Cancel:
        QCoreApplication::quit();
        break;
    }
}
