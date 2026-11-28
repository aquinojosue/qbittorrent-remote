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

#include <QApplication>
#include <QCheckBox>
#include <QElapsedTimer>
#include <QHash>
#include <QHostAddress>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include <QWebEnginePage>
#include <QWebEngineView>

#include "base/global.h"
#include "base/path.h"
#include "base/profile.h"
#include "base/settingsstorage.h"
#include "gui/remoteclient/remoteclient.h"
#include "gui/remoteclient/remoteclientwindow.h"
#include "gui/remoteclient/remoteconnectdialog.h"

namespace
{
    const QByteArray DASHBOARD_PAGE =
        "<!doctype html><html><head><title>Fake qBittorrent WebUI</title></head>"
        "<body><h1 id=\"marker\">Remote WebUI loaded</h1></body></html>";
    const QByteArray LOGIN_PAGE =
        "<!doctype html><html><head><title>Fake qBittorrent Login</title></head>"
        "<body><form id=\"login\">Sign in</form></body></html>";

    // Minimal HTTP server that impersonates a qBittorrent WebUI. It can require the
    // normal WebUI login (BasicAuth) or behave like a WAF/proxy portal, so the real
    // preflight, dialog and embedded browser can be exercised end-to-end.
    class FakeHttpServer final : public QObject
    {
    public:
        enum class Mode
        {
            QBittorrent,   // public API, no auth
            BasicAuth,     // normal qBittorrent username/password login
            LoginPortal    // NetBird/Cloudflare-style HTML portal
        };

        explicit FakeHttpServer(const Mode mode, QObject *parent = nullptr)
            : QObject(parent)
            , m_mode(mode)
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

                        const QByteArray requestLine = headerBlock.left(headerBlock.indexOf("\r\n"));
                        const QList<QByteArray> parts = requestLine.split(' ');
                        const QByteArray method = parts.value(0);
                        const QByteArray path = parts.value(1);
                        const QHash<QByteArray, QByteArray> headers = parseHeaders(headerBlock);
                        const QByteArray body = buffer.mid(headerEnd + 4, contentLength);
                        m_buffers.remove(socket);

