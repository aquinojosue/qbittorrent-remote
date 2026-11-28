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

#include "remoteclient.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSslError>
#include <QTimer>
#include <QUrlQuery>

#include "base/settingvalue.h"

using namespace Qt::Literals::StringLiterals;

namespace
{
    const QString SETTINGS_KEY = u"RemoteClient/Servers"_s;
    constexpr int PREFLIGHT_TIMEOUT = 8000; // ms

    bool isHtmlResponse(const QByteArray &body, const QByteArray &contentType)
    {
        const QByteArray head = body.left(1024).trimmed().toLower();
        return contentType.toLower().startsWith("text/html")
            || head.startsWith("<!doctype")
            || head.contains("<html");
    }
}

bool RemoteServer::isValid() const
{
    return url.isValid() && !url.host().isEmpty();
}

QString RemoteServer::displayName() const
{
    return name.isEmpty() ? url.host() : name;
}

bool RemoteServer::hasCredentials() const
{
    return !username.isEmpty() && !password.isEmpty();
}

QString RemoteServer::profileId() const
{
    // A stable, filesystem-safe identifier derived from the normalized URL.
    return QString::fromLatin1(QCryptographicHash::hash(url.toEncoded(), QCryptographicHash::Sha1).toHex());
}

QByteArray RemoteServer::toJson() const
{
    QJsonObject obj;
    obj[u"name"_s] = name;
    obj[u"url"_s] = url.toString();
    obj[u"username"_s] = username;
    // The password is intentionally not serialized; it is only kept in memory.
    return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

RemoteServer RemoteServer::fromJson(const QByteArray &json)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return {};

    const QJsonObject obj = doc.object();
    RemoteServer server;
    server.name = obj[u"name"_s].toString();
    server.url = QUrl(obj[u"url"_s].toString());
    server.username = obj[u"username"_s].toString();
    return server;
}

QUrl RemoteServer::parseUrl(const QString &input, const bool https)
{
    QString text = input.trimmed();
    if (text.isEmpty())
        return {};

    // An explicit scheme wins over the checkbox.
    if (!text.contains(u"://"_s))
        text.prepend(https ? u"https://"_s : u"http://"_s);

    QUrl url(text);
    const QString scheme = url.scheme().toLower();
    if (!url.isValid() || url.host().isEmpty()
        || (scheme != u"http"_s && scheme != u"https"_s))
        return {};

    // Keep only what identifies the server base: drop credentials, query and fragment.
    url.setQuery(QString());
    url.setFragment(QString());
    url.setUserInfo(QString());

    QString path = url.path();
    while (path.endsWith(u'/'))
        path.chop(1);
    if (path == u"/"_s)
        path.clear();
    url.setPath(path);
    return url;
}

QUrl RemoteServer::apiEndpoint(const QUrl &base, const QString &path)
{
    QUrl url = base;
    url.setPath(base.path() + path);
    return url;
}

QList<RemoteServer> RemoteServerStore::load()
{
    const QString raw = SettingValue<QString>(SETTINGS_KEY).get();
    if (raw.isEmpty())
        return {};

    const QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8());
    if (!doc.isArray())
        return {};

    QList<RemoteServer> servers;
    for (const QJsonValue &value : doc.array())
    {
        const RemoteServer server = RemoteServer::fromJson(QJsonDocument(value.toObject()).toJson());
        if (server.isValid())
            servers.append(server);
    }
    return servers;
}

void RemoteServerStore::save(const QList<RemoteServer> &servers)
{
    QJsonArray array;
    for (const RemoteServer &server : servers)
        array.append(QJsonDocument::fromJson(server.toJson()).object());

    SettingValue<QString> storage {SETTINGS_KEY};
    storage = QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact));
}

void RemoteServerStore::addOrUpdate(const RemoteServer &server)
{
    if (!server.isValid())
        return;

    QList<RemoteServer> servers = load();
    for (RemoteServer &entry : servers)
    {
        if (entry.url == server.url)
        {
            entry = server;
            save(servers);
            return;
        }
    }

    servers.append(server);
    save(servers);
}

