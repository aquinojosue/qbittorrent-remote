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

#include <QTest>
#include <QUrl>

#include "base/global.h"
#include "gui/remoteclient/remoteclient.h"

class TestRemoteServer final : public QObject
{
    Q_OBJECT

private slots:
    void testParseUrl();
    void testParseUrlInvalid();
    void testJsonRoundTrip();
    void testProfileId();
};

void TestRemoteServer::testParseUrl()
{
    QCOMPARE(RemoteServer::parseUrl(u"example.com"_s, true), QUrl(u"https://example.com"_s));
    QCOMPARE(RemoteServer::parseUrl(u"example.com:8080"_s, false), QUrl(u"http://example.com:8080"_s));
    QCOMPARE(RemoteServer::parseUrl(u"  https://seedbox.example.org:8443/  "_s, false),
        QUrl(u"https://seedbox.example.org:8443"_s));
    QCOMPARE(RemoteServer::parseUrl(u"https://host:9000/sub/path/"_s, false),
        QUrl(u"https://host:9000/sub/path"_s));

    // Credentials, query and fragment are not part of the server base.
    const QUrl sanitized = RemoteServer::parseUrl(u"https://user:secret@host/path?token=1#frag"_s, false);
    QCOMPARE(sanitized.host(), u"host"_s);
    QCOMPARE(sanitized.path(), u"/path"_s);
    QVERIFY(sanitized.userInfo().isEmpty());
    QVERIFY(sanitized.query().isEmpty());
    QVERIFY(sanitized.fragment().isEmpty());

    // An explicit scheme wins over the checkbox.
    QCOMPARE(RemoteServer::parseUrl(u"http://host"_s, true), QUrl(u"http://host"_s));
}

void TestRemoteServer::testParseUrlInvalid()
{
    QVERIFY(!RemoteServer::parseUrl(QString(), false).isValid());
    QVERIFY(!RemoteServer::parseUrl(u"   "_s, false).isValid());
    QVERIFY(!RemoteServer::parseUrl(u"ftp://host"_s, false).isValid());
    QVERIFY(!RemoteServer::parseUrl(u"file:///tmp/x"_s, false).isValid());
}

void TestRemoteServer::testJsonRoundTrip()
{
    RemoteServer server;
    server.name = u"Seedbox"_s;
    server.url = QUrl(u"https://seedbox.example.org:8443/qbt"_s);
    server.username = u"admin"_s;
    server.password = u"secret"_s;
    QVERIFY(server.isValid());
    QVERIFY(server.hasCredentials());

    const RemoteServer restored = RemoteServer::fromJson(server.toJson());
    QCOMPARE(restored.name, server.name);
    QCOMPARE(restored.url, server.url);
    QCOMPARE(restored.username, server.username);
    // The password must never be written to disk.
    QVERIFY(restored.password.isEmpty());
    QVERIFY(!restored.hasCredentials());
    QVERIFY(restored.isValid());
}

void TestRemoteServer::testProfileId()
{
    RemoteServer a;
    a.url = QUrl(u"https://host:8080"_s);
    RemoteServer b;
    b.url = QUrl(u"https://host:9090"_s);

    QCOMPARE(a.profileId(), a.profileId());
    QVERIFY(a.profileId() != b.profileId());
    QVERIFY(!a.profileId().contains(u'/'));
}

QTEST_GUILESS_MAIN(TestRemoteServer)
#include "testremoteserver.moc"
