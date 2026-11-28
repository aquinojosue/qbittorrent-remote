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
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QUrl>

#include "base/bittorrent/remote/remotesession.h"
#include "base/bittorrent/remote/remotetorrent.h"
#include "base/bittorrent/torrentdescriptor.h"
#include "base/global.h"
#include "base/logger.h"

using namespace BitTorrent;

namespace
{
    // Minimal qBittorrent WebUI: auth/login, sync/maindata (full then delta) and a
    // couple of torrent commands.
    class FakeWebApi final : public QObject
    {
    public:
        explicit FakeWebApi(QObject *parent = nullptr)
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
                        const QByteArray headerBlock = buffer.left(headerEnd);
                        const int contentLength = headerValue(headerBlock, "content-length").toInt();
                        if (buffer.size() < (headerEnd + 4 + contentLength))
                            return;

                        const QHash<QByteArray, QByteArray> headers = parseHeaders(headerBlock);
                        const QByteArray requestLine = headerBlock.left(headerBlock.indexOf("\r\n"));
                        const QList<QByteArray> parts = requestLine.split(' ');
                        const QByteArray method = parts.value(0);
                        const QByteArray target = parts.value(1);
                        m_requests.append(QString::fromLatin1(method + ' ' + target));
                        m_buffers.remove(socket);
                        respond(socket, method, target, headers);
                    });
                    connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
                }
            });
        }

        bool start() { return m_server.listen(QHostAddress::LocalHost, 0); }
        QUrl baseUrl() const { return QUrl(u"http://127.0.0.1:%1"_s.arg(m_server.serverPort())); }
        QStringList requests() const { return m_requests; }
        void setAuthRequired(bool required) { m_authRequired = required; }
        void setWafMode(bool enabled) { m_wafMode = enabled; }

    private:
        static QHash<QByteArray, QByteArray> parseHeaders(const QByteArray &block)
        {
            QHash<QByteArray, QByteArray> headers;
            for (const QByteArray &line : block.split('\n'))
            {
                const qsizetype colon = line.indexOf(':');
                if (colon > 0)
                    headers.insert(line.left(colon).trimmed().toLower(), line.mid(colon + 1).trimmed());
            }
            return headers;
        }

        static QByteArray headerValue(const QByteArray &block, const QByteArray &name)
        {
            for (const QByteArray &line : block.split('\n'))
            {
                const qsizetype colon = line.indexOf(':');
                if ((colon > 0) && (line.left(colon).trimmed().toLower() == name))
                    return line.mid(colon + 1).trimmed();
            }
            return {};
        }

        void respond(QTcpSocket *socket, const QByteArray &method, const QByteArray &target
            , const QHash<QByteArray, QByteArray> &headers)
        {
            int status = 200;
            QByteArray contentType = "application/json";
            QByteArray body;
            QByteArray extra;

            const QByteArray cookieHeader = headers.value("cookie");
            const bool hasWafCookie = cookieHeader.contains("WAF=ok");
            const bool hasSessionCookie = cookieHeader.contains("SID=valid");
            if (m_wafMode && !hasWafCookie)
            {
                status = 401;
                contentType = "text/html";
                body = "<html><body>Please sign in through the access portal</body></html>";
            }
            else if (!hasSessionCookie && (method == "GET") && target.startsWith("/api/v2/"))
            {
                status = 401;
                contentType = "text/html";
                body = "<html><body>qBittorrent WebUI login</body></html>";
            }
            else if ((method == "GET") && target.startsWith("/api/v2/app/version"))
            {
                contentType = "text/plain";
                body = "v5.0.0";
            }
            else if ((method == "POST") && target.startsWith("/api/v2/auth/login"))
            {
                status = 204;
                extra = "Set-Cookie: SID=valid; Path=/; HttpOnly\r\n";
            }
            else if ((method == "GET") && target.startsWith("/api/v2/sync/maindata"))
            {
                const bool delta = target.contains("rid=1");
                QJsonObject root;
                root[u"rid"_s] = delta ? 2 : 1;
                if (!delta)
                {
                    root[u"full_update"_s] = true;
                    QJsonObject torrent;
                    torrent[u"name"_s] = u"Remote Test Torrent"_s;
                    torrent[u"state"_s] = u"downloading"_s;
                    torrent[u"progress"_s] = 0.42;
                    torrent[u"size"_s] = 1000000;
                    torrent[u"completed"_s] = 420000;
                    torrent[u"dlspeed"_s] = 1234;
                    torrent[u"upspeed"_s] = 56;
                    torrent[u"eta"_s] = 600;
                    torrent[u"num_seeds"_s] = 3;
                    torrent[u"num_complete"_s] = 10;
                    torrent[u"num_leechs"_s] = 2;
                    torrent[u"num_incomplete"_s] = 5;
                    torrent[u"ratio"_s] = 0.5;
                    torrent[u"category"_s] = u"movies"_s;
                    torrent[u"tags"_s] = QJsonArray {u"a"_s, u"b"_s};
                    torrent[u"save_path"_s] = u"/downloads"_s;
                    torrent[u"added_on"_s] = 1700000000;
                    torrent[u"tracker"_s] = u"http://tracker/announce"_s;
                    torrent[u"priority"_s] = 1;
                    root[u"torrents"_s] = QJsonObject {{QStringLiteral("0123456789abcdef0123456789abcdef01234567"), torrent}};
                    root[u"categories"_s] = QJsonObject {
                        {u"movies"_s, QJsonObject {
                            {u"savePath"_s, u"/cat/movies"_s},
                            {u"download_path"_s, u"/cat/dl"_s},
                            {u"ratio_limit"_s, 1.5},
                            {u"seeding_time_limit"_s, 60.0},
                            {u"inactive_seeding_time_limit"_s, 30.0},
                            {u"share_limit_action"_s, u"Stop"_s},
                            {u"share_limits_mode"_s, u"MatchAny"_s}
                        }}
                    };
                    root[u"tags"_s] = QJsonArray {u"a"_s, u"b"_s};
                }
                else
                {
                    QJsonObject torrent;
                    torrent[u"progress"_s] = 0.75;
                    root[u"torrents"_s] = QJsonObject {{QStringLiteral("0123456789abcdef0123456789abcdef01234567"), torrent}};
                }
                QJsonObject serverState;
                serverState[u"dl_info_speed"_s] = 1234;
                serverState[u"up_info_speed"_s] = 56;
                serverState[u"dht_nodes"_s] = 12;
                serverState[u"connection_status"_s] = u"connected"_s;
                serverState[u"save_path"_s] = u"/downloads"_s;
                root[u"server_state"_s] = serverState;
                body = QJsonDocument(root).toJson(QJsonDocument::Compact);
            }
            else if ((method == "GET") && target.startsWith("/api/v2/app/preferences"))
            {
                const QJsonObject prefs {
                    {u"dht"_s, false}, {u"max_connec"_s, 123}, {u"max_active_downloads"_s, 7},
                    {u"alt_dl_limit"_s, 456}, {u"dl_limit"_s, 789}, {u"save_path"_s, u"/remote/save"_s},
                    {u"temp_path_enabled"_s, true}, {u"encryption"_s, 1}, {u"bittorrent_protocol"_s, 1},
                    {u"queueing_enabled"_s, true}, {u"banned_IPs"_s, u"1.2.3.4\n5.6.7.8"_s},
                    {u"refresh_interval"_s, 2000}, {u"current_interface_address"_s, u"10.0.0.5"_s}
                };
                body = QJsonDocument(prefs).toJson(QJsonDocument::Compact);
            }
            else if ((method == "GET") && target.startsWith("/api/v2/torrents/pieceStates"))
            {
                const QJsonArray states {2.0, 2.0, 2.0, 2.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0};
                body = QJsonDocument(states).toJson(QJsonDocument::Compact);
            }
            else if ((method == "GET") && target.startsWith("/api/v2/torrents/pieceAvailability"))
            {
                const QJsonArray availability {5.0, 5.0, 5.0, 3.0, 2.0, 1.0, 0.0, 0.0, 0.0, 0.0};
                body = QJsonDocument(availability).toJson(QJsonDocument::Compact);
            }
            else if ((method == "GET") && target.startsWith("/api/v2/log/main"))
            {
                const QJsonArray messages {QJsonObject {{u"id"_s, 1.0}, {u"timestamp"_s, 1700000000000.0},
                    {u"type"_s, 1.0}, {u"message"_s, u"remote hello"_s}}};
                body = QJsonDocument(messages).toJson(QJsonDocument::Compact);
            }
            else if ((method == "GET") && target.startsWith("/api/v2/torrents/files"))
            {
                const QJsonArray files {
                    QJsonObject {{u"name"_s, u"dir/file.bin"_s}, {u"size"_s, 1000},
                        {u"progress"_s, 0.5}, {u"priority"_s, 1}}
                };
                body = QJsonDocument(files).toJson(QJsonDocument::Compact);
            }
            else if ((method == "GET") && target.startsWith("/api/v2/torrents/trackers"))
            {
                const QJsonArray trackers {
                    QJsonObject {{u"url"_s, u"http://tracker/announce"_s}, {u"status"_s, 2},
                        {u"tier"_s, 0}, {u"num_peers"_s, 5}, {u"num_seeds"_s, 3}, {u"num_leeches"_s, 2}}
                };
                body = QJsonDocument(trackers).toJson(QJsonDocument::Compact);
            }
            else if ((method == "GET") && target.startsWith("/api/v2/torrents/webseeds"))
            {
                const QJsonArray seeds {QJsonObject {{u"url"_s, u"http://seed/file"_s}}};
                body = QJsonDocument(seeds).toJson(QJsonDocument::Compact);
            }
            else if ((method == "GET") && target.startsWith("/api/v2/torrents/peers"))
            {
                const QJsonObject peers {{u"1.2.3.4"_s, QJsonObject {{u"port"_s, 6881}, {u"client"_s, u"Test Client"_s},
                    {u"up_speed"_s, 1}, {u"down_speed"_s, 2}, {u"uploaded"_s, 10}, {u"downloaded"_s, 20},
                    {u"progress"_s, 0.5}}}};
                body = QJsonDocument(QJsonObject {{u"peers"_s, peers}}).toJson(QJsonDocument::Compact);
            }
            else if ((method == "GET") && target.startsWith("/api/v2/torrents/properties"))
            {
                const QJsonObject properties {{u"pieces_num"_s, 10}, {u"pieces_have"_s, 4},
                    {u"piece_size"_s, 262144}, {u"total_wasted"_s, 12}, {u"nb_connections"_s, 3},
                    {u"nb_connections_limit"_s, 100}, {u"created_by"_s, u"test"_s},
                    {u"comment"_s, u"hello"_s}, {u"is_private"_s, true}, {u"creation_date"_s, 1700000000}};
                body = QJsonDocument(properties).toJson(QJsonDocument::Compact);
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

            const QByteArray reason = (status == 200) ? "OK" : (status == 204) ? "No Content"
                : (status == 401) ? "Unauthorized" : "Not Found";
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
        bool m_wafMode = false;
        bool m_authRequired = true;
    };
}

