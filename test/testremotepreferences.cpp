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
#include <QTime>

#include "base/global.h"
#include "base/net/proxyconfigurationmanager.h"
#include "base/path.h"
#include "base/preferences.h"
#include "base/profile.h"
#include "base/remotemodeconfig.h"
#include "base/settingsstorage.h"

using namespace Net;

namespace
{
    class FakePrefsApi final : public QObject
    {
    public:
        explicit FakePrefsApi(QObject *parent = nullptr)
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
            else if ((method == "GET") && target.startsWith("/api/v2/app/preferences"))
            {
                const QJsonObject prefs {
                    {u"mail_notification_enabled"_s, true},
                    {u"mail_notification_smtp"_s, u"smtp.example"_s},
                    {u"scheduler_days"_s, 3},
                    {u"schedule_from_hour"_s, 9},
                    {u"schedule_from_min"_s, 30},
                    {u"schedule_to_hour"_s, 21},
                    {u"schedule_to_min"_s, 15},
                    {u"dyndns_enabled"_s, true},
                    {u"autorun_enabled"_s, true},
                    {u"proxy_type"_s, u"SOCKS5"_s},
                    {u"proxy_ip"_s, u"10.0.0.1"_s},
                    {u"proxy_port"_s, 1080},
                    {u"proxy_auth_enabled"_s, true},
                    {u"proxy_username"_s, u"user"_s},
                    {u"proxy_hostname_lookup"_s, true},
                    {u"proxy_bittorrent"_s, true},
                    {u"web_ui_address"_s, u"*"_s},
                    {u"web_ui_port"_s, 8080},
                    {u"web_ui_username"_s, u"admin"_s},
                    {u"web_ui_host_header_validation_enabled"_s, true},
                    {u"bypass_local_auth"_s, true},
                    {u"web_ui_domain_list"_s, u"*"_s}
                };
                body = QJsonDocument(prefs).toJson(QJsonDocument::Compact);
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
    };
}

class TestRemotePreferences final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void testPreferencesMapping();
    void testProxyMapping();
    void testRemoteModeConfig();

private:
    QTemporaryDir m_profileDir;
    FakePrefsApi *m_server = nullptr;
};

void TestRemotePreferences::initTestCase()
{
    QVERIFY(m_profileDir.isValid());
    Profile::initInstance(Path(m_profileDir.path()), u"qBittorrent-test"_s, false);
    SettingsStorage::initInstance();

    m_server = new FakePrefsApi(this);
    QVERIFY(m_server->start());
    qputenv("QBT_REMOTE_URL", m_server->baseUrl().toString().toUtf8());
    qputenv("QBT_REMOTE_USER", "admin");
    qputenv("QBT_REMOTE_PASS", "secret");

    Preferences::initInstance();
}

void TestRemotePreferences::cleanupTestCase()
{
    ProxyConfigurationManager::freeInstance();
    Preferences::freeInstance();
    SettingsStorage::freeInstance();
    Profile::freeInstance();
    qunsetenv("QBT_REMOTE_URL");
    qunsetenv("QBT_REMOTE_USER");
    qunsetenv("QBT_REMOTE_PASS");
}

void TestRemotePreferences::testPreferencesMapping()
{
    const Preferences *prefs = Preferences::instance();
    QVERIFY(prefs->isMailNotificationEnabled());
    QCOMPARE(prefs->getMailNotificationSMTP(), u"smtp.example"_s);
    QCOMPARE(prefs->getSchedulerStartTime(), QTime(9, 30));
    QCOMPARE(prefs->getSchedulerEndTime(), QTime(21, 15));
    QCOMPARE(static_cast<int>(prefs->getSchedulerDays()), 3);
    QVERIFY(prefs->isDynDNSEnabled());
    QVERIFY(prefs->isAutoRunOnTorrentFinishedEnabled());
    QVERIFY(prefs->useProxyForBT());

    QCOMPARE(prefs->getWebUIPort(), static_cast<quint16>(8080));
    QCOMPARE(prefs->getWebUIUsername(), u"admin"_s);
    QVERIFY(prefs->isWebUIHostHeaderValidationEnabled());
    QVERIFY(!prefs->isWebUILocalAuthEnabled());
    QCOMPARE(prefs->getServerDomains(), u"*"_s);

    Preferences::instance()->setWebUIAddress(u"1.2.3.4"_s);
    Preferences::instance()->setMailNotificationSMTP(u"smtp2.example"_s);
    QTRY_VERIFY_WITH_TIMEOUT(m_server->requests().contains(u"POST /api/v2/app/setPreferences"_s), 5000);
}

void TestRemotePreferences::testProxyMapping()
{
    ProxyConfigurationManager::initInstance();
    const ProxyConfiguration config = ProxyConfigurationManager::instance()->proxyConfiguration();
    QCOMPARE(config.type, Net::ProxyType::SOCKS5);
    QCOMPARE(config.ip, u"10.0.0.1"_s);
    QCOMPARE(config.port, static_cast<quint16>(1080));
    QVERIFY(config.authEnabled);
    QVERIFY(config.hostnameLookupEnabled);

    ProxyConfiguration updated = config;
    updated.username = u"newuser"_s;
    ProxyConfigurationManager::instance()->setProxyConfiguration(updated);
    QTRY_VERIFY_WITH_TIMEOUT(m_server->requests().contains(u"POST /api/v2/app/setPreferences"_s), 5000);
}

void TestRemotePreferences::testRemoteModeConfig()
{
    RemoteModeConfig::saveRemote(QUrl(u"https://seedbox.example:8443"_s), u"admin"_s, u"secret"_s, true);
    RemoteModeConfig::Config config = RemoteModeConfig::load();
    QVERIFY(config.remote);
    QCOMPARE(config.url, QUrl(u"https://seedbox.example:8443"_s));
    QCOMPARE(config.username, u"admin"_s);
    QCOMPARE(config.password, u"secret"_s);
    QVERIFY(config.ignoreTls);
    QVERIFY(RemoteModeConfig::connectTimeoutMs() >= 1000);

    RemoteModeConfig::saveLocal();
    config = RemoteModeConfig::load();
    QVERIFY(!config.remote);
}

QTEST_GUILESS_MAIN(TestRemotePreferences)
#include "testremotepreferences.moc"
