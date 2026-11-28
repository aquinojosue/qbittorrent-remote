/*
 * Bittorrent Client using Qt and libtorrent.
 * Copyright (C) 2017-2025  Vladimir Golovnev <glassez@yandex.ru>
 * Copyright (C) 2024  Jonathan Ketchker
 * Copyright (C) 2010  Christophe Dumez <chris@qbittorrent.org>
 * Copyright (C) 2010  Arnaud Demaiziere <arnaud@qbittorrent.org>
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
 *
 * In addition, as a special exception, the copyright holders give permission to
 * link this program with the OpenSSL project's "OpenSSL" library (or with
 * modified versions of it that use the same license as the "OpenSSL" library),
 * and distribute the linked executables. You must obey the GNU General Public
 * License in all respects for all of the code used other than "OpenSSL".  If you
 * modify file(s), you may extend this exception to your version of the file(s),
 * but you are not obligated to do so. If you do not wish to do so, delete this
 * exception statement from your version.
 */

#include "rss_session.h"

#include <algorithm>
#include <chrono>

#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QThread>

#include "../asyncfilestorage.h"
#include "../global.h"
#include "../logger.h"
#include "../profile.h"
#include "../settingsstorage.h"
#include "../utils/fs.h"
#include "../utils/io.h"
#include "rss_article.h"
#include "rss_feed.h"
#include "rss_folder.h"
#include "base/search/remotesearchclient.h"
#include "rss_item.h"

const QString CONF_FOLDER_NAME = u"rss"_s;
const QString DATA_FOLDER_NAME = u"rss/articles"_s;
const QString FEEDS_FILE_NAME = u"feeds.json"_s;

using namespace std::chrono_literals;
using namespace RSS;

QPointer<Session> Session::m_instance = nullptr;

Session::Session()
    : m_storeProcessingEnabled(u"RSS/Session/EnableProcessing"_s)
    , m_storeRefreshInterval(u"RSS/Session/RefreshInterval"_s, 30)
    , m_storeFetchDelay(u"RSS/Session/FetchDelay"_s, 2)
    , m_storeMaxArticlesPerFeed(u"RSS/Session/MaxArticlesPerFeed"_s, 50, [](const int n) { return std::max(n, 0); })
    , m_workingThread(new QThread)
{
    Q_ASSERT(!m_instance); // only one instance is allowed
    m_instance = this;

    if (isRemoteMode())
    {
        initRemoteSession();
        return;
    }

    m_confFileStorage = new AsyncFileStorage(specialFolderLocation(SpecialFolder::Config) / Path(CONF_FOLDER_NAME));
    m_confFileStorage->moveToThread(m_workingThread.get());
    connect(m_workingThread.get(), &QThread::finished, m_confFileStorage, &AsyncFileStorage::deleteLater);
    connect(m_confFileStorage, &AsyncFileStorage::failed, this, [](const Path &fileName, const QString &errorString)
    {
        LogMsg(tr("Couldn't save RSS session configuration. File: \"%1\". Error: \"%2\"")
               .arg(fileName.toString(), errorString), Log::WARNING);
    });

    m_dataFileStorage = new AsyncFileStorage(specialFolderLocation(SpecialFolder::Data) / Path(DATA_FOLDER_NAME));
    m_dataFileStorage->moveToThread(m_workingThread.get());
    connect(m_workingThread.get(), &QThread::finished, m_dataFileStorage, &AsyncFileStorage::deleteLater);
    connect(m_dataFileStorage, &AsyncFileStorage::failed, this, [](const Path &fileName, const QString &errorString)
    {
        LogMsg(tr("Couldn't save RSS session data. File: \"%1\". Error: \"%2\"")
               .arg(fileName.toString(), errorString), Log::WARNING);
    });

    m_itemsByPath.insert(u""_s, new Folder); // root folder

    m_workingThread->setObjectName("RSS::Session m_workingThread");
    m_workingThread->start();
    load();

    m_refreshTimer.setSingleShot(true);
    connect(&m_refreshTimer, &QTimer::timeout, this, &Session::refresh);
    if (isProcessingEnabled())
        refresh();

    // Remove legacy/corrupted settings
    // (at least on Windows, QSettings is case-insensitive and it can get
    // confused when asked about settings that differ only in their case)
    auto *settingsStorage = SettingsStorage::instance();
    settingsStorage->removeValue(u"Rss/streamList"_s);
    settingsStorage->removeValue(u"Rss/streamAlias"_s);
    settingsStorage->removeValue(u"Rss/open_folders"_s);
    settingsStorage->removeValue(u"Rss/qt5/splitter_h"_s);
    settingsStorage->removeValue(u"Rss/qt5/splitterMain"_s);
    settingsStorage->removeValue(u"Rss/hosts_cookies"_s);
    settingsStorage->removeValue(u"RSS/streamList"_s);
    settingsStorage->removeValue(u"RSS/streamAlias"_s);
    settingsStorage->removeValue(u"RSS/open_folders"_s);
    settingsStorage->removeValue(u"RSS/qt5/splitter_h"_s);
    settingsStorage->removeValue(u"RSS/qt5/splitterMain"_s);
    settingsStorage->removeValue(u"RSS/hosts_cookies"_s);
    settingsStorage->removeValue(u"Rss/Session/EnableProcessing"_s);
    settingsStorage->removeValue(u"Rss/Session/RefreshInterval"_s);
    settingsStorage->removeValue(u"Rss/Session/MaxArticlesPerFeed"_s);
    settingsStorage->removeValue(u"Rss/AutoDownloader/EnableProcessing"_s);
}

