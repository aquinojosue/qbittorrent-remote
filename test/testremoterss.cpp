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

#include <QHash>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

#include "base/global.h"
#include "base/path.h"
#include "base/profile.h"
#include "base/settingsstorage.h"
#include "base/rss/rss_article.h"
#include "base/rss/rss_feed.h"
#include "base/rss/rss_folder.h"
#include "base/rss/rss_autodownloader.h"
#include "base/rss/rss_autodownloadrule.h"
#include "base/rss/rss_session.h"

namespace
{
    class FakeRssApi final : public QObject
    {
    public:
        explicit FakeRssApi(QObject *parent = nullptr)
            : QObject(parent)
        {
            connect(&m_server, &QTcpServer::newConnection, this, [this]
            {
                while (QTcpSocket *socket = m_server.nextPendingConnection())
                {
                    connect(socket, &QTcpSocket::readyRead, this, [this, socket]
                    {
                        QByteArray &buffer = m_buffers[socket];
                        buffer.append(socket->readAll());
                        const qsizetype headerEnd = buffer.indexOf("\r\n\r\n");
                        if (headerEnd < 0)
                            return;
                        const QByteArray requestLine = buffer.left(buffer.indexOf("\r\n"));
                        const QList<QByteArray> parts = requestLine.split(' ');
                        const QByteArray method = parts.value(0);
                        const QByteArray target = parts.value(1);
                        m_requests.append(QString::fromLatin1(method + ' ' + target));
                        if ((method == "POST") && target.startsWith("/api/v2/rss/addFolder"))
                            m_extraFolder = true;
                        if ((method == "POST") && target.startsWith("/api/v2/rss/removeItem"))
                            m_feedRemoved = true;
                        m_buffers.remove(socket);
                        respond(socket, method, target);
                    });
                    connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
                }
            });
        }

        bool start() { return m_server.listen(QHostAddress::LocalHost, 0); }
        QUrl baseUrl() const { return QUrl(u"http://127.0.0.1:%1"_s.arg(m_server.serverPort())); }
        QStringList requests() const { return m_requests; }

    private:
        void respond(QTcpSocket *socket, const QByteArray &method, const QByteArray &target)
        {
            int status = 200;
            QByteArray contentType = "application/json";
            QByteArray body;
            QByteArray extra;

            if ((method == "POST") && target.startsWith("/api/v2/auth/login"))
            {
                status = 204;
                extra = "Set-Cookie: SID=valid; Path=/; HttpOnly\r\n";
            }
            else if ((method == "GET") && target.startsWith("/api/v2/app/preferences"))
            {
                const QJsonObject prefs {{u"rss_refresh_interval"_s, 30}, {u"rss_max_articles_per_feed"_s, 50},
                    {u"rss_fetch_delay"_s, 2}, {u"rss_processing_enabled"_s, true},
                    {u"rss_auto_downloading_enabled"_s, true},
                    {u"rss_smart_episode_filters"_s, u"s(\\d+)e(\\d+)"_s},
                    {u"rss_download_repack_proper_episodes"_s, false}};
                body = QJsonDocument(prefs).toJson(QJsonDocument::Compact);
            }
            else if ((method == "GET") && (target.startsWith("/api/v2/rss/rules")
                || target.startsWith("/api/v2/rss/exportRules")))
            {
                const QJsonObject rules {{u"Rule1"_s, QJsonObject {}}};
                body = QJsonDocument(rules).toJson(QJsonDocument::Compact);
            }
            else if ((method == "GET") && target.startsWith("/api/v2/rss/items"))
            {
                QJsonObject news;
                if (!m_feedRemoved)
                {
                    const QJsonObject feed {
                        {u"uid"_s, u"11111111-1111-1111-1111-111111111111"_s},
                        {u"url"_s, u"http://feed1.example/rss"_s},
                        {u"title"_s, u"Feed One"_s},
                        {u"lastBuildDate"_s, u"Fri, 14 Nov 2023 04:13:20 GMT"_s},
                        {u"isLoading"_s, false},
                        {u"hasError"_s, false},
                        {u"articles"_s, QJsonArray {QJsonObject {
                            {u"id"_s, u"article-1"_s},
                            {u"date"_s, u"Fri, 14 Nov 2023 04:13:20 GMT"_s},
                            {u"title"_s, u"Remote RSS Article"_s},
                            {u"author"_s, u"tester"_s},
                            {u"description"_s, u"An article from the remote server"_s},
                            {u"torrentURL"_s, u"magnet:?xt=urn:btih:0123456789abcdef0123456789abcdef01234567"_s},
                            {u"link"_s, u"http://feed1.example/article-1"_s},
                            {u"isRead"_s, false}}}}
                    };
                    news[u"Feed One"_s] = feed;
                }

                QJsonObject root {{u"News"_s, news}};
                if (m_extraFolder)
                    root[u"Extra"_s] = QJsonObject {};
                body = QJsonDocument(root).toJson(QJsonDocument::Compact);
            }
            else if (method == "POST")
            {
                status = 200;
                contentType = "text/plain";
                body = "Ok.";
            }
            else
            {
                status = 404;
            }

            const QByteArray reason = (status == 200) ? "OK" : (status == 204) ? "No Content" : "Not Found";
            QByteArray response = "HTTP/1.1 " + QByteArray::number(status) + ' ' + reason + "\r\n";
            if (!body.isEmpty())
                response += "Content-Type: " + contentType + "\r\n";
            response += extra;
            response += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
            response += "Connection: close\r\n\r\n";
            response += body;
            socket->write(response);
            socket->disconnectFromHost();
        }

