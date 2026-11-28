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

#include "remotesearchclient.h"

#include <QEventLoop>
#include <QHttpMultiPart>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSslError>
#include <QTimer>

using namespace Qt::Literals::StringLiterals;

namespace
{
    constexpr int REQUEST_TIMEOUT = 8000;

    QNetworkReply *waitForReply(QNetworkReply *reply)
    {
        QEventLoop loop;
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);

        QTimer timeout;
        timeout.setSingleShot(true);
        timeout.setInterval(REQUEST_TIMEOUT);
        QObject::connect(&timeout, &QTimer::timeout, &loop, [reply, &loop]
        {
            reply->abort();
            loop.quit();
        });
        timeout.start();

        loop.exec();
        return reply;
    }
}

RemoteSearchClient *RemoteSearchClient::instance()
{
    static RemoteSearchClient client;
    return &client;
}

RemoteSearchClient::RemoteSearchClient()
    : m_net {new QNetworkAccessManager}
    , m_base {QUrl(qEnvironmentVariable("QBT_REMOTE_URL"))}
    , m_user {qEnvironmentVariable("QBT_REMOTE_USER")}
    , m_pass {qEnvironmentVariable("QBT_REMOTE_PASS")}
    , m_ignoreTlsErrors {qEnvironmentVariableIntValue("QBT_REMOTE_IGNORE_TLS") != 0}
{
    if (m_user.isEmpty() && !m_pass.isEmpty())
        m_apiKey = m_pass;
    QObject::connect(m_net, &QNetworkAccessManager::sslErrors, m_net, [this](QNetworkReply *reply, const QList<QSslError> &)
    {
        if (m_ignoreTlsErrors)
            reply->ignoreSslErrors();
    });
}

bool RemoteSearchClient::isConfigured() const
{
    return m_base.isValid() && !m_base.host().isEmpty();
}

QUrl RemoteSearchClient::endpointUrl(const QString &path) const
{
    QUrl url = m_base;
    url.setPath(m_base.path() + path);
    return url;
}

QNetworkRequest RemoteSearchClient::buildRequest(const QString &path, const QUrlQuery &query) const
{
    QUrl url = endpointUrl(path);
    if (!query.isEmpty())
        url.setQuery(query);

    QNetworkRequest request(url);
    QUrl referer = m_base;
    referer.setPath(m_base.path() + u"/"_s);
    request.setRawHeader("Referer", referer.toEncoded());
    const QString port = (m_base.port() > 0) ? u":%1"_s.arg(m_base.port()) : QString();
    request.setRawHeader("Origin", (m_base.scheme() + u"://"_s + m_base.host() + port).toUtf8());
    request.setHeader(QNetworkRequest::UserAgentHeader, u"qBittorrent-remote-client"_s);
    if (!m_apiKey.isEmpty())
        request.setRawHeader("Authorization", "Bearer " + m_apiKey.toUtf8());
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    return request;
}

bool RemoteSearchClient::ensureLoggedIn()
{
    if (m_loggedIn)
        return true;
    if (!m_apiKey.isEmpty())
    {
        m_loggedIn = true;
        return true;
    }
    if (!isConfigured())
        return false;

    QNetworkRequest request = buildRequest(u"/api/v2/auth/login"_s, {});
    request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/x-www-form-urlencoded"_s);
    QUrlQuery form;
    form.addQueryItem(u"username"_s, m_user);
    form.addQueryItem(u"password"_s, m_pass);

    QNetworkReply *reply = waitForReply(m_net->post(request, form.toString(QUrl::FullyEncoded).toUtf8()));
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    reply->deleteLater();

    m_loggedIn = (status == 204) || ((status == 200) && (body.trimmed().toLower() == QByteArrayLiteral("ok.")));
    return m_loggedIn;
}

QJsonDocument RemoteSearchClient::get(const QString &path, const QUrlQuery &query)
{
    if (!ensureLoggedIn())
        return {};

    QNetworkReply *reply = waitForReply(m_net->get(buildRequest(path, query)));
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    reply->deleteLater();

    if (status != 200)
        return {};
    return QJsonDocument::fromJson(body);
}

QJsonDocument RemoteSearchClient::postJson(const QString &path, const QUrlQuery &form)
{
    if (!ensureLoggedIn())
        return {};

    QNetworkRequest request = buildRequest(path, {});
    request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/x-www-form-urlencoded"_s);
    QNetworkReply *reply = waitForReply(m_net->post(request, form.toString(QUrl::FullyEncoded).toUtf8()));
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    reply->deleteLater();

    if (status != 200)
        return {};
    return QJsonDocument::fromJson(body);
}

bool RemoteSearchClient::postFile(const QString &path, const QString &fileName, const QByteArray &content)
{
    if (!ensureLoggedIn())
        return false;

    QNetworkRequest request = buildRequest(path, {});
    auto *multiPart = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    QHttpPart filePart;
    filePart.setHeader(QNetworkRequest::ContentDispositionHeader,
        u"form-data; name=\"file\"; filename=\"%1\""_s.arg(fileName));
    filePart.setHeader(QNetworkRequest::ContentTypeHeader, u"application/json"_s);
    filePart.setBody(content);
    multiPart->append(filePart);

    QNetworkReply *reply = m_net->post(request, multiPart);
    multiPart->setParent(reply);
    waitForReply(reply);
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    reply->deleteLater();
    return (status == 200) || (status == 204);
}

bool RemoteSearchClient::post(const QString &path, const QUrlQuery &form)
{
    if (!ensureLoggedIn())
        return false;

    QNetworkRequest request = buildRequest(path, {});
    request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/x-www-form-urlencoded"_s);
    QNetworkReply *reply = waitForReply(m_net->post(request, form.toString(QUrl::FullyEncoded).toUtf8()));
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    reply->deleteLater();

    return (status == 200) || (status == 204)
        || ((body.trimmed().toLower() == QByteArrayLiteral("ok.")));
}