Session::~Session()
{
    qDebug() << "Deleting RSS Session...";

    //store();
    delete m_itemsByPath[u""_s]; // deleting root folder

    qDebug() << "RSS Session deleted.";
}

void Session::initInstance()
{
    if (!m_instance)
        new Session;
}

void Session::freeInstance()
{
    delete m_instance;
}

Session *Session::instance()
{
    return m_instance;
}

bool Session::isRemoteMode()
{
    return !qEnvironmentVariableIsEmpty("QBT_REMOTE_URL");
}

bool Session::isRemote() const
{
    return m_remoteMode;
}

nonstd::expected<Folder *, QString> Session::addFolder(const QString &path)
{
    if (m_remoteMode)
    {
        QUrlQuery form;
        form.addQueryItem(u"path"_s, path);
        RemoteSearchClient::instance()->post(u"/api/v2/rss/addFolder"_s, form);
        refreshRemoteTree();
        auto *folder = qobject_cast<Folder *>(itemByPath(path));
        if (!folder)
            return nonstd::make_unexpected(tr("Folder was not created."));
        return folder;
    }

    const nonstd::expected<Folder *, QString> result = prepareItemDest(path);
    if (!result)
        return nonstd::make_unexpected(result.error());

    auto *destFolder = result.value();
    auto *folder = new Folder(path);
    addItem(folder, destFolder);
    store();
    return folder;
}

nonstd::expected<Feed *, QString> Session::addFeed(const QString &url, const QString &path, const std::chrono::seconds refreshInterval)
{
    if (m_remoteMode)
    {
        QUrlQuery form;
        form.addQueryItem(u"url"_s, url);
        form.addQueryItem(u"path"_s, path);
        form.addQueryItem(u"refreshInterval"_s, QString::number(refreshInterval.count()));
        RemoteSearchClient::instance()->post(u"/api/v2/rss/addFeed"_s, form);
        refreshRemoteTree();
        auto *feed = qobject_cast<Feed *>(itemByPath(path));
        if (!feed)
            return nonstd::make_unexpected(tr("Feed was not created."));
        return feed;
    }

    if (m_feedsByURL.contains(url))
        return nonstd::make_unexpected(tr("RSS feed with given URL already exists: %1.").arg(url));

    const nonstd::expected<Folder *, QString> result = prepareItemDest(path);
    if (!result)
        return nonstd::make_unexpected(result.error());

    auto *destFolder = result.value();
    auto *feed = new Feed(this, generateUID(), url, path, refreshInterval);
    addItem(feed, destFolder);
    store();
    if (isProcessingEnabled())
        refresh();

    return feed;
}