                        reply(socket, method, path, headers, body);
                    });
                    connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
                }
            });
        }

        bool start()
        {
            return m_server.listen(QHostAddress::LocalHost, 0);
        }

        QUrl baseUrl() const
        {
            return QUrl(u"http://127.0.0.1:%1"_s.arg(m_server.serverPort()));
        }

    private:
        static QHash<QByteArray, QByteArray> parseHeaders(const QByteArray &headerBlock)
        {
            QHash<QByteArray, QByteArray> headers;
            for (const QByteArray &line : headerBlock.split('\n'))
            {
                const qsizetype colon = line.indexOf(':');
                if (colon > 0)
                    headers.insert(line.left(colon).trimmed().toLower(), line.mid(colon + 1).trimmed());
            }
            return headers;
        }

        static QByteArray headerValue(const QByteArray &headerBlock, const QByteArray &name)
        {
            for (const QByteArray &line : headerBlock.split('\n'))
            {
                const qsizetype colon = line.indexOf(':');
                if ((colon > 0) && (line.left(colon).trimmed().toLower() == name))
                    return line.mid(colon + 1).trimmed();
            }
            return {};
        }

        void reply(QTcpSocket *socket, const QByteArray &method, const QByteArray &path,
            const QHash<QByteArray, QByteArray> &headers, const QByteArray &body)
        {
            int status = 200;
            QByteArray contentType = "text/html; charset=utf-8";
            QByteArray content;
            QByteArray extraHeader;

            const bool authenticated = headers.value("cookie").contains("SID=valid");

            if (m_mode == Mode::LoginPortal)
            {
                status = 401;
                content = "<!doctype html><html><head><title>NetBird</title></head>"
                    "<body>Please sign in to the network portal</body></html>";
            }
            else if (m_mode == Mode::BasicAuth)
            {
                if ((method == "POST") && path.startsWith("/api/v2/auth/login"))
                {
                    if (body.contains("username=admin") && body.contains("password=secret"))
                    {
                        status = 204;
                        extraHeader = "Set-Cookie: SID=valid; Path=/; HttpOnly\r\n";
                    }
                    else
                    {
                        status = 401;
                        contentType = "text/plain";
                        content = "Unauthorized";
                    }
                }
                else if (path.startsWith("/api/v2/app/version"))
                {
                    if (authenticated)
                    {
                        contentType = "text/plain";
                        content = "v5.0.0";
                    }
                    else
                    {
                        status = 403;
                        contentType = "text/plain";
                        content = "Forbidden";
                    }
                }
                else if (path != "/favicon.ico")
                {
                    content = authenticated ? DASHBOARD_PAGE : LOGIN_PAGE;
                }
                else
                {
                    status = 404;
                }
            }
            else // public qBittorrent WebUI
            {
                if (path.startsWith("/api/v2/app/version"))
                {
                    contentType = "text/plain";
                    content = "v5.0.0";
                }
                else if (path == "/favicon.ico")
                {
                    status = 404;
                    contentType = "text/plain";
                }
                else
                {
                    content = DASHBOARD_PAGE;
                }
            }

            const QByteArray reason = (status == 200) ? "OK" : (status == 204) ? "No Content"
                : (status == 401) ? "Unauthorized" : (status == 403) ? "Forbidden" : "Not Found";
            QByteArray response = "HTTP/1.1 " + QByteArray::number(status) + ' ' + reason + "\r\n";
            if (!content.isEmpty())
                response += "Content-Type: " + contentType + "\r\n";
            response += extraHeader;
            response += "Content-Length: " + QByteArray::number(content.size()) + "\r\n";
            response += "Connection: close\r\n\r\n";
            response += content;
            socket->write(response);
            socket->disconnectFromHost();
        }

        QTcpServer m_server;
        Mode m_mode;
        QHash<QTcpSocket *, QByteArray> m_buffers;
    };

    bool probeServer(const QUrl &url, const QString &username, const QString &password,
        RemotePreflight::Result &result, QString &summary, const int timeout = 15000)
    {
        RemotePreflight preflight;
        bool finished = false;
        QObject::connect(&preflight, &RemotePreflight::finished, &preflight,
            [&](const RemotePreflight::Result probeResult, const QString &probeSummary)
            {
                result = probeResult;
                summary = probeSummary;
                finished = true;
            });
        preflight.probe(url, username, password);

        QElapsedTimer timer;
        timer.start();
        while (!finished && (timer.elapsed() < timeout))
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        return finished;
    }
}

class TestRemoteClientIntegration final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void testPreflightReachable();
    void testPreflightLoginPortal();
    void testPreflightAuthenticationRequired();
    void testPreflightLoginSuccess();
    void testPreflightInvalidCredentials();
    void testPreflightNetGuardHint();
    void testPreflightConnectionRefused();
    void testConnectDialogAuthenticatesAndSaves();
    void testEmbeddedWebUILoads();
    void testEmbeddedWebUIAutoLogin();
    void testConnectDialogLocalMode();

private:
    QTemporaryDir m_profileDir;
};

void TestRemoteClientIntegration::initTestCase()
{
    QVERIFY(m_profileDir.isValid());
    QStandardPaths::setTestModeEnabled(true);

    Profile::initInstance(Path(m_profileDir.path()), u"qBittorrent-test"_s, false);
    SettingsStorage::initInstance();
    RemoteServerStore::save({});
}

void TestRemoteClientIntegration::cleanupTestCase()
{
    RemoteServerStore::save({});
    SettingsStorage::freeInstance();
    Profile::freeInstance();
}

void TestRemoteClientIntegration::testPreflightReachable()
{
    FakeHttpServer server(FakeHttpServer::Mode::QBittorrent);
    QVERIFY(server.start());

    RemotePreflight::Result result {};
    QString summary;
    QVERIFY(probeServer(server.baseUrl(), {}, {}, result, summary));
    QCOMPARE(result, RemotePreflight::Result::Reachable);
    QVERIFY2(summary.contains(u"v5.0.0"_s), qUtf8Printable(summary));
}

