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

#include "wafauthdialog.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QLabel>
#include <QPushButton>
#include <QStandardPaths>
#include <QVBoxLayout>

#include <QWebEngineCertificateError>
#include <QWebEngineCookieStore>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineView>

#include "remoteclient.h"

using namespace Qt::Literals::StringLiterals;

WafAuthDialog::WafAuthDialog(const QUrl &serverUrl, const bool ignoreTlsErrors, QWidget *parent)
    : QDialog(parent)
    , m_serverUrl(serverUrl)
    , m_ignoreTlsErrors(ignoreTlsErrors)
{
    setWindowTitle(tr("Sign in to %1").arg(serverUrl.host()));
    setModal(true);
    resize(900, 680);

    RemoteServer key;
    key.url = serverUrl;
    const QString profileRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + u"/remoteclient/"_s + key.profileId();
    QDir().mkpath(profileRoot + u"/cache"_s);

    m_profile = new QWebEngineProfile(key.profileId(), this);
    m_profile->setPersistentStoragePath(profileRoot);
    m_profile->setCachePath(profileRoot + u"/cache"_s);
    m_profile->setHttpCacheType(QWebEngineProfile::DiskHttpCache);
    m_profile->setPersistentCookiesPolicy(QWebEngineProfile::ForcePersistentCookies);

    m_view = new QWebEngineView(this);
    auto *page = new QWebEnginePage(m_profile, m_view);
    m_view->setPage(page);
    connect(page, &QWebEnginePage::certificateError, this, [this](const QWebEngineCertificateError &error)
    {
        if (m_ignoreTlsErrors && error.isOverridable())
            const_cast<QWebEngineCertificateError &>(error).acceptCertificate();
        else
            const_cast<QWebEngineCertificateError &>(error).rejectCertificate();
    });

    QWebEngineCookieStore *cookieStore = m_profile->cookieStore();
    connect(cookieStore, &QWebEngineCookieStore::cookieAdded, this, &WafAuthDialog::addCookie);
    connect(cookieStore, &QWebEngineCookieStore::cookieRemoved, this, &WafAuthDialog::removeCookie);
    cookieStore->loadAllCookies();

    auto *label = new QLabel(tr("Complete the sign-in in the browser below, then click Continue. "
        "The session will be handed to qBittorrent so it can reach the server."), this);
    label->setWordWrap(true);

    auto *buttonBox = new QDialogButtonBox(this);
    auto *continueButton = buttonBox->addButton(tr("Continue"), QDialogButtonBox::AcceptRole);
    buttonBox->addButton(QDialogButtonBox::Cancel);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(label);
    layout->addWidget(m_view, 1);
    layout->addWidget(buttonBox);

    m_view->setUrl(m_serverUrl);
    continueButton->setDefault(true);
}

WafAuthDialog::~WafAuthDialog()
{
    // The page must be destroyed before the profile it uses.
    delete m_view;
    m_view = nullptr;
    delete m_profile;
    m_profile = nullptr;
}

QList<QNetworkCookie> WafAuthDialog::cookies() const
{
    return m_cookies;
}

QString WafAuthDialog::userAgent() const
{
    return m_profile ? m_profile->httpUserAgent() : QString();
}

void WafAuthDialog::addCookie(const QNetworkCookie &cookie)
{
    for (auto it = m_cookies.begin(); it != m_cookies.end(); ++it)
    {
        if ((it->name() == cookie.name()) && (it->domain() == cookie.domain()) && (it->path() == cookie.path()))
        {
            *it = cookie;
            return;
        }
    }
    m_cookies.append(cookie);
}

void WafAuthDialog::removeCookie(const QNetworkCookie &cookie)
{
    m_cookies.removeIf([&cookie](const QNetworkCookie &existing)
    {
        return (existing.name() == cookie.name()) && (existing.domain() == cookie.domain())
            && (existing.path() == cookie.path());
    });
}