nonstd::expected<void, QString> Session::setFeedURL(const QString &path, const QString &url)
{
    auto *feed = qobject_cast<Feed *>(m_itemsByPath.value(path));
    if (!feed)
        return nonstd::make_unexpected(tr("Feed doesn't exist: %1.").arg(path));

    return setFeedURL(feed, url);
}

nonstd::expected<void, QString> Session::setFeedURL(Feed *feed, const QString &url)
{
    Q_ASSERT(feed);

    if (m_remoteMode)
    {
        QUrlQuery form;
        form.addQueryItem(u"path"_s, feed->path());
        form.addQueryItem(u"url"_s, url);
        RemoteSearchClient::instance()->post(u"/api/v2/rss/setFeedURL"_s, form);
        refreshRemoteTree();
        return {};
    }

    if (url == feed->url())
        return {};

    if (m_feedsByURL.contains(url))
        return nonstd::make_unexpected(tr("RSS feed with given URL already exists: %1.").arg(url));

    m_feedsByURL[url] = m_feedsByURL.take(feed->url());
    feed->setURL(url);
    store();
    if (isProcessingEnabled())
        refreshFeed(feed, std::chrono::system_clock::now());

    return {};
}

nonstd::expected<void, QString> Session::moveItem(const QString &itemPath, const QString &destPath)
{
    if (itemPath.isEmpty())
        return nonstd::make_unexpected(tr("Cannot move root folder."));

    auto *item = m_itemsByPath.value(itemPath);
    if (!item)
        return nonstd::make_unexpected(tr("Item doesn't exist: %1.").arg(itemPath));

    return moveItem(item, destPath);
}

nonstd::expected<void, QString> Session::moveItem(Item *item, const QString &destPath)
{
    Q_ASSERT(item);
    Q_ASSERT(item != rootFolder());

    if (m_remoteMode)
    {
        QUrlQuery form;
        form.addQueryItem(u"itemPath"_s, item->path());
        form.addQueryItem(u"destPath"_s, destPath);
        RemoteSearchClient::instance()->post(u"/api/v2/rss/moveItem"_s, form);
        refreshRemoteTree();
        return {};
    }

    if (item->path() == destPath)
        return {};

    if (auto *folder = static_cast<Folder *>(item)) // if `item` is a `Folder`
    {
        if (destPath.startsWith(folder->path() + Item::PathSeparator))
            return nonstd::make_unexpected(tr("Can't move a folder into itself or its subfolders."));
    }

    const nonstd::expected<Folder *, QString> result = prepareItemDest(destPath);
    if (!result)
        return nonstd::make_unexpected(result.error());

    auto *destFolder = result.value();
    auto *srcFolder = static_cast<Folder *>(m_itemsByPath.value(Item::parentPath(item->path())));
    if (srcFolder != destFolder)
    {
        srcFolder->removeItem(item);
        destFolder->addItem(item);
    }
    m_itemsByPath.insert(destPath, m_itemsByPath.take(item->path()));
    item->setPath(destPath);
    store();
    return {};
}