void RemoteServerStore::remove(const QUrl &url)
{
    QList<RemoteServer> servers = load();
    servers.removeIf([&url](const RemoteServer &server) { return server.url == url; });
    save(servers);
}

RemotePreflight::RemotePreflight(QObject *parent)
    : QObject(parent)
    , m_net {new QNetworkAccessManager(this)}
{
    // Only bypass certificate validation when the user explicitly opted in, so a
    // self-signed server is reported as a TLS problem the user can then acknowledge.
    connect(m_net, &QNetworkAccessManager::sslErrors, this, [this](QNetworkReply *reply, const QList<QSslError> &)
    {
        if (m_ignoreTlsErrors)
            reply->ignoreSslErrors();
    });
}

void RemotePreflight::probe(const QUrl &baseUrl, const QString &username, const QString &password,
    const bool ignoreTlsErrors)
{
    m_ignoreTlsErrors = ignoreTlsErrors;

    QNetworkRequest request(RemoteServer::apiEndpoint(baseUrl, u"/api/v2/app/version"_s));
    // The WebUI rejects cross-origin API calls; mimic a same-origin request.
    QUrl referer = baseUrl;
    referer.setPath(baseUrl.path() + u"/"_s);
    request.setRawHeader("Referer", referer.toEncoded());
    request.setHeader(QNetworkRequest::UserAgentHeader, u"qBittorrent-remote-client"_s);
    // An empty username with a password is treated as a WebUI API key.
    if (username.isEmpty() && !password.isEmpty())
        request.setRawHeader("Authorization", "Bearer " + password.toUtf8());
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    QNetworkReply *reply = m_net->get(request);

    auto *timeout = new QTimer(reply);
    timeout->setSingleShot(true);
    connect(timeout, &QTimer::timeout, reply, &QNetworkReply::abort);
    timeout->start(PREFLIGHT_TIMEOUT);

    connect(reply, &QNetworkReply::finished, this, [this, reply, baseUrl, username, password]
    {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        const QByteArray contentType = reply->header(QNetworkRequest::ContentTypeHeader).toByteArray();
        const QNetworkReply::NetworkError networkError = reply->error();
        const QString errorString = reply->errorString();
        reply->deleteLater();

        // Transport-level failure (no HTTP response at all).
        if ((networkError != QNetworkReply::NoError) && (status == 0))
        {
            QString message;
            switch (networkError)
            {
            case QNetworkReply::HostNotFoundError:
                message = tr("Could not resolve this host. Check the address, or if the server is on a "
                             "private network, make sure your VPN (NetBird, Tailscale, WireGuard, ...) is connected.");
                break;
            case QNetworkReply::ConnectionRefusedError:
                message = tr("The connection was refused. Is qBittorrent running and its WebUI enabled on this host and port?");
                break;
            case QNetworkReply::TimeoutError:
            case QNetworkReply::OperationCanceledError:
                message = tr("The connection timed out. A VPN (NetBird, Tailscale, ...) may not be connected, "
                             "or a firewall is blocking the port.");
                break;
            case QNetworkReply::SslHandshakeFailedError:
                message = tr("The TLS handshake failed: %1. Self-signed certificates are common on home servers; "
                             "enable \"Ignore TLS certificate errors\" if you trust this server.").arg(errorString);
                break;
            default:
                message = tr("Could not reach the server: %1").arg(errorString);
                break;
            }
            emit finished(Result::Unreachable, message);
            return;
        }

        // A WAF/login portal (NetBird, Cloudflare Access, reverse-proxy auth) answers
        // with its own HTML page instead of the API.
        if (isHtmlResponse(body, contentType))
        {
            emit finished(Result::LoginPortal,
                tr("The server is behind a login or proxy portal (NetBird/Cloudflare/reverse proxy). "
                   "The embedded browser will open so you can complete that sign-in."));
            return;
        }

        const QByteArray version = body.trimmed();
        if ((status == 200) && (version.startsWith('v') || version.startsWith("qBittorrent")))
        {
            emit finished(Result::Reachable, tr("Connected to qBittorrent WebUI API (%1).").arg(QString::fromUtf8(version)));
            return;
        }

        // A plain 401/403 is qBittorrent's own WebUI authentication, not a WAF portal.
        if ((status == 401) || (status == 403))
        {
            if (username.isEmpty() && !password.isEmpty())
            {
                emit finished(Result::InvalidCredentials, tr("The API key was rejected by the server."));
                return;
            }
            if (username.isEmpty() || password.isEmpty())
            {
                emit finished(Result::AuthenticationRequired,
                    tr("This server requires a username and password. Enter them above to sign in automatically, "
                       "or sign in in the embedded browser."));
                return;
            }

            attemptLogin(baseUrl, username, password);
            return;
        }

        if (status >= 500)
        {
            emit finished(Result::Unreachable, tr("The server returned an error (HTTP %1). Try again shortly.").arg(status));
            return;
        }

        emit finished(Result::Unreachable,
            tr("Unexpected response from the server (HTTP %1). Make sure the address points to a qBittorrent WebUI.").arg(status));
    });
}