class TestRemoteSession final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void testLoginSyncAndUpdate();
    void testTorrentCommandForwarding();
    void testAddTorrent();
    void testPropertiesAndManagement();
    void testWafAuthenticationAndResume();
};

void TestRemoteSession::initTestCase()
{
    Logger::initInstance();
}

void TestRemoteSession::cleanupTestCase()
{
    Logger::freeInstance();
}

void TestRemoteSession::testLoginSyncAndUpdate()
{
    FakeWebApi server;
    QVERIFY(server.start());

    auto *session = new RemoteSession(server.baseUrl(), u"admin"_s, u"secret"_s, false);
    QSignalSpy restoredSpy(session, &Session::restored);
    QSignalSpy updatedSpy(session, &Session::torrentsUpdated);

    QVERIFY2(restoredSpy.wait(10000), "Remote session did not emit restored");
    QCOMPARE(session->torrentsCount(), 1);

    RemoteTorrent *torrent = qobject_cast<RemoteTorrent *>(session->torrents().first());
    QVERIFY(torrent);
    QCOMPARE(torrent->name(), u"Remote Test Torrent"_s);
    QCOMPARE(torrent->progress(), 0.42);
    QCOMPARE(torrent->state(), TorrentState::Downloading);
    QCOMPARE(torrent->category(), u"movies"_s);
    QCOMPARE(torrent->tags().size(), 2);
    QCOMPARE(torrent->downloadPayloadRate(), 1234);
    QCOMPARE(torrent->seedsCount(), 3);
    QCOMPARE(torrent->savePath().data(), u"/downloads"_s);
    QCOMPARE(torrent->session(), session);

    // The next poll is a rid delta that only changes progress.
    QVERIFY2(updatedSpy.wait(10000), "Remote session did not emit torrentsUpdated");
    QCOMPARE(torrent->progress(), 0.75);

    QVERIFY(server.requests().first().startsWith(u"POST /api/v2/auth/login"_s));

    delete session;
}