nonstd::expected<void, QString> Session::removeItem(const QString &itemPath)
{
    if (m_remoteMode)
    {
        if (itemPath.isEmpty())
            return nonstd::make_unexpected(tr("Cannot delete root folder."));
        QUrlQuery form;
        form.addQueryItem(u"path"_s, itemPath);
        RemoteSearchClient::instance()->post(u"/api/v2/rss/removeItem"_s, form);
        if (Item *item = m_itemsByPath.value(itemPath))
            removeRemoteItem(item);
        return {};
    }

    if (itemPath.isEmpty())
        return nonstd::make_unexpected(tr("Cannot delete root folder."));

    auto *item = m_itemsByPath.value(itemPath);
    if (!item)
        return nonstd::make_unexpected(tr("Item doesn't exist: %1.").arg(itemPath));

    emit itemAboutToBeRemoved(item);
    item->cleanup();

    auto *folder = static_cast<Folder *>(m_itemsByPath.value(Item::parentPath(item->path())));
    folder->removeItem(item);
    delete item;
    store();
    return {};
}

QList<Item *> Session::items() const
{
    return m_itemsByPath.values();
}

Item *Session::itemByPath(const QString &path) const
{
    return m_itemsByPath.value(path);
}

void Session::load()
{
    const int fileMaxSize = 10 * 1024 * 1024;
    const Path path = m_confFileStorage->storageDir() / Path(FEEDS_FILE_NAME);

    const auto readResult = Utils::IO::readFile(path, fileMaxSize);
    if (!readResult)
    {
        if (readResult.error().status == Utils::IO::ReadError::NotExist)
        {
            loadLegacy();
            store(); // convert to new format
            return;
        }

        LogMsg(tr("Failed to read RSS session data. %1").arg(readResult.error().message), Log::WARNING);
        return;
    }

    QJsonParseError jsonError;
    const QJsonDocument jsonDoc = QJsonDocument::fromJson(readResult.value(), &jsonError);
    if (jsonError.error != QJsonParseError::NoError)
    {
        LogMsg(tr("Failed to parse RSS session data. File: \"%1\". Error: \"%2\"")
            .arg(path.toString(), jsonError.errorString()), Log::WARNING);
        return;
    }

    if (!jsonDoc.isObject())
    {
        LogMsg(tr("Failed to load RSS session data. File: \"%1\". Error: \"Invalid data format.\"")
            .arg(path.toString()), Log::WARNING);
        return;
    }

    if (loadFolder(jsonDoc.object(), rootFolder()))
        store(); // convert to updated format
}

bool Session::loadFolder(const QJsonObject &jsonObj, Folder *folder)
{
    bool updated = false;
    for (const QString &key : asConst(jsonObj.keys()))
    {
        const QJsonValue val {jsonObj[key]};
        if (val.isString())
        {
            // previous format (reduced form) doesn't contain UID
            QString url = val.toString();
            if (url.isEmpty())
                url = key;
            addFeedToFolder(generateUID(), url, key, folder, 0s);
            updated = true;
        }
        else if (val.isObject())
        {
            const QJsonObject valObj {val.toObject()};
            if (valObj.contains(u"url"))
            {
                if (!valObj[u"url"].isString())
                {
                    LogMsg(tr("Couldn't load RSS feed. Feed: \"%1\". Reason: URL is required.")
                           .arg(u"%1\\%2"_s.arg(folder->path(), key)), Log::WARNING);
                    continue;
                }

                QUuid uid;
                if (valObj.contains(u"uid"))
                {
                    uid = QUuid {valObj[u"uid"].toString()};
                    if (uid.isNull())
                    {
                        LogMsg(tr("Couldn't load RSS feed. Feed: \"%1\". Reason: UID is invalid.")
                               .arg(u"%1\\%2"_s.arg(folder->path(), key)), Log::WARNING);
                        continue;
                    }

                    if (m_feedsByUID.contains(uid))
                    {
                        LogMsg(tr("Duplicate RSS feed found. UID: \"%1\". Error: Configuration seems to be corrupted.")
                               .arg(uid.toString()), Log::WARNING);
                        continue;
                    }
                }
                else
                {
                    // previous format doesn't contain UID
                    uid = generateUID();
                    updated = true;
                }

                const auto refreshInterval = std::chrono::seconds(valObj[u"refreshInterval"].toInteger());

                addFeedToFolder(uid, valObj[u"url"].toString(), key, folder, refreshInterval);
            }
            else
            {
                if (loadFolder(valObj, addSubfolder(key, folder)))
                    updated = true;
            }
        }
        else
        {
            LogMsg(tr("Couldn't load RSS item. Item: \"%1\". Invalid data format.")
                   .arg(u"%1\\%2"_s.arg(folder->path(), key)), Log::WARNING);
        }
    }

    return updated;
}

