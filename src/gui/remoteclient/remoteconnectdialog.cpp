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

#include "remoteconnectdialog.h"

#ifdef QBT_REMOTECLIENT_WEBENGINE
#include "wafauthdialog.h"
#endif

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::Literals::StringLiterals;

RemoteConnectDialog::RemoteConnectDialog(QWidget *parent)
    : QDialog(parent)
    , m_preflight {new RemotePreflight(this)}
{
    setWindowTitle(tr("Connect to Remote qBittorrent"));
    setModal(true);
    resize(520, 460);

    m_serverList = new QListWidget(this);
    m_serverList->setObjectName(u"remoteServerList"_s);
    m_serverList->setSelectionMode(QAbstractItemView::SingleSelection);

    auto *removeButton = new QPushButton(tr("Remove"), this);
    auto *savedLayout = new QHBoxLayout;
    savedLayout->addWidget(m_serverList, 1);
    savedLayout->addWidget(removeButton, 0, Qt::AlignTop);

    auto *savedGroup = new QGroupBox(tr("Saved servers"), this);
    savedGroup->setLayout(savedLayout);

    m_nameEdit = new QLineEdit(this);
    m_nameEdit->setObjectName(u"remoteNameEdit"_s);
    m_nameEdit->setPlaceholderText(tr("Optional label, e.g. \"Seedbox\""));
    m_urlEdit = new QLineEdit(this);
    m_urlEdit->setObjectName(u"remoteUrlEdit"_s);
    m_urlEdit->setPlaceholderText(tr("host:port or https://host:port/path"));
    m_urlEdit->setClearButtonEnabled(true);
    m_userEdit = new QLineEdit(this);
    m_userEdit->setObjectName(u"remoteUsernameEdit"_s);
    m_userEdit->setPlaceholderText(tr("WebUI username"));
    m_passEdit = new QLineEdit(this);
    m_passEdit->setObjectName(u"remotePasswordEdit"_s);
    m_passEdit->setPlaceholderText(tr("WebUI password or API key"));
    m_passEdit->setEchoMode(QLineEdit::Password);

    m_httpsCheck = new QCheckBox(tr("Use HTTPS when the address has no scheme"), this);
    m_httpsCheck->setObjectName(u"remoteHttpsCheck"_s);
    m_ignoreTlsCheck = new QCheckBox(tr("Ignore TLS certificate errors (self-signed server)"), this);
    m_ignoreTlsCheck->setObjectName(u"remoteIgnoreTlsCheck"_s);

    auto *formLayout = new QFormLayout;
    formLayout->addRow(tr("Name:"), m_nameEdit);
    formLayout->addRow(tr("Server:"), m_urlEdit);
    formLayout->addRow(tr("Username:"), m_userEdit);
    formLayout->addRow(tr("Password:"), m_passEdit);

    auto *optionsLayout = new QVBoxLayout;
    optionsLayout->addWidget(m_httpsCheck);
    optionsLayout->addWidget(m_ignoreTlsCheck);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setObjectName(u"remoteStatusLabel"_s);
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    auto *localModeButton = buttonBox->addButton(tr("Use Local Mode"), QDialogButtonBox::ActionRole);
    localModeButton->setObjectName(u"remoteLocalModeButton"_s);
    m_connectButton = buttonBox->addButton(tr("Connect"), QDialogButtonBox::AcceptRole);
    m_connectButton->setObjectName(u"remoteConnectButton"_s);
    m_connectButton->setDefault(true);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(savedGroup, 1);
    mainLayout->addLayout(formLayout);
    mainLayout->addLayout(optionsLayout);
    mainLayout->addWidget(m_statusLabel);
    mainLayout->addWidget(buttonBox);

    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(localModeButton, &QPushButton::clicked, this, [this]
    {
        m_useLocalMode = true;
        accept();
    });
    connect(m_connectButton, &QPushButton::clicked, this, &RemoteConnectDialog::connectClicked);
    connect(removeButton, &QPushButton::clicked, this, &RemoteConnectDialog::removeSelectedServer);
    connect(m_urlEdit, &QLineEdit::returnPressed, this, &RemoteConnectDialog::connectClicked);
    connect(m_serverList, &QListWidget::itemActivated, this, &RemoteConnectDialog::connectClicked);
    connect(m_serverList, &QListWidget::itemSelectionChanged, this, &RemoteConnectDialog::selectServerFromInput);

    connect(m_preflight, &RemotePreflight::finished, this, [this](const RemotePreflight::Result result, const QString &summary)
    {
        m_connectButton->setEnabled(true);
        m_statusLabel->setText(summary);

        switch (result)
        {
        case RemotePreflight::Result::Reachable:
            acceptServer();
            break;
        case RemotePreflight::Result::AuthenticationRequired:
            QMessageBox::information(this, tr("Authentication required"), summary);
            acceptServer();
            break;
        case RemotePreflight::Result::LoginPortal:
            {
#ifdef QBT_REMOTECLIENT_WEBENGINE
                WafAuthDialog authDialog(m_server.url, m_ignoreTls, this);
                if (authDialog.exec() == QDialog::Accepted)
                {
                    m_wafCookies = authDialog.cookies();
                    m_wafUserAgent = authDialog.userAgent();
                    acceptServer();
                }
                else
                {
                    m_connectButton->setEnabled(true);
                }
#else
                QMessageBox::information(this, tr("Login portal"), summary);
                acceptServer();
#endif
            }
            break;
        case RemotePreflight::Result::InvalidCredentials:
            {
                const QString question = summary + u"\n\n"_s
                    + tr("Open the embedded browser and sign in there instead?");
                if (QMessageBox::question(this, tr("Authentication failed"), question) == QMessageBox::Yes)
                    acceptServer();
            }
            break;
        case RemotePreflight::Result::Unreachable:
            {
                const QString question = summary + u"\n\n"_s
                    + tr("Open the server in the embedded browser anyway?");
                if (QMessageBox::question(this, tr("Cannot reach server"), question) == QMessageBox::Yes)
                    acceptServer();
            }
            break;
        }
    });

    reloadServers();
    m_urlEdit->setFocus();
}