void TestRemoteSession::testTorrentCommandForwarding()
{
    FakeWebApi server;
    QVERIFY(server.start());

    auto *session = new RemoteSession(server.baseUrl(), u"admin"_s, u"secret"_s, false);
    QSignalSpy restoredSpy(session, &Session::restored);
    QVERIFY2(restoredSpy.wait(10000), "Remote session did not emit restored");

    RemoteTorrent *torrent = qobject_cast<RemoteTorrent *>(session->torrents().first());
    QVERIFY(torrent);
    torrent->stop();

    QTRY_VERIFY_WITH_TIMEOUT(server.requests().contains(u"POST /api/v2/torrents/stop"_s), 5000);

    delete session;
}

void TestRemoteSession::testAddTorrent()
{
    FakeWebApi server;
    QVERIFY(server.start());

    auto *session = new RemoteSession(server.baseUrl(), u"admin"_s, u"secret"_s, false);
    QSignalSpy restoredSpy(session, &Session::restored);
    QVERIFY2(restoredSpy.wait(10000), "Remote session did not emit restored");

    const auto descriptor = TorrentDescriptor::parse(
        u"magnet:?xt=urn:btih:0123456789abcdef0123456789abcdef01234567&dn=Remote+Test"_s);
    QVERIFY(descriptor);

    AddTorrentParams params;
    params.category = u"movies"_s;
    params.tags.insert(Tag(u"remote"_s));
    QVERIFY(session->addTorrent(descriptor.value(), params));
    QTRY_VERIFY_WITH_TIMEOUT(server.requests().contains(u"POST /api/v2/torrents/add"_s), 5000);

    delete session;
}