void Session::loadLegacy()
{
    const auto legacyFeedPaths = SettingsStorage::instance()->loadValue<QStringList>(u"Rss/streamList"_s);
    const auto feedAliases = SettingsStorage::instance()->loadValue<QStringList>(u"Rss/streamAlias"_s);
    if (legacyFeedPaths.size() != feedAliases.size())
    {
        LogMsg(tr("Corrupted RSS list, not loading it."), Log::WARNING);
        return;
    }

    uint i = 0;
    for (QString legacyPath : legacyFeedPaths)
    {
        if (legacyPath.startsWith(Item::PathSeparator))
        {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
            legacyPath.slice(1);
#else
            legacyPath.remove(0, 1);
#endif
        }
        const QString parentFolderPath = Item::parentPath(legacyPath);
        const QString feedUrl = Item::relativeName(legacyPath);

        for (const QString &folderPath : asConst(Item::expandPath(parentFolderPath)))
        {
            if (const auto result = addFolder(folderPath); !result)
                LogMsg(tr("Failed to add RSS folder item. Reason: \"%1\"").arg(result.error()), Log::WARNING);
        }

        const QString feedPath = feedAliases[i].isEmpty()
                ? legacyPath
                : Item::joinPath(parentFolderPath, feedAliases[i]);
        if (const auto result = addFeed(feedUrl, feedPath); !result)
            LogMsg(tr("Failed to add RSS feed item. Reason: \"%1\"").arg(result.error()), Log::WARNING);
        ++i;
    }
}

void Session::store()
{
    m_confFileStorage->store(Path(FEEDS_FILE_NAME)
            , QJsonDocument(rootFolder()->toJsonValue().toObject()).toJson());
}

nonstd::expected<Folder *, QString> Session::prepareItemDest(const QString &path)
{
    if (!Item::isValidPath(path))
        return nonstd::make_unexpected(tr("Incorrect RSS Item path: %1.").arg(path));

    if (m_itemsByPath.contains(path))
        return nonstd::make_unexpected(tr("RSS item with given path already exists: %1.").arg(path));

    const QString destFolderPath = Item::parentPath(path);
    auto *destFolder = qobject_cast<Folder *>(m_itemsByPath.value(destFolderPath));
    if (!destFolder)
        return nonstd::make_unexpected(tr("Parent folder doesn't exist: %1.").arg(destFolderPath));

    return destFolder;
}

Folder *Session::addSubfolder(const QString &name, Folder *parentFolder)
{
    auto *folder = new Folder(Item::joinPath(parentFolder->path(), name));
    addItem(folder, parentFolder);
    return folder;
}

Feed *Session::addFeedToFolder(const QUuid &uid, const QString &url, const QString &name, Folder *parentFolder, const std::chrono::seconds refreshInterval)
{
    auto *feed = new Feed(this, uid, url, Item::joinPath(parentFolder->path(), name), refreshInterval);
    addItem(feed, parentFolder);
    return feed;
}

