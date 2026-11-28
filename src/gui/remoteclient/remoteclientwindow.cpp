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

#include "remoteclientwindow.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyle>
#include <QToolBar>
#include <QUrlQuery>

#include <QWebEngineCertificateError>
#include <QWebEngineDownloadRequest>
#include <QWebEngineNewWindowRequest>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineView>

#include "base/settingvalue.h"

using namespace Qt::Literals::StringLiterals;

namespace
{
    const QString GEOMETRY_KEY = u"RemoteClient/WindowGeometry"_s;

    // Embed a value as a quoted JavaScript string literal.
    QString jsStringLiteral(const QString &value)
    {
        QJsonArray array;
        array.append(value);
        const QByteArray json = QJsonDocument(array).toJson(QJsonDocument::Compact);
        return QString::fromUtf8(json.mid(1, json.size() - 2));
    }
}

RemoteClientWindow::RemoteClientWindow(const RemoteServer &server, const bool ignoreTlsErrors, QWidget *parent)
    : QMainWindow(parent)
    , m_server(server)
    , m_ignoreTlsErrors(ignoreTlsErrors)
{
    setAttribute(Qt::WA_DeleteOnClose);
    resize(1100, 780);

    const QString profileRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + u"/remoteclient/"_s + m_server.profileId();
    if (!QDir().mkpath(profileRoot + u"/cache"_s))
        qWarning("Could not create remote client profile directory: %s", qUtf8Printable(profileRoot));

    // Persistent per-server profile: keeps the WebUI session cookie (SID) and any
    // WAF/proxy cookies so the login survives restarts.
    m_profile = new QWebEngineProfile(m_server.profileId(), this);
    m_profile->setPersistentStoragePath(profileRoot);
    m_profile->setCachePath(profileRoot + u"/cache"_s);
    m_profile->setHttpCacheType(QWebEngineProfile::DiskHttpCache);
    m_profile->setPersistentCookiesPolicy(QWebEngineProfile::ForcePersistentCookies);

    m_view = new QWebEngineView(this);
    setCentralWidget(m_view);

    auto *page = new QWebEnginePage(m_profile, m_view);
    m_view->setPage(page);

    connect(page, &QWebEnginePage::certificateError, this, [this](const QWebEngineCertificateError &error)
    {
        if (m_ignoreTlsErrors && error.isOverridable())
            const_cast<QWebEngineCertificateError &>(error).acceptCertificate();
        else
            const_cast<QWebEngineCertificateError &>(error).rejectCertificate();
    });

    // target="_blank" links (forums, docs, ...) belong in the user's real browser.
    connect(page, &QWebEnginePage::newWindowRequested, this, [](QWebEngineNewWindowRequest &request)
    {
        QDesktopServices::openUrl(request.requestedUrl());
    });

    connect(m_profile, &QWebEngineProfile::downloadRequested, this, [](QWebEngineDownloadRequest *download)
    {
        const QString downloadDir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
        if (!downloadDir.isEmpty())
            download->setDownloadDirectory(downloadDir);
        download->accept();
    });

    createToolBar();

    m_statusLabel = new QLabel(this);
    statusBar()->addPermanentWidget(m_statusLabel, 1);

    connect(m_view, &QWebEngineView::loadStarted, this, [this]
    {
        m_statusLabel->setText(tr("Loading %1 ...").arg(m_server.displayName()));
    });
    connect(m_view, &QWebEngineView::loadProgress, this, [this](const int progress)
    {
        m_statusLabel->setText(tr("Loading %1 ... %2%").arg(m_server.displayName()).arg(progress));
    });
    connect(m_view, &QWebEngineView::loadFinished, this, [this](const bool ok)
    {
        if (ok)
        {
            m_statusLabel->setText(tr("Connected to %1").arg(m_server.displayName()));
            runAutoLogin();
        }
        else
        {
            m_statusLabel->setText(tr("Failed to load %1. The server may be offline or your VPN may be disconnected.")
                .arg(m_server.displayName()));
        }
    });
    connect(m_view, &QWebEngineView::urlChanged, this, &RemoteClientWindow::updateAddressBar);
    connect(m_view, &QWebEngineView::titleChanged, this, &RemoteClientWindow::updateWindowTitle);

    const QByteArray geometry = SettingValue<QByteArray>(GEOMETRY_KEY).get();
    if (!geometry.isEmpty())
        restoreGeometry(geometry);

    updateWindowTitle({});
    m_view->setUrl(m_server.url);
}