void TestRemoteClientIntegration::testPreflightLoginPortal()
{
    FakeHttpServer server(FakeHttpServer::Mode::LoginPortal);
    QVERIFY(server.start());

    RemotePreflight::Result result {};
    QString summary;
    QVERIFY(probeServer(server.baseUrl(), {}, {}, result, summary));
    QCOMPARE(result, RemotePreflight::Result::LoginPortal);
    QVERIFY2(summary.contains(u"portal"_s, Qt::CaseInsensitive), qUtf8Printable(summary));
}

void TestRemoteClientIntegration::testPreflightAuthenticationRequired()
{
    FakeHttpServer server(FakeHttpServer::Mode::BasicAuth);
    QVERIFY(server.start());

    RemotePreflight::Result result {};
    QString summary;
    QVERIFY(probeServer(server.baseUrl(), {}, {}, result, summary));
    // A normal qBittorrent 403 must NOT be reported as a WAF portal.
    QCOMPARE(result, RemotePreflight::Result::AuthenticationRequired);
    QVERIFY2(summary.contains(u"username and password"_s), qUtf8Printable(summary));
}

void TestRemoteClientIntegration::testPreflightLoginSuccess()
{
    FakeHttpServer server(FakeHttpServer::Mode::BasicAuth);
    QVERIFY(server.start());

    RemotePreflight::Result result {};
    QString summary;
    QVERIFY(probeServer(server.baseUrl(), u"admin"_s, u"secret"_s, result, summary));
    QCOMPARE(result, RemotePreflight::Result::Reachable);
    QVERIFY2(summary.contains(u"Signed in"_s), qUtf8Printable(summary));
}

void TestRemoteClientIntegration::testPreflightInvalidCredentials()
{
    FakeHttpServer server(FakeHttpServer::Mode::BasicAuth);
    QVERIFY(server.start());

    RemotePreflight::Result result {};
    QString summary;
    QVERIFY(probeServer(server.baseUrl(), u"admin"_s, u"wrong"_s, result, summary));
    QCOMPARE(result, RemotePreflight::Result::InvalidCredentials);
}

void TestRemoteClientIntegration::testPreflightNetGuardHint()
{
    // Unresolvable private-style host: must produce the VPN/NetBird pre-screen hint.
    RemotePreflight::Result result {};
    QString summary;
    QVERIFY(probeServer(QUrl(u"http://qbt-remote-test.invalid:8080"_s), {}, {}, result, summary));
    QCOMPARE(result, RemotePreflight::Result::Unreachable);
    QVERIFY2(summary.contains(u"VPN"_s), qUtf8Printable(summary));
    QVERIFY2(summary.contains(u"NetBird"_s), qUtf8Printable(summary));
}

void TestRemoteClientIntegration::testPreflightConnectionRefused()
{
    quint16 freePort = 0;
    {
        QTcpServer probe;
        QVERIFY(probe.listen(QHostAddress::LocalHost, 0));
        freePort = probe.serverPort();
    } // closed now

    RemotePreflight::Result result {};
    QString summary;
    QVERIFY(probeServer(QUrl(u"http://127.0.0.1:%1"_s.arg(freePort)), {}, {}, result, summary));
    QCOMPARE(result, RemotePreflight::Result::Unreachable);
    QVERIFY2(summary.contains(u"refused"_s, Qt::CaseInsensitive), qUtf8Printable(summary));
}

