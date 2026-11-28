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

#include "remotepreferences.h"

#include <QJsonDocument>
#include <QTimer>
#include <QUrlQuery>

#include "base/search/remotesearchclient.h"

using namespace Qt::Literals::StringLiterals;

RemotePreferences *RemotePreferences::instance()
{
    static RemotePreferences prefs;
    return &prefs;
}

RemotePreferences::RemotePreferences()
    : m_timer {new QTimer(this)}
{
    m_timer->setSingleShot(true);
    m_timer->setInterval(300);
    connect(m_timer, &QTimer::timeout, this, &RemotePreferences::flush);

    const QJsonDocument doc = RemoteSearchClient::instance()->get(u"/api/v2/app/preferences"_s);
    if (doc.isObject())
        m_prefs = doc.object();
}

QVariant RemotePreferences::get(const QString &key, const QVariant &defaultValue) const
{
    const QJsonValue value = m_prefs.value(key);
    return value.isUndefined() ? defaultValue : value.toVariant();
}

bool RemotePreferences::getBool(const QString &key, const bool defaultValue) const
{
    return m_prefs.value(key).toBool(defaultValue);
}

int RemotePreferences::getInt(const QString &key, const int defaultValue) const
{
    return m_prefs.value(key).toInt(defaultValue);
}

QString RemotePreferences::getString(const QString &key, const QString &defaultValue) const
{
    const QJsonValue value = m_prefs.value(key);
    return value.isString() ? value.toString() : defaultValue;
}

void RemotePreferences::set(const QString &key, const QVariant &value)
{
    m_prefs.insert(key, QJsonValue::fromVariant(value));
    if (!m_timer->isActive())
        m_timer->start();
}

void RemotePreferences::flush()
{
    QUrlQuery form;
    form.addQueryItem(u"json"_s, QString::fromUtf8(QJsonDocument(m_prefs).toJson(QJsonDocument::Compact)));
    RemoteSearchClient::instance()->post(u"/api/v2/app/setPreferences"_s, form);
}