void Session::addItem(Item *item, Folder *destFolder)
{
    if (auto *feed = qobject_cast<Feed *>(item))
    {
        connect(feed, &Feed::titleChanged, this, &Session::handleFeedTitleChanged);
        connect(feed, &Feed::iconLoaded, this, &Session::feedIconLoaded);
        connect(feed, &Feed::stateChanged, this, &Session::feedStateChanged);
        connect(feed, &Feed::urlChanged, this, [this, feed](const QString &oldURL)
        {
            if (feed->name() == oldURL)
            {
                // If feed still use an URL as a name trying to rename it to match new URL...
                std::ignore = moveItem(feed, Item::joinPath(Item::parentPath(feed->path()), feed->url()));
            }

            emit feedURLChanged(feed, oldURL);
        });
        connect(feed, &Feed::refreshIntervalChanged, this, [this, feed](const std::chrono::seconds oldRefreshInterval)
        {
            store();

            std::chrono::system_clock::time_point &nextRefresh = m_refreshTimepoints[feed];
            if (nextRefresh > std::chrono::system_clock::time_point())
                nextRefresh += feed->refreshInterval() - oldRefreshInterval;

            if (isProcessingEnabled())
            {
                const std::chrono::seconds oldEffectiveRefreshInterval = (oldRefreshInterval > 0s)
                        ? oldRefreshInterval : std::chrono::minutes(refreshInterval());
                if (feed->refreshInterval() < oldEffectiveRefreshInterval)
                    refresh();
            }
        });
        m_feedsByUID[feed->uid()] = feed;
        m_feedsByURL[feed->url()] = feed;
        m_refreshTimepoints.emplace(feed, std::chrono::system_clock::time_point());
    }

    connect(item, &Item::pathChanged, this, &Session::itemPathChanged);
    connect(item, &Item::aboutToBeDestroyed, this, &Session::handleItemAboutToBeDestroyed);
    m_itemsByPath[item->path()] = item;
    destFolder->addItem(item);
    emit itemAdded(item);
}

bool Session::isProcessingEnabled() const
{
    return m_remoteMode ? m_remoteProcessing : static_cast<bool>(m_storeProcessingEnabled);
}

void Session::setProcessingEnabled(const bool enabled)
{
    if (m_remoteMode)
    {
        m_remoteProcessing = enabled;
        saveRemotePref(u"rss_processing_enabled"_s, enabled);
        if (m_remoteTimer)
        {
            if (enabled)
                m_remoteTimer->start();
            else
                m_remoteTimer->stop();
        }
        emit processingStateChanged(enabled);
        return;
    }

    if (m_storeProcessingEnabled != enabled)
    {
        m_storeProcessingEnabled = enabled;
        if (enabled)
            refresh();
        else
            m_refreshTimer.stop();

        emit processingStateChanged(enabled);
    }
}

AsyncFileStorage *Session::confFileStorage() const
{
    return m_confFileStorage;
}

AsyncFileStorage *Session::dataFileStorage() const
{
    return m_dataFileStorage;
}

Folder *Session::rootFolder() const
{
    return static_cast<Folder *>(m_itemsByPath.value(u""_s));
}

QList<Feed *> Session::feeds() const
{
    return m_feedsByURL.values();
}

Feed *Session::feedByURL(const QString &url) const
{
    return m_feedsByURL.value(url);
}

int Session::refreshInterval() const
{
    return m_remoteMode ? m_remoteRefreshInterval : m_storeRefreshInterval;
}

void Session::setRefreshInterval(const int refreshInterval)
{
    if (m_remoteMode)
    {
        m_remoteRefreshInterval = refreshInterval;
        saveRemotePref(u"rss_refresh_interval"_s, refreshInterval);
        if (m_remoteTimer)
            m_remoteTimer->setInterval(std::max(refreshInterval, 1) * 1000);
        return;
    }

    if (m_storeRefreshInterval != refreshInterval)
    {
        m_storeRefreshInterval = refreshInterval;
        m_refreshTimer.start(std::chrono::minutes(m_storeRefreshInterval));
    }
}

std::chrono::seconds Session::fetchDelay() const
{
    return std::chrono::seconds(m_remoteMode ? m_remoteFetchDelay : static_cast<int>(m_storeFetchDelay));
}