void TestRemoteClientIntegration::testConnectDialogAuthenticatesAndSaves()
{
    FakeHttpServer server(FakeHttpServer::Mode::BasicAuth);
    QVERIFY(server.start());

    RemoteConnectDialog dialog;
    auto *urlEdit = dialog.findChild<QLineEdit *>(u"remoteUrlEdit"_s);
    auto *userEdit = dialog.findChild<QLineEdit *>(u"remoteUsernameEdit"_s);
    auto *passEdit = dialog.findChild<QLineEdit *>(u"remotePasswordEdit"_s);
    auto *connectButton = dialog.findChild<QPushButton *>(u"remoteConnectButton"_s);
    QVERIFY(urlEdit);
    QVERIFY(userEdit);
    QVERIFY(passEdit);
    QVERIFY(connectButton);

    urlEdit->setText(server.baseUrl().toString());
    userEdit->setText(u"admin"_s);
    passEdit->setText(u"secret"_s);

    QSignalSpy acceptedSpy(&dialog, &QDialog::accepted);
    connectButton->click();
    QVERIFY2(acceptedSpy.wait(15000), "Connect dialog did not accept after a successful login preflight");

    QCOMPARE(dialog.server().url, server.baseUrl());
    QCOMPARE(dialog.server().username, u"admin"_s);
    QCOMPARE(dialog.server().password, u"secret"_s);

    const QList<RemoteServer> saved = RemoteServerStore::load();
    QCOMPARE(saved.size(), 1);
    QCOMPARE(saved.first().url, server.baseUrl());
    QCOMPARE(saved.first().username, u"admin"_s);
    // The password must not be persisted.
    QVERIFY(saved.first().password.isEmpty());
}

void TestRemoteClientIntegration::testEmbeddedWebUILoads()
{
    FakeHttpServer server(FakeHttpServer::Mode::QBittorrent);
    QVERIFY(server.start());

    RemoteServer serverInfo;
    serverInfo.name = u"Local Test"_s;
    serverInfo.url = server.baseUrl();

    auto *window = new RemoteClientWindow(serverInfo, false);
    window->show();

    auto *view = window->findChild<QWebEngineView *>();
    QVERIFY(view);

    QTRY_VERIFY_WITH_TIMEOUT(view->title().contains(u"Fake qBittorrent WebUI"_s), 30000);
    QCOMPARE(view->url().host(), serverInfo.url.host());

    QString markerText;
    bool jsFinished = false;
    view->page()->runJavaScript(u"document.getElementById('marker').textContent"_s,
        [&markerText, &jsFinished](const QVariant &value)
        {
            markerText = value.toString();
            jsFinished = true;
        });
    QTRY_VERIFY_WITH_TIMEOUT(jsFinished, 10000);
    QCOMPARE(markerText, u"Remote WebUI loaded"_s);

    delete window;
}

void TestRemoteClientIntegration::testEmbeddedWebUIAutoLogin()
{
    FakeHttpServer server(FakeHttpServer::Mode::BasicAuth);
    QVERIFY(server.start());

    RemoteServer serverInfo;
    serverInfo.name = u"Auth Test"_s;
    serverInfo.url = server.baseUrl();
    serverInfo.username = u"admin"_s;
    serverInfo.password = u"secret"_s;

    auto *window = new RemoteClientWindow(serverInfo, false);
    window->show();

    auto *view = window->findChild<QWebEngineView *>();
    QVERIFY(view);

    // Initially the fake server serves the login page; the window must POST the
    // credentials, receive the SID cookie, reload, and land on the dashboard.
    QTRY_VERIFY_WITH_TIMEOUT(view->title().contains(u"Fake qBittorrent WebUI"_s), 30000);

    QString markerText;
    bool jsFinished = false;
    view->page()->runJavaScript(u"document.getElementById('marker').textContent"_s,
        [&markerText, &jsFinished](const QVariant &value)
        {
            markerText = value.toString();
            jsFinished = true;
        });
    QTRY_VERIFY_WITH_TIMEOUT(jsFinished, 10000);
    QCOMPARE(markerText, u"Remote WebUI loaded"_s);

    delete window;
}

void TestRemoteClientIntegration::testConnectDialogLocalMode()
{
    RemoteConnectDialog dialog;
    auto *localButton = dialog.findChild<QPushButton *>(u"remoteLocalModeButton"_s);
    QVERIFY(localButton);

    RemoteServer server;
    server.url = QUrl(u"https://example.invalid:8080"_s);
    server.username = u"user"_s;
    server.password = u"pass"_s;
    dialog.setServer(server);
    dialog.setIgnoreTls(true);

    QSignalSpy acceptedSpy(&dialog, &QDialog::accepted);
    localButton->click();
    QCOMPARE(acceptedSpy.count(), 1);
    QVERIFY(dialog.useLocalMode());
}

QTEST_MAIN(TestRemoteClientIntegration)
#include "testremoteclientintegration.moc"