        QTcpServer m_server;
        QHash<QTcpSocket *, QByteArray> m_buffers;
        QStringList m_requests;
        bool m_extraFolder = false;
        bool m_feedRemoved = false;
    };
}

class TestRemoteRss final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void testRemoteTreeAndActions();
    void testRemoteRules();

private:
    QTemporaryDir m_profileDir;
    FakeRssApi *m_server = nullptr;
};

void TestRemoteRss::initTestCase()
{
    QVERIFY(m_profileDir.isValid());
    Profile::initInstance(Path(m_profileDir.path()), u"qBittorrent-test"_s, false);
    SettingsStorage::initInstance();

    m_server = new FakeRssApi(this);
    QVERIFY(m_server->start());
    qputenv("QBT_REMOTE_URL", m_server->baseUrl().toString().toUtf8());
    qputenv("QBT_REMOTE_USER", "admin");
    qputenv("QBT_REMOTE_PASS", "secret");
}

void TestRemoteRss::cleanupTestCase()
{
    RSS::AutoDownloader::freeInstance();
    RSS::Session::freeInstance();
    SettingsStorage::freeInstance();
    Profile::freeInstance();
    qunsetenv("QBT_REMOTE_URL");
    qunsetenv("QBT_REMOTE_USER");
    qunsetenv("QBT_REMOTE_PASS");
}

void TestRemoteRss::testRemoteTreeAndActions()
{
    RSS::Session::initInstance();
    auto *session = RSS::Session::instance();
    QVERIFY(session);
    QVERIFY(session->isRemote());

    auto *folder = qobject_cast<RSS::Folder *>(session->itemByPath(u"News"_s));
    QVERIFY(folder);
    auto *feed = qobject_cast<RSS::Feed *>(session->itemByPath(u"News\\Feed One"_s));
    QVERIFY(feed);
    QCOMPARE(feed->title(), u"Feed One"_s);
    QCOMPARE(feed->url(), u"http://feed1.example/rss"_s);
    QCOMPARE(feed->articles().size(), 1);
    QCOMPARE(feed->articles().first()->title(), u"Remote RSS Article"_s);
    QCOMPARE(session->rootFolder()->unreadCount(), 1);

    feed->markAsRead();
    QTRY_VERIFY_WITH_TIMEOUT(m_server->requests().contains(u"POST /api/v2/rss/markAsRead"_s), 5000);
    QCOMPARE(feed->unreadCount(), 0);

    QVERIFY(session->addFolder(u"Extra"_s));
    QTRY_VERIFY_WITH_TIMEOUT(m_server->requests().contains(u"POST /api/v2/rss/addFolder"_s), 5000);
    QVERIFY(session->itemByPath(u"Extra"_s));

    QVERIFY(session->removeItem(u"News\\Feed One"_s));
    QTRY_VERIFY_WITH_TIMEOUT(m_server->requests().contains(u"POST /api/v2/rss/removeItem"_s), 5000);
    QVERIFY(!session->itemByPath(u"News\\Feed One"_s));
}

void TestRemoteRss::testRemoteRules()
{
    RSS::AutoDownloader::initInstance(nullptr);
    auto *downloader = RSS::AutoDownloader::instance();
    QVERIFY(downloader);
    QVERIFY(downloader->isRemote());
    QVERIFY(downloader->isProcessingEnabled());
    QCOMPARE(downloader->rules().size(), 1);
    QCOMPARE(downloader->rules().first().name(), u"Rule1"_s);
    QCOMPARE(downloader->smartEpisodeFilters().size(), 1);
    QVERIFY(!downloader->downloadRepacks());

    RSS::AutoDownloadRule rule {u"Local Rule"_s};
    rule.setEnabled(true);
    downloader->setRule(rule);
    QTRY_VERIFY_WITH_TIMEOUT(m_server->requests().contains(u"POST /api/v2/rss/setRule"_s), 5000);
    QVERIFY(downloader->hasRule(u"Local Rule"_s));

    const QByteArray exported = downloader->exportRules();
    QVERIFY(exported.contains("Rule1"));

    downloader->removeRule(u"Local Rule"_s);
    QTRY_VERIFY_WITH_TIMEOUT(m_server->requests().contains(u"POST /api/v2/rss/removeRule"_s), 5000);
    QVERIFY(!downloader->hasRule(u"Local Rule"_s));

    downloader->setProcessingEnabled(false);
    QTRY_VERIFY_WITH_TIMEOUT(m_server->requests().contains(u"POST /api/v2/app/setPreferences"_s), 5000);
    QVERIFY(!downloader->isProcessingEnabled());
}

QTEST_GUILESS_MAIN(TestRemoteRss)
#include "testremoterss.moc"