void Session::setFetchDelay(const std::chrono::seconds delay)
{
    if (m_remoteMode)
    {
        m_remoteFetchDelay = static_cast<int>(delay.count());
        saveRemotePref(u"rss_fetch_delay"_s, static_cast<qint64>(delay.count()));
        return;
    }

    if (delay == fetchDelay())
        return;
    m_storeFetchDelay = static_cast<qint64>(delay.count());
    rootFolder()->updateFetchDelay();
}

QThread *Session::workingThread() const
{
    return m_workingThread.get();
}

void Session::initRemoteSession()
{
    m_remoteMode = true;
    m_itemsByPath.insert(u""_s, new Folder);
    connect(rootFolder(), &Item::aboutToBeDestroyed, this, &Session::handleItemAboutToBeDestroyed);

    const QJsonDocument doc = RemoteSearchClient::instance()->get(u"/api/v2/app/preferences"_s);
    if (doc.isObject())
    {
        const QJsonObject prefs = doc.object();
        m_remoteRefreshInterval = prefs.value(u"rss_refresh_interval"_s).toInt(30);
        m_remoteMaxArticles = prefs.value(u"rss_max_articles_per_feed"_s).toInt(50);
        m_remoteFetchDelay = prefs.value(u"rss_fetch_delay"_s).toInt(2);
        m_remoteProcessing = prefs.value(u"rss_processing_enabled"_s).toBool(true);
    }

    m_remoteTimer = new QTimer(this);
    m_remoteTimer->setInterval(std::max(m_remoteRefreshInterval, 1) * 1000);
    connect(m_remoteTimer, &QTimer::timeout, this, &Session::refreshRemoteTree);
    m_remoteTimer->start();

    refreshRemoteTree();
}

void Session::refreshRemoteTree()
{
    if (!m_remoteMode)
        return;

    QUrlQuery query;
    query.addQueryItem(u"withData"_s, u"true"_s);
    const QJsonDocument doc = RemoteSearchClient::instance()->get(u"/api/v2/rss/items"_s, query);
    if (!doc.isObject())
        return;

    syncRemoteFolder(rootFolder(), doc.object(), u""_s);
}

void Session::syncRemoteFolder(Folder *folder, const QJsonObject &json, const QString &parentPath)
{
    const QStringList names = json.keys();
    const QList<Item *> currentItems = folder->items();
    for (Item *child : currentItems)
    {
        if (!names.contains(child->name()))
            removeRemoteItem(child);
    }

    for (const QString &name : names)
    {
        const QJsonObject object = json.value(name).toObject();
        const QString path = Item::joinPath(parentPath, name);
        const bool isFeed = object.contains(u"uid"_s) || object.contains(u"url"_s);

        if (isFeed)
        {
            auto *feed = qobject_cast<Feed *>(itemByPath(path));
            if (!feed)
            {
                const QUuid uid {object.value(u"uid"_s).toString()};
                const std::chrono::seconds interval {object.value(u"refreshInterval"_s).toInt()};
                feed = new Feed(this, uid, object.value(u"url"_s).toString(), path, interval);
                addItem(feed, folder);
            }
            feed->setRemoteURL(object.value(u"url"_s).toString());
            feed->setRemoteData(object.value(u"title"_s).toString(), object.value(u"lastBuildDate"_s).toString()
                , object.value(u"hasError"_s).toBool(), object.value(u"isLoading"_s).toBool()
                , object.value(u"articles"_s).toArray());
        }
        else
        {
            auto *subFolder = qobject_cast<Folder *>(itemByPath(path));
            if (!subFolder)
            {
                subFolder = new Folder(path);
                addItem(subFolder, folder);
            }
            syncRemoteFolder(subFolder, object, path);
        }
    }
}