RemoteClientWindow::~RemoteClientWindow()
{
    // The page must be destroyed before the profile it uses.
    delete m_view;
    m_view = nullptr;
    delete m_profile;
    m_profile = nullptr;
}

const RemoteServer &RemoteClientWindow::server() const
{
    return m_server;
}

void RemoteClientWindow::closeEvent(QCloseEvent *event)
{
    SettingValue<QByteArray> storage {GEOMETRY_KEY};
    storage = saveGeometry();
    QMainWindow::closeEvent(event);
}

void RemoteClientWindow::createToolBar()
{
    auto *toolBar = addToolBar(tr("Navigation"));
    toolBar->setObjectName(u"remoteClientToolBar"_s);
    toolBar->setMovable(false);

    toolBar->addAction(style()->standardIcon(QStyle::SP_ArrowBack), tr("Back"), m_view, &QWebEngineView::back);
    toolBar->addAction(style()->standardIcon(QStyle::SP_ArrowForward), tr("Forward"), m_view, &QWebEngineView::forward);
    toolBar->addAction(style()->standardIcon(QStyle::SP_BrowserReload), tr("Reload"), m_view, &QWebEngineView::reload);
    toolBar->addAction(style()->standardIcon(QStyle::SP_DirHomeIcon), tr("Home"), this, [this] { navigate(m_server.url); });

    m_addressBar = new QLineEdit(this);
    m_addressBar->setClearButtonEnabled(true);
    connect(m_addressBar, &QLineEdit::returnPressed, this, [this]
    {
        navigate(RemoteServer::parseUrl(m_addressBar->text(), false));
    });
    toolBar->addWidget(m_addressBar);

    toolBar->addAction(style()->standardIcon(QStyle::SP_ComputerIcon), tr("Open in system browser"), this, &RemoteClientWindow::openExternal);
    toolBar->addAction(style()->standardIcon(QStyle::SP_FileDialogDetailedView), tr("Copy address"), this, [this]
    {
        QApplication::clipboard()->setText(m_view->url().toString());
    });
}

void RemoteClientWindow::navigate(const QUrl &url)
{
    if (url.isValid())
        m_view->setUrl(url);
}

void RemoteClientWindow::runAutoLogin()
{
    if (m_autoLoginAttempted || !m_server.hasCredentials())
        return;

    m_autoLoginAttempted = true;

    // Sign in through the page itself so the WebUI's HttpOnly session cookie lands
    // in this browser profile. The relative-to-origin API path also handles servers
    // exposed under a reverse-proxy sub-path.
    QUrlQuery form;
    form.addQueryItem(u"username"_s, m_server.username);
    form.addQueryItem(u"password"_s, m_server.password);
    const QString body = QString::fromLatin1(form.toString(QUrl::FullyEncoded).toUtf8());
    const QString endpoint = RemoteServer::apiEndpoint(m_server.url, u"/api/v2/auth/login"_s).path();

    QString script = u"(function(){"_s;
    script += u"fetch("_s + jsStringLiteral(endpoint);
    script += u",{method:'POST',credentials:'same-origin',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:"_s;
    script += jsStringLiteral(body);
    script += u"})"_s
        + u".then(function(r){return (r.status===204)?'ok.':r.text();})"_s
        + u".then(function(t){if(t.trim().toLowerCase()==='ok.'){location.reload();}});"_s
        + u"})();"_s;

    m_statusLabel->setText(tr("Signing in to %1 ...").arg(m_server.displayName()));
    m_view->page()->runJavaScript(script);
}

void RemoteClientWindow::updateAddressBar(const QUrl &url)
{
    if (!m_addressBar->hasFocus())
        m_addressBar->setText(url.toString());
}

void RemoteClientWindow::updateWindowTitle(const QString &pageTitle)
{
    if (pageTitle.isEmpty())
        setWindowTitle(tr("Remote: %1").arg(m_server.displayName()));
    else
        setWindowTitle(tr("%1 - Remote: %2").arg(pageTitle, m_server.displayName()));
}

void RemoteClientWindow::openExternal()
{
    QDesktopServices::openUrl(m_view->url());
}
