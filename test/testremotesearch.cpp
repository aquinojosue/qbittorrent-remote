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

#include "base/global.h"
#include "base/search/searchhandler.h"
#include "base/search/searchpluginmanager.h"

namespace
{
    // Minimal remote WebUI search API: login, plugins, start/stop and results.
    class FakeSearchApi final : public QObject
    {
    public:
        explicit FakeSearchApi(QObject *parent = nullptr)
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
            else if ((method == "GET") && target.startsWith("/api/v2/search/plugins"))
            {
                QJsonArray plugins {
                    QJsonObject {{u"name"_s, u"plugin1"_s}, {u"fullName"_s, u"Plugin One"_s},
                        {u"url"_s, u"http://site1"_s}, {u"enabled"_s, !m_plugin1Disabled},
                        {u"supportedCategories"_s, QJsonArray {u"all"_s, u"movies"_s}}}
                };
                if (m_plugin2Installed)
                {
                    plugins.append(QJsonObject {{u"name"_s, u"plugin2"_s}, {u"fullName"_s, u"Plugin Two"_s},
                        {u"url"_s, u"http://site2"_s}, {u"enabled"_s, true},
                        {u"supportedCategories"_s, QJsonArray {u"all"_s}}});
                }
                body = QJsonDocument(plugins).toJson(QJsonDocument::Compact);
            }
            else if ((method == "POST") && target.startsWith("/api/v2/search/installPlugin"))
            {
                m_plugin2Installed = true;
                body = QJsonDocument(QJsonObject {}).toJson(QJsonDocument::Compact);
            }
            else if ((method == "POST") && target.startsWith("/api/v2/search/uninstallPlugin"))
            {
                m_plugin2Installed = false;
            }
            else if ((method == "POST") && target.startsWith("/api/v2/search/enablePlugin"))
            {
                m_plugin1Disabled = true;
            }
            else if ((method == "POST") && target.startsWith("/api/v2/search/start"))
            {
                body = QJsonDocument(QJsonObject {{u"id"_s, 1.0}}).toJson(QJsonDocument::Compact);
            }
            else if ((method == "GET") && target.startsWith("/api/v2/search/results"))
            {
                ++m_resultsCalls;
                QJsonObject root;
                root[u"status"_s] = (m_resultsCalls <= 3) ? u"Running"_s : u"Stopped"_s;
                root[u"total"_s] = 1.0;
                root[u"results"_s] = QJsonArray {QJsonObject {
                    {u"fileName"_s, u"Remote Search Result"_s},
                    {u"fileUrl"_s, u"magnet:?xt=urn:btih:0123456789abcdef0123456789abcdef01234567"_s},
                    {u"fileSize"_s, 1000.0}, {u"nbSeeders"_s, 5.0}, {u"nbLeechers"_s, 2.0},
                    {u"engineName"_s, u"plugin1"_s}, {u"siteUrl"_s, u"http://site1"_s},
                    {u"descrLink"_s, u"http://site1/desc"_s}, {u"pubDate"_s, 1700000000.0}}};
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
        int m_resultsCalls = 0;
        bool m_plugin2Installed = false;
        bool m_plugin1Disabled = false;
    };
}

class TestRemoteSearch final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void testPluginList();
    void testSearchLifecycle();
    void testCancelSearch();
    void testPluginManagement();

private:
    FakeSearchApi *m_server = nullptr;
};

void TestRemoteSearch::initTestCase()
{
    m_server = new FakeSearchApi(this);
    QVERIFY(m_server->start());
    qputenv("QBT_REMOTE_URL", m_server->baseUrl().toString().toUtf8());
    qputenv("QBT_REMOTE_USER", "admin");
    qputenv("QBT_REMOTE_PASS", "secret");
}

void TestRemoteSearch::cleanupTestCase()
{
    SearchPluginManager::freeInstance();
    qunsetenv("QBT_REMOTE_URL");
    qunsetenv("QBT_REMOTE_USER");
    qunsetenv("QBT_REMOTE_PASS");
}