void RemotePreflight::attemptLogin(const QUrl &baseUrl, const QString &username, const QString &password)
{
    QNetworkRequest request(RemoteServer::apiEndpoint(baseUrl, u"/api/v2/auth/login"_s));
    QUrl referer = baseUrl;
    referer.setPath(baseUrl.path() + u"/"_s);
    request.setRawHeader("Referer", referer.toEncoded());
    const QString port = (baseUrl.port() > 0) ? u":%1"_s.arg(baseUrl.port()) : QString();
    request.setRawHeader("Origin", (baseUrl.scheme() + u"://"_s + baseUrl.host() + port).toUtf8());
    request.setHeader(QNetworkRequest::UserAgentHeader, u"qBittorrent-remote-client"_s);
    request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/x-www-form-urlencoded"_s);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    QUrlQuery form;
    form.addQueryItem(u"username"_s, username);
    form.addQueryItem(u"password"_s, password);
    QNetworkReply *reply = m_net->post(request, form.toString(QUrl::FullyEncoded).toUtf8());

    auto *timeout = new QTimer(reply);
    timeout->setSingleShot(true);
    connect(timeout, &QTimer::timeout, reply, &QNetworkReply::abort);
    timeout->start(PREFLIGHT_TIMEOUT);

    connect(reply, &QNetworkReply::finished, this, [this, reply]
    {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        const QByteArray contentType = reply->header(QNetworkRequest::ContentTypeHeader).toByteArray();
        const QNetworkReply::NetworkError networkError = reply->error();
        const QString errorString = reply->errorString();
        reply->deleteLater();

        if ((networkError != QNetworkReply::NoError) && (status == 0))
        {
            emit finished(Result::Unreachable, tr("Could not reach the server: %1").arg(errorString));
            return;
        }

        if (isHtmlResponse(body, contentType))
        {
            emit finished(Result::LoginPortal,
                tr("The sign-in was intercepted by a proxy portal (NetBird/Cloudflare/reverse proxy). "
                   "The embedded browser will open so you can complete that sign-in."));
            return;
        }

        // Modern qBittorrent answers 204 with the session cookie; older builds answer 200 "Ok.".
        const bool authenticated = (status == 204)
            || ((status == 200) && (body.trimmed().toLower() == QByteArrayLiteral("ok.")));
        if (authenticated)
        {
            emit finished(Result::Reachable, tr("Signed in to the qBittorrent WebUI API."));
            return;
        }

        emit finished(Result::InvalidCredentials,
            tr("Authentication failed. Check the username and password for this server."));
    });
}
