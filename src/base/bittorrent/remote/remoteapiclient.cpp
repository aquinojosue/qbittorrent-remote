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

#include "remoteapiclient.h"

#include <QHttpMultiPart>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkCookieJar>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSslError>

using namespace Qt::Literals::StringLiterals;

namespace BitTorrent
{
    RemoteApiClient::RemoteApiClient(QObject *parent)
        : QObject(parent)
        , m_net {new QNetworkAccessManager(this)}
    {
        connect(m_net, &QNetworkAccessManager::sslErrors, this, [this](QNetworkReply *reply, const QList<QSslError> &)
        {
            if (m_ignoreTlsErrors)
                reply->ignoreSslErrors();
        });
    }

    void RemoteApiClient::configure(const QUrl &baseUrl, const QString &username, const QString &password,
        const bool ignoreTlsErrors)
    {
        m_base = baseUrl;
        m_user = username;
        m_pass = password;
        // An empty username with a non-empty password is treated as a WebUI API key.
        m_apiKey = (username.isEmpty() && !password.isEmpty()) ? password : QString();
        m_ignoreTlsErrors = ignoreTlsErrors;
    }

    QUrl RemoteApiClient::baseUrl() const
    {
        return m_base;
    }

    void RemoteApiClient::setCookies(const QList<QNetworkCookie> &cookies)
    {
        if (m_net->cookieJar())
            m_net->cookieJar()->setCookiesFromUrl(cookies, m_base);
        m_hasCookies = !cookies.isEmpty();
    }

    void RemoteApiClient::setUserAgent(const QString &userAgent)
    {
        m_userAgent = userAgent;
    }

    QString RemoteApiClient::loginPortalError()
    {
        return u"login-portal"_s;
    }

    QString RemoteApiClient::authRequiredError()
    {
        return u"auth-required"_s;
    }

    QUrl RemoteApiClient::endpointUrl(const QString &path) const
    {
        QUrl url = m_base;
        url.setPath(m_base.path() + path);
        return url;
    }