void TestRemoteSearch::testPluginList()
{
    SearchPluginManager *manager = SearchPluginManager::instance();
    QVERIFY(manager->allPlugins().contains(u"plugin1"_s));
    QVERIFY(manager->enabledPlugins().contains(u"plugin1"_s));
    QCOMPARE(manager->pluginFullName(u"plugin1"_s), u"Plugin One"_s);
    QVERIFY(manager->supportedCategories().contains(u"movies"_s));
    QCOMPARE(manager->pluginInfo(u"plugin1"_s)->url, u"http://site1"_s);
}

void TestRemoteSearch::testSearchLifecycle()
{
    SearchPluginManager *manager = SearchPluginManager::instance();
    SearchHandler *handler = manager->startSearch(u"remote test"_s, u"all"_s, {u"plugin1"_s});
    QVERIFY(handler);

    QSignalSpy resultsSpy(handler, &SearchHandler::newSearchResults);
    QSignalSpy finishedSpy(handler, &SearchHandler::searchFinished);

    QVERIFY2(resultsSpy.wait(6000), "No remote search results received");
    QVERIFY2(finishedSpy.wait(6000), "Remote search did not finish");

    QCOMPARE(handler->results().size(), 1);
    const SearchResult result = handler->results().first();
    QCOMPARE(result.fileName, u"Remote Search Result"_s);
    QVERIFY(result.fileUrl.startsWith(u"magnet:"_s));
    QCOMPARE(result.nbSeeders, qlonglong(5));
    QCOMPARE(result.engineName, u"plugin1"_s);
    QCOMPARE(result.engineFullName, u"Plugin One"_s);
    QVERIFY(m_server->requests().contains(u"POST /api/v2/search/start"_s));

    delete handler;
}

void TestRemoteSearch::testCancelSearch()
{
    SearchPluginManager *manager = SearchPluginManager::instance();
    SearchHandler *handler = manager->startSearch(u"cancel me"_s, u"all"_s, {u"plugin1"_s});
    QVERIFY(handler);

    QSignalSpy finishedSpy(handler, &SearchHandler::searchFinished);
    QTRY_VERIFY_WITH_TIMEOUT(handler->isActive(), 5000);
    handler->cancelSearch();
    QVERIFY2(!finishedSpy.isEmpty(), "Cancelled remote search did not emit searchFinished");
    QVERIFY(m_server->requests().contains(u"POST /api/v2/search/stop"_s));

    delete handler;
}

void TestRemoteSearch::testPluginManagement()
{
    SearchPluginManager *manager = SearchPluginManager::instance();

    QSignalSpy installedSpy(manager, &SearchPluginManager::pluginInstalled);
    manager->installPlugin(u"http://example/plugin2.py"_s);
    QVERIFY(m_server->requests().contains(u"POST /api/v2/search/installPlugin"_s));
    QVERIFY(manager->allPlugins().contains(u"plugin2"_s));
    QTRY_VERIFY(!installedSpy.isEmpty());

    QSignalSpy uninstalledSpy(manager, &SearchPluginManager::pluginUninstalled);
    QVERIFY(manager->uninstallPlugin(u"plugin2"_s));
    QVERIFY(m_server->requests().contains(u"POST /api/v2/search/uninstallPlugin"_s));
    QVERIFY(!manager->allPlugins().contains(u"plugin2"_s));
    QTRY_VERIFY(!uninstalledSpy.isEmpty());

    QSignalSpy updatesSpy(manager, &SearchPluginManager::checkForUpdatesFinished);
    manager->checkForUpdates();
    QVERIFY(m_server->requests().contains(u"POST /api/v2/search/updatePlugins"_s));
    QTRY_VERIFY(!updatesSpy.isEmpty());

    QSignalSpy enabledSpy(manager, &SearchPluginManager::pluginEnabled);
    manager->enablePlugin(u"plugin1"_s, false);
    QVERIFY(m_server->requests().contains(u"POST /api/v2/search/enablePlugin"_s));
    QVERIFY(!manager->pluginInfo(u"plugin1"_s)->enabled);
    QTRY_VERIFY(!enabledSpy.isEmpty());
}

QTEST_GUILESS_MAIN(TestRemoteSearch)
#include "testremotesearch.moc"
