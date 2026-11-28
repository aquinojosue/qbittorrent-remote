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

#include "remotemodelauncher.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDialog>
#include <QProcess>

#include "base/remotemodeconfig.h"
#include "remoteconnectdialog.h"

using namespace Qt::Literals::StringLiterals;

namespace
{
    void setRemoteEnvironment(const RemoteServer &server, const bool ignoreTls)
    {
        qputenv("QBT_REMOTE_URL", server.url.toString().toUtf8());
        qputenv("QBT_REMOTE_USER", server.username.toUtf8());
        qputenv("QBT_REMOTE_PASS", server.password.toUtf8());
        qputenv("QBT_REMOTE_IGNORE_TLS", ignoreTls ? "1" : "0");
    }

    void clearRemoteEnvironment()
    {
        qunsetenv("QBT_REMOTE_URL");
        qunsetenv("QBT_REMOTE_USER");
        qunsetenv("QBT_REMOTE_PASS");
        qunsetenv("QBT_REMOTE_IGNORE_TLS");
    }
}

void RemoteModeLauncher::launchRemote(const RemoteServer &server, const bool ignoreTls
    , const QList<QNetworkCookie> &cookies, const QString &userAgent)
{
    qInfo("Remote mode launcher: restarting into remote mode (cookies: %lld)", static_cast<long long>(cookies.size()));
    RemoteModeConfig::saveRemote(server.url, server.username, server.password, ignoreTls, cookies, userAgent);
    RemoteServerStore::addOrUpdate(server);
    setRemoteEnvironment(server, ignoreTls);
    qputenv("QBT_REMOTE_COOKIES", RemoteModeConfig::encodeCookies(cookies));
    qputenv("QBT_REMOTE_UA", userAgent.toUtf8());
    restartApplication();
}

void RemoteModeLauncher::launchLocal()
{
    qInfo("Remote mode launcher: restarting into local mode");
    RemoteModeConfig::saveLocal();
    clearRemoteEnvironment();
    restartApplication();
}

RemoteModeLauncher::DialogResult RemoteModeLauncher::prompt(QWidget *parent)
{
    RemoteConnectDialog dialog(parent);

    const RemoteModeConfig::Config config = RemoteModeConfig::load();
    RemoteServer server;
    bool hasServer = false;

    if (config.remote)
    {
        server.url = config.url;
        server.username = config.username;
        server.password = config.password;
        hasServer = true;
    }
    else if (!qEnvironmentVariableIsEmpty("QBT_REMOTE_URL"))
    {
        // The server we just tried (launched with the environment) is the best
        // default when nothing has been persisted yet.
        server.url = QUrl(qEnvironmentVariable("QBT_REMOTE_URL"));
        server.username = qEnvironmentVariable("QBT_REMOTE_USER");
        server.password = qEnvironmentVariable("QBT_REMOTE_PASS");
        hasServer = server.url.isValid();
    }

    if (hasServer)
    {
        dialog.setServer(server);
        dialog.setIgnoreTls(config.ignoreTls || (qEnvironmentVariableIntValue("QBT_REMOTE_IGNORE_TLS") != 0));
    }

    const int execResult = dialog.exec();
    qInfo("Remote mode launcher: dialog result=%d localMode=%d", execResult, dialog.useLocalMode());
    if (execResult != QDialog::Accepted)
        return {};

    if (dialog.useLocalMode())
        return {.mode = DialogResult::Mode::Local};

    return {.mode = DialogResult::Mode::Remote, .server = dialog.server(), .ignoreTls = dialog.ignoreTlsErrors()
        , .cookies = dialog.wafCookies(), .userAgent = dialog.wafUserAgent()};
}

void RemoteModeLauncher::restartApplication()
{
    const QString program = QCoreApplication::applicationFilePath();
    const QString pid = QString::number(QCoreApplication::applicationPid());

    // Preserve the current command line (notably --profile) so the restarted
    // instance uses the same configuration. Transient torrent sources are kept too;
    // they are harmless for the startup/selection flows.
    QStringList arguments = QCoreApplication::arguments();
    if (!arguments.isEmpty())
        arguments.removeFirst();
    qInfo("Remote mode launcher: restarting with arguments: %s", qUtf8Printable(arguments.join(u' ')));

#ifdef Q_OS_WIN
    QString command = u"timeout /t 2 >nul & start \"\" \"%1\""_s.arg(program);
    for (const QString &argument : asConst(arguments))
        command += u" \"%1\""_s.arg(argument);
    QProcess::startDetached(u"cmd.exe"_s, {u"/c"_s, command});
#else
    // Wait for this process to disappear before launching, which also avoids the
    // single-instance check rejecting the new process.
    const QString script = u"while kill -0 \"$1\" 2>/dev/null; do sleep 0.2; done; shift; exec \"$@\""_s;
    QStringList shellArgs {u"-c"_s, script, u"sh"_s, pid, program};
    shellArgs.append(arguments);
    QProcess::startDetached(u"/bin/sh"_s, shellArgs);
#endif

    QCoreApplication::quit();
}