void Session::removeRemoteItem(Item *item)
{
    if (!item)
        return;

    emit itemAboutToBeRemoved(item);
    auto *parent = qobject_cast<Folder *>(m_itemsByPath.value(Item::parentPath(item->path())));
    if (parent && parent->items().contains(item))
        parent->removeItem(item);
    delete item;
}

void Session::saveRemotePref(const QString &key, const QJsonValue &value)
{
    const QJsonObject object {{key, value}};
    QUrlQuery form;
    form.addQueryItem(u"json"_s, QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact)));
    RemoteSearchClient::instance()->post(u"/api/v2/app/setPreferences"_s, form);
}

void Session::handleItemAboutToBeDestroyed(Item *item)
{
    m_itemsByPath.remove(item->path());
    auto *feed = qobject_cast<Feed *>(item);
    if (feed)
    {
        m_feedsByUID.remove(feed->uid());
        m_feedsByURL.remove(feed->url());
        m_refreshTimepoints.remove(feed);
    }
}

void Session::handleFeedTitleChanged(Feed *feed)
{
    if (feed->name() == feed->url())
    {
        // Now we have something better than a URL.
        // Trying to rename feed...
        std::ignore = moveItem(feed, Item::joinPath(Item::parentPath(feed->path()), feed->title()));
    }
}

QUuid Session::generateUID() const
{
    QUuid uid = QUuid::createUuid();
    while (m_feedsByUID.contains(uid))
        uid = QUuid::createUuid();

    return uid;
}

int Session::maxArticlesPerFeed() const
{
    return m_remoteMode ? m_remoteMaxArticles : static_cast<int>(m_storeMaxArticlesPerFeed);
}

void Session::setMaxArticlesPerFeed(const int n)
{
    if (m_remoteMode)
    {
        m_remoteMaxArticles = std::max(n, 0);
        saveRemotePref(u"rss_max_articles_per_feed"_s, m_remoteMaxArticles);
        emit maxArticlesPerFeedChanged(m_remoteMaxArticles);
        return;
    }

    const int maxArticles = std::max(n, 0);
    if (m_storeMaxArticlesPerFeed != maxArticles)
    {
        m_storeMaxArticlesPerFeed = maxArticles;
        emit maxArticlesPerFeedChanged(maxArticles);
    }
}

void Session::refresh()
{
    if (m_remoteMode)
    {
        refreshRemoteTree();
        return;
    }

    if (m_refreshTimepoints.isEmpty())
        return;

    const auto currentTimepoint = std::chrono::system_clock::now();
    std::chrono::seconds nextRefreshInterval = 0s;
    for (auto it = m_refreshTimepoints.begin(); it != m_refreshTimepoints.end(); ++it)
    {
        Feed *feed = it.key();
        std::chrono::system_clock::time_point &timepoint = it.value();

        // Subtract 1 second from feed refresh timepoint to get more wiggle room and not end up with 0 "interval" below
        // because currentTimepoint and timepoint have a difference of nanoseconds (~0 seconds)
        if (currentTimepoint > (timepoint - 1s))
            timepoint = refreshFeed(feed, currentTimepoint);

        const auto interval = std::chrono::duration_cast<std::chrono::seconds>(timepoint - currentTimepoint);
        if ((interval < nextRefreshInterval) || (nextRefreshInterval == 0s))
            nextRefreshInterval = interval;
    }

    m_refreshTimer.start(nextRefreshInterval);
}

std::chrono::system_clock::time_point Session::refreshFeed(Feed *feed, const std::chrono::system_clock::time_point &currentTimepoint)
{
    feed->refresh();
    const std::chrono::seconds feedRefreshInterval = feed->refreshInterval();
    const std::chrono::seconds effectiveRefreshInterval = (feedRefreshInterval > 0s) ? feedRefreshInterval : std::chrono::minutes(refreshInterval());
    return currentTimepoint + effectiveRefreshInterval;
}
