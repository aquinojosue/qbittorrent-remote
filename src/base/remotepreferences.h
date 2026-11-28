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

#include <QJsonObject>
#include <QObject>
#include <QVariant>

class QTimer;

// Read/write access to the remote server's application preferences (the WebUI
// `/api/v2/app/preferences` dictionary). Used by Options tabs whose settings are
// not part of BitTorrent::Session (mail, autorun, scheduler, DynDNS, proxy).
class RemotePreferences final : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(RemotePreferences)

public:
    static RemotePreferences *instance();

    QVariant get(const QString &key, const QVariant &defaultValue = {}) const;
    bool getBool(const QString &key, bool defaultValue = false) const;
    int getInt(const QString &key, int defaultValue = 0) const;
    QString getString(const QString &key, const QString &defaultValue = {}) const;

    void set(const QString &key, const QVariant &value);

private:
    RemotePreferences();

    void flush();

    QJsonObject m_prefs;
    QTimer *m_timer = nullptr;
};