void TestRemoteSession::testPropertiesAndManagement()
{
    FakeWebApi server;
    QVERIFY(server.start());

    auto *session = new RemoteSession(server.baseUrl(), u"admin"_s, u"secret"_s, false);
    QSignalSpy restoredSpy(session, &Session::restored);
    QVERIFY2(restoredSpy.wait(10000), "Remote session did not emit restored");

    auto *torrent = qobject_cast<RemoteTorrent *>(session->torrents().first());
    QVERIFY(torrent);

    QTRY_COMPARE_WITH_TIMEOUT(torrent->filesCount(), 1, 5000);
    QCOMPARE(torrent->filePath(0).data(), u"dir/file.bin"_s);
    QCOMPARE(torrent->fileSize(0), 1000);
    QCOMPARE(torrent->filePriorities().at(0), DownloadPriority::Normal);
    QCOMPARE(torrent->filesProgress().at(0), 0.5);

    QTRY_COMPARE_WITH_TIMEOUT(torrent->trackers().size(), 1, 5000);
    QCOMPARE(torrent->trackers().first().url, u"http://tracker/announce"_s);
    QCOMPARE(torrent->trackers().first().state, TrackerEndpointState::Working);
    QCOMPARE(torrent->trackers().first().numSeeds, 3);

    QTRY_COMPARE_WITH_TIMEOUT(torrent->urlSeeds().size(), 1, 5000);
    QCOMPARE(torrent->urlSeeds().first().toString(), u"http://seed/file"_s);

    QTRY_COMPARE_WITH_TIMEOUT(torrent->piecesCount(), 10, 5000);
    QCOMPARE(torrent->piecesHave(), 4);
    QCOMPARE(torrent->pieceLength(), qlonglong(262144));
    QCOMPARE(torrent->wastedSize(), qlonglong(12));
    QCOMPARE(torrent->connectionsCount(), 3);
    QCOMPARE(torrent->connectionsLimit(), 100);
    QTRY_COMPARE_WITH_TIMEOUT(torrent->pieces().count(true), 4, 5000);
    QCOMPARE(torrent->fetchDownloadingPieces().result().count(true), 1);
    QTRY_COMPARE_WITH_TIMEOUT(torrent->fetchPieceAvailability().result().size(), 10, 5000);
    QCOMPARE(torrent->fetchPieceAvailability().result().first(), 5);
    QTRY_VERIFY_WITH_TIMEOUT([&] {
        for (const Log::Msg &msg : asConst(Logger::instance()->getMessages()))
            if (msg.message == u"remote hello"_s) return true;
        return false;
    }(), 6000);
    QCOMPARE(torrent->creator(), u"test"_s);
    QCOMPARE(torrent->comment(), u"hello"_s);
    QVERIFY(torrent->isPrivate());
    QVERIFY(torrent->creationDate().isValid());

    // Preferences are loaded from /app/preferences and written back debounced.
    QTRY_COMPARE_WITH_TIMEOUT(session->maxConnections(), 123, 5000);
    QVERIFY(!session->isDHTEnabled());
    QCOMPARE(session->maxActiveDownloads(), 7);
    QCOMPARE(session->altGlobalDownloadSpeedLimit(), 456);
    QCOMPARE(session->globalDownloadSpeedLimit(), 789);
    QCOMPARE(session->savePath().data(), u"/remote/save"_s);
    QVERIFY(session->isDownloadPathEnabled());
    QCOMPARE(session->encryption(), 1);
    QCOMPARE(session->btProtocol(), BTProtocol::TCP);

    QCOMPARE(session->refreshInterval(), 2000);
    QCOMPARE(session->networkInterfaceAddress(), u"10.0.0.5"_s);
    QCOMPARE(session->bannedIPs().size(), 2);
    QCOMPARE(session->categoryOptions(u"movies"_s).savePath.data(), u"/cat/movies"_s);
    QCOMPARE(session->categorySavePath(u"movies"_s).data(), u"/cat/movies"_s);
    QCOMPARE(session->categoryDownloadPath(u"movies"_s).data(), u"/cat/dl"_s);
    QCOMPARE(session->categoryShareLimits(u"movies"_s).ratioLimit, 1.5);
    QVERIFY(session->suggestedSavePath(u"movies"_s, std::nullopt).data() == u"/cat/movies"_s);

    QVERIFY(torrent->createMagnetURI().startsWith(u"magnet:?xt=urn:btih:0123456789abcdef0123456789abcdef01234567"_s));
    QCOMPARE(torrent->filePaths().size(), 1);
    QCOMPARE(torrent->actualFilePath(0).data(), u"/downloads/dir/file.bin"_s);
    QVERIFY(!torrent->isAutoTMMEnabled());

    session->setMaxConnections(321);
    QCOMPARE(session->maxConnections(), 321);
    session->setDHTEnabled(true);
    QVERIFY(session->isDHTEnabled());
    QTRY_VERIFY_WITH_TIMEOUT(server.requests().contains(u"POST /api/v2/app/setPreferences"_s), 5000);

    QTRY_VERIFY_WITH_TIMEOUT(torrent->fetchPeerInfo().result().size() == 1, 5000);
    QCOMPARE(torrent->fetchPeerInfo().result().first().payloadDownSpeed(), 2);

    QVERIFY(session->addCategory(u"newcat"_s));
    QVERIFY(session->categories().contains(u"newcat"_s));
    QTRY_VERIFY_WITH_TIMEOUT(server.requests().contains(u"POST /api/v2/torrents/createCategory"_s), 5000);
    QVERIFY(session->removeCategory(u"newcat"_s));
    QVERIFY(!session->categories().contains(u"newcat"_s));

    QVERIFY(session->addTag(Tag(u"newtag"_s)));
    QVERIFY(session->hasTag(Tag(u"newtag"_s)));
    QTRY_VERIFY_WITH_TIMEOUT(server.requests().contains(u"POST /api/v2/torrents/createTags"_s), 5000);
    QVERIFY(session->removeTag(Tag(u"newtag"_s)));
    QVERIFY(!session->hasTag(Tag(u"newtag"_s)));

    session->setGlobalDownloadSpeedLimit(1000);
    QCOMPARE(session->globalDownloadSpeedLimit(), 1000);
    QTRY_VERIFY_WITH_TIMEOUT(server.requests().contains(u"POST /api/v2/transfer/setDownloadLimit"_s), 5000);

    session->setAltGlobalSpeedLimitEnabled(true);
    QVERIFY(session->isAltGlobalSpeedLimitEnabled());
    QTRY_VERIFY_WITH_TIMEOUT(server.requests().contains(u"POST /api/v2/transfer/toggleSpeedLimitsMode"_s), 5000);

    delete session;
}

void TestRemoteSession::testWafAuthenticationAndResume()
{
    FakeWebApi server;
    QVERIFY(server.start());
    server.setWafMode(true);

    auto *session = new RemoteSession(server.baseUrl(), u"admin"_s, u"secret"_s, false);
    QSignalSpy wafSpy(session, &RemoteSession::wafAuthenticationRequired);
    QVERIFY2(wafSpy.wait(8000), "WAF authentication signal was not emitted");
    QVERIFY(!session->isRestored());

    QNetworkCookie cookie {QByteArrayLiteral("WAF"), QByteArrayLiteral("ok")};
    cookie.setDomain(u"127.0.0.1"_s);
    cookie.setPath(u"/"_s);

    QSignalSpy restoredSpy(session, &Session::restored);
    session->setWafSession({cookie}, u"qbittorrent-waf-test"_s);
    QVERIFY2(restoredSpy.wait(10000), "Remote session did not resume after WAF cookies were imported");
    QCOMPARE(session->torrentsCount(), 1);

    delete session;
}

QTEST_GUILESS_MAIN(TestRemoteSession)
#include "testremotesession.moc"
