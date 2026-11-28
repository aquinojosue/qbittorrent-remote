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

#include "remotemodeconfig.h"

#include <algorithm>

#include <QJsonArray>
#include <QJsonDocument>

#include "settingvalue.h"

using namespace Qt::Literals::StringLiterals;

namespace
{
    const QString MODE_KEY = u"RemoteClient/Mode"_s;
    const QString URL_KEY = u"RemoteClient/Url"_s;
    const QString USERNAME_KEY = u"RemoteClient/Username"_s;
    const QString PASSWORD_KEY = u"RemoteClient/Password"_s;
    const QString IGNORE_TLS_KEY = u"RemoteClient/IgnoreTls"_s;
    const QString COOKIES_KEY = u"RemoteClient/Cookies"_s;
    const QString USER_AGENT_KEY = u"RemoteClient/UserAgent"_s;
}

RemoteModeConfig::Config RemoteModeConfig::load()
{
    Config config;
    config.remote = (SettingValue<QString>(MODE_KEY).get() == u"remote"_s);
    config.url = QUrl(SettingValue<QString>(URL_KEY).get());
    config.username = SettingValue<QString>(USERNAME_KEY).get();
    config.password = SettingValue<QString>(PASSWORD_KEY).get();
    config.ignoreTls = SettingValue<bool>(IGNORE_TLS_KEY).get();
    config.cookies = decodeCookies(SettingValue<QByteArray>(COOKIES_KEY).get());
    config.userAgent = SettingValue<QString>(USER_AGENT_KEY).get();
    return config;
}

int RemoteModeConfig::connectTimeoutMs()
{
    constexpr int DEFAULT_TIMEOUT_MS = 10000;
    const int timeout = SettingValue<int>(u"RemoteClient/TimeoutMs"_s).get(DEFAULT_TIMEOUT_MS);
    return std::clamp(timeout, 1000, 120000);
}

void RemoteModeConfig::saveLocal()
{
    SettingValue<QString> mode {MODE_KEY};
    mode = u"local"_s;
}

QByteArray RemoteModeConfig::encodeCookies(const QList<QNetworkCookie> &cookies)
{
    QByteArray raw;
    for (const QNetworkCookie &cookie : cookies)
    {
        if (!raw.isEmpty())
            raw.append('\n');
        raw.append(cookie.toRawForm(QNetworkCookie::Full));
    }
    return raw.toBase64();
}

QList<QNetworkCookie> RemoteModeConfig::decodeCookies(const QByteArray &data)
{
    if (data.isEmpty())
        return {};
    return QNetworkCookie::parseCookies(QByteArray::fromBase64(data));
}

void RemoteModeConfig::saveRemote(const QUrl &url, const QString &username, const QString &password, const bool ignoreTls
    , const QList<QNetworkCookie> &cookies, const QString &userAgent)
{
    SettingValue<QString> mode {MODE_KEY};
    mode = u"remote"_s;
    SettingValue<QString> storedUrl {URL_KEY};
    storedUrl = url.toString();
    SettingValue<QString> storedUsername {USERNAME_KEY};
    storedUsername = username;
    SettingValue<QString> storedPassword {PASSWORD_KEY};
    storedPassword = password;
    SettingValue<bool> storedIgnoreTls {IGNORE_TLS_KEY};
    storedIgnoreTls = ignoreTls;
    SettingValue<QByteArray> storedCookies {COOKIES_KEY};
    storedCookies = encodeCookies(cookies);
    SettingValue<QString> storedUserAgent {USER_AGENT_KEY};
    storedUserAgent = userAgent;
}