RemoteServer RemoteConnectDialog::server() const
{
    return m_server;
}

bool RemoteConnectDialog::ignoreTlsErrors() const
{
    return m_ignoreTls;
}

bool RemoteConnectDialog::useLocalMode() const
{
    return m_useLocalMode;
}

QList<QNetworkCookie> RemoteConnectDialog::wafCookies() const
{
    return m_wafCookies;
}

QString RemoteConnectDialog::wafUserAgent() const
{
    return m_wafUserAgent;
}

void RemoteConnectDialog::setServer(const RemoteServer &server)
{
    m_nameEdit->setText(server.name);
    m_urlEdit->setText(server.url.toString());
    m_userEdit->setText(server.username);
    m_passEdit->setText(server.password);
}

void RemoteConnectDialog::setIgnoreTls(const bool ignore)
{
    m_ignoreTlsCheck->setChecked(ignore);
}

void RemoteConnectDialog::reloadServers()
{
    m_serverList->clear();
    const QList<RemoteServer> servers = RemoteServerStore::load();
    for (const RemoteServer &server : servers)
    {
        auto *item = new QListWidgetItem(server.displayName(), m_serverList);
        item->setToolTip(server.url.toString());
        item->setData(Qt::UserRole, server.url.toString());
        item->setData(Qt::UserRole + 1, server.name);
        item->setData(Qt::UserRole + 2, server.username);
    }
}

void RemoteConnectDialog::selectServerFromInput()
{
    const QListWidgetItem *item = m_serverList->currentItem();
    if (!item)
        return;

    m_nameEdit->setText(item->data(Qt::UserRole + 1).toString());
    m_urlEdit->setText(item->data(Qt::UserRole).toString());
    m_userEdit->setText(item->data(Qt::UserRole + 2).toString());
    // The password is never persisted, so it must be re-entered.
    m_passEdit->clear();
}

void RemoteConnectDialog::connectClicked()
{
    m_useLocalMode = false;
    m_wafCookies.clear();
    m_wafUserAgent.clear();
    const QUrl url = RemoteServer::parseUrl(m_urlEdit->text(), m_httpsCheck->isChecked());
    if (!url.isValid())
    {
        m_statusLabel->setText(tr("Enter a valid server address, e.g. \"https://seedbox.example.com:8080\"."));
        return;
    }

    m_server.name = m_nameEdit->text().trimmed();
    m_server.url = url;
    m_server.username = m_userEdit->text().trimmed();
    m_server.password = m_passEdit->text();
    m_ignoreTls = m_ignoreTlsCheck->isChecked();

    m_connectButton->setEnabled(false);
    m_statusLabel->setText(tr("Checking %1 ...").arg(url.toDisplayString()));
    m_preflight->probe(url, m_server.username, m_server.password, m_ignoreTls);
}

void RemoteConnectDialog::removeSelectedServer()
{
    const QListWidgetItem *item = m_serverList->currentItem();
    if (!item)
        return;

    RemoteServerStore::remove(QUrl(item->data(Qt::UserRole).toString()));
    reloadServers();
    m_serverList->setCurrentRow(-1);
}

void RemoteConnectDialog::acceptServer()
{
    RemoteServerStore::addOrUpdate(m_server);
    accept();
}