    QNetworkRequest RemoteApiClient::buildRequest(const QString &path, const QUrlQuery &query) const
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
        request.setHeader(QNetworkRequest::UserAgentHeader
            , m_userAgent.isEmpty() ? u"qBittorrent-remote-client"_s : m_userAgent);
        if (!m_apiKey.isEmpty())
            request.setRawHeader("Authorization", "Bearer " + m_apiKey.toUtf8());
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        return request;
    }

    bool RemoteApiClient::isHtml(const QByteArray &body, const QByteArray &contentType)
    {
        const QByteArray head = body.left(1024).trimmed().toLower();
        return contentType.toLower().startsWith("text/html")
            || head.startsWith("<!doctype")
            || head.contains("<html");
    }

    void RemoteApiClient::login(const VoidCallback &callback)
    {
        if (!m_apiKey.isEmpty())
        {
            callback(true, {});
            return;
        }

        // When WAF/proxy cookies have been imported, the existing browser session may
        // already authenticate us; do not require credentials in that case.
        if (m_hasCookies)
        {
            QNetworkReply *probe = m_net->get(buildRequest(u"/api/v2/app/version"_s, {}));
            connect(probe, &QNetworkReply::finished, this, [this, probe, callback]
            {
                const int status = probe->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                const QByteArray body = probe->readAll();
                const QByteArray contentType = probe->header(QNetworkRequest::ContentTypeHeader).toByteArray();
                probe->deleteLater();
                if ((status == 200) && !isHtml(body, contentType))
                {
                    callback(true, {});
                    return;
                }
                // A WAF session may only get us to the application's own login
                // page. When credentials are configured, use them instead of
                // asking for yet another browser login.
                if (!m_user.isEmpty() || !m_pass.isEmpty())
                    loginWithCredentials(callback);
                else if (isHtml(body, contentType))
                    callback(false, loginPortalError());
                else
                    callback(false, authRequiredError());
            });
            return;
        }

        loginWithCredentials(callback);
    }

    void RemoteApiClient::loginWithCredentials(const VoidCallback &callback)
    {
        QNetworkRequest request = buildRequest(u"/api/v2/auth/login"_s, {});
        request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/x-www-form-urlencoded"_s);

        QUrlQuery form;
        form.addQueryItem(u"username"_s, m_user);
        form.addQueryItem(u"password"_s, m_pass);
        QNetworkReply *reply = m_net->post(request, form.toString(QUrl::FullyEncoded).toUtf8());
        handleVoid(reply, callback);
    }

    void RemoteApiClient::get(const QString &path, const QUrlQuery &query, const JsonCallback &callback)
    {
        handleJson(m_net->get(buildRequest(path, query)), callback);
    }

    void RemoteApiClient::post(const QString &path, const QUrlQuery &form, const VoidCallback &callback)
    {
        QNetworkRequest request = buildRequest(path, {});
        request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/x-www-form-urlencoded"_s);
        handleVoid(m_net->post(request, form.toString(QUrl::FullyEncoded).toUtf8()), callback);
    }

    void RemoteApiClient::postFile(const QString &path, const QUrlQuery &fields, const QString &fileName,
        const QByteArray &content, const VoidCallback &callback)
    {
        QNetworkRequest request = buildRequest(path, {});
        auto *multiPart = new QHttpMultiPart(QHttpMultiPart::FormDataType);
        for (const auto &item : fields.queryItems(QUrl::FullyDecoded))
        {
            QHttpPart part;
            part.setHeader(QNetworkRequest::ContentDispositionHeader,
                u"form-data; name=\"%1\""_s.arg(item.first));
            part.setBody(item.second.toUtf8());
            multiPart->append(part);
        }

        QHttpPart filePart;
        filePart.setHeader(QNetworkRequest::ContentDispositionHeader,
            u"form-data; name=\"torrents\"; filename=\"%1\""_s.arg(fileName));
        filePart.setHeader(QNetworkRequest::ContentTypeHeader, u"application/x-bittorrent"_s);
        filePart.setBody(content);
        multiPart->append(filePart);

        QNetworkReply *reply = m_net->post(request, multiPart);
        multiPart->setParent(reply);
        handleVoid(reply, callback);
    }

    void RemoteApiClient::handleJson(QNetworkReply *reply, const JsonCallback &callback)
    {
        connect(reply, &QNetworkReply::finished, this, [this, reply, callback]
        {
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QByteArray body = reply->readAll();
            const QByteArray contentType = reply->header(QNetworkRequest::ContentTypeHeader).toByteArray();
            const QNetworkReply::NetworkError error = reply->error();
            const QString errorString = reply->errorString();
            reply->deleteLater();

            if ((error != QNetworkReply::NoError) && (status == 0))
            {
                callback(false, {}, errorString);
                return;
            }
            if (isHtml(body, contentType))
            {
                callback(false, {}, loginPortalError());
                return;
            }
            if ((status == 401) || (status == 403))
            {
                callback(false, {}, authRequiredError());
                return;
            }
            if (status != 200)
            {
                callback(false, {}, tr("HTTP %1").arg(status));
                return;
            }

            QJsonParseError parseError;
            const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
            if (parseError.error != QJsonParseError::NoError)
            {
                callback(false, {}, parseError.errorString());
                return;
            }
            callback(true, doc, {});
        });
    }

    void RemoteApiClient::handleVoid(QNetworkReply *reply, const VoidCallback &callback)
    {
        connect(reply, &QNetworkReply::finished, this, [reply, callback]
        {
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QByteArray body = reply->readAll();
            const QByteArray contentType = reply->header(QNetworkRequest::ContentTypeHeader).toByteArray();
            const QNetworkReply::NetworkError error = reply->error();
            const QString errorString = reply->errorString();
            reply->deleteLater();

            if ((error != QNetworkReply::NoError) && (status == 0))
            {
                callback(false, errorString);
                return;
            }
            if (isHtml(body, contentType))
            {
                callback(false, loginPortalError());
                return;
            }
            if ((status == 401) || (status == 403))
            {
                callback(false, authRequiredError());
                return;
            }
            if ((status != 200) && (status != 204))
            {
                callback(false, tr("HTTP %1").arg(status));
                return;
            }
            // qBittorrent answers "Ok." (older) or 204 (newer) on success.
            if ((status == 200) && !body.trimmed().isEmpty()
                && (body.trimmed().toLower() != QByteArrayLiteral("ok.")))
            {
                callback(false, QString::fromUtf8(body).trimmed());
                return;
            }
            callback(true, {});
        });
    }
}
