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

#include "remotesession.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>
#include <QUrlQuery>

#include "base/bittorrent/remote/remoteapiclient.h"
#include "base/bittorrent/remote/remotetorrent.h"
#include "base/bittorrent/torrentdescriptor.h"
#include "base/global.h"
#include "base/logger.h"
#include "base/path.h"
#include "base/utils/string.h"

using namespace Qt::Literals::StringLiterals;

namespace BitTorrent
{
    namespace
    {
        constexpr int POLL_INTERVAL = 1500;
        constexpr int RETRY_INTERVAL = 4000;
    }

    RemoteSession::RemoteSession(const QUrl &baseUrl, const QString &username, const QString &password,
        const bool ignoreTlsErrors, QObject *parent)
        : RemoteSessionBase(parent)
        , m_api {new RemoteApiClient(this)}
        , m_pollTimer {new QTimer(this)}
        , m_prefsTimer {new QTimer(this)}
        , m_logTimer {new QTimer(this)}
    {
        m_api->configure(baseUrl, username, password, ignoreTlsErrors);
        m_ignoreTlsErrors = ignoreTlsErrors;
        m_pollTimer->setSingleShot(true);
        connect(m_pollTimer, &QTimer::timeout, this, &RemoteSession::poll);

        m_prefsTimer->setSingleShot(true);
        m_prefsTimer->setInterval(300);
        connect(m_prefsTimer, &QTimer::timeout, this, &RemoteSession::flushPreferences);

        connect(m_logTimer, &QTimer::timeout, this, &RemoteSession::requestLog);

        // Defer until the event loop runs so callers can connect to `restored` first.
        QTimer::singleShot(0, this, &RemoteSession::start);
    }

    void RemoteSession::start()
    {
        m_started = true;
        login();
    }

    void RemoteSession::setWafSession(const QList<QNetworkCookie> &cookies, const QString &userAgent)
    {
        m_api->setCookies(cookies);
        m_api->setUserAgent(userAgent);
        m_wafNotified = false;
        if (m_started)
        {
            m_pollTimer->stop();
            login();
        }
    }

    QUrl RemoteSession::serverUrl() const
    {
        return m_api->baseUrl();
    }

    bool RemoteSession::ignoreTlsErrors() const
    {
        return m_ignoreTlsErrors;
    }

    void RemoteSession::notifyWafRequired()
    {
        if (m_wafNotified)
            return;
        m_wafNotified = true;
        emit wafAuthenticationRequired();
    }

    void RemoteSession::login()
    {
        m_api->login([this](const bool ok, const QString &error)
        {
            if (!ok)
            {
                if (error == RemoteApiClient::loginPortalError())
                    notifyWafRequired();
                qWarning("Remote session login failed: %s", qUtf8Printable(error));
                QTimer::singleShot(RETRY_INTERVAL, this, &RemoteSession::login);
                return;
            }
            m_wafNotified = false;
            loadPreferences();
            m_logTimer->start(3000);
        });
    }

    void RemoteSession::poll()
    {
        QUrlQuery query;
        query.addQueryItem(u"rid"_s, QString::number(m_rid));
        m_api->get(u"/api/v2/sync/maindata"_s, query, [this](const bool ok, const QJsonDocument &doc, const QString &error)
        {
            if (!ok)
            {
                if (error == RemoteApiClient::loginPortalError())
                {
                    notifyWafRequired();
                }
                else if (error == RemoteApiClient::authRequiredError())
                {
                    // Session expired; try to sign in again before resuming polling.
                    login();
                    return;
                }

                qWarning("Remote session sync failed: %s", qUtf8Printable(error));
                m_pollTimer->start(RETRY_INTERVAL);
                return;
            }

            m_wafNotified = false;
            handleMainData(doc.object());
            m_pollTimer->start(POLL_INTERVAL);
        });
    }

    void RemoteSession::handleMainData(const QJsonObject &data)
    {
        const QJsonObject serverState = data.value(u"server_state"_s).toObject();
        if (!serverState.isEmpty())
        {
            m_status.payloadDownloadRate = static_cast<qint64>(serverState.value(u"dl_info_speed"_s).toDouble());
            m_status.payloadUploadRate = static_cast<qint64>(serverState.value(u"up_info_speed"_s).toDouble());
            m_status.downloadRate = m_status.payloadDownloadRate;
            m_status.uploadRate = m_status.payloadUploadRate;
            m_status.totalPayloadDownload = static_cast<qint64>(serverState.value(u"dl_info_data"_s).toDouble());
            m_status.totalPayloadUpload = static_cast<qint64>(serverState.value(u"up_info_data"_s).toDouble());
            m_status.totalDownload = m_status.totalPayloadDownload;
            m_status.totalUpload = m_status.totalPayloadUpload;
            m_status.allTimeDownload = static_cast<qint64>(serverState.value(u"alltime_dl"_s).toDouble());
            m_status.allTimeUpload = static_cast<qint64>(serverState.value(u"alltime_ul"_s).toDouble());
            m_status.dhtNodes = static_cast<qint64>(serverState.value(u"dht_nodes"_s).toDouble());

            const QString connectionStatus = serverState.value(u"connection_status"_s).toString();
            m_listening = (connectionStatus == u"connected"_s) || (connectionStatus == u"firewalled"_s);
            m_status.hasIncomingConnections = m_listening;

            if (serverState.contains(u"save_path"_s))
                m_savePath = serverState.value(u"save_path"_s).toString();
            if (serverState.contains(u"use_alt_speed_limits"_s))
                m_altSpeed = serverState.value(u"use_alt_speed_limits"_s).toBool();
            if (serverState.contains(u"dl_rate_limit"_s))
                m_dlRateLimit = static_cast<int>(serverState.value(u"dl_rate_limit"_s).toDouble());
            if (serverState.contains(u"up_rate_limit"_s))
                m_upRateLimit = static_cast<int>(serverState.value(u"up_rate_limit"_s).toDouble());
            if (serverState.contains(u"last_external_address_v4"_s))
                m_extIPv4 = serverState.value(u"last_external_address_v4"_s).toString();
            if (serverState.contains(u"last_external_address_v6"_s))
                m_extIPv6 = serverState.value(u"last_external_address_v6"_s).toString();
            if (serverState.contains(u"refresh_interval"_s))
                m_refreshInterval = static_cast<int>(serverState.value(u"refresh_interval"_s).toDouble());
            if (serverState.contains(u"free_space_on_disk"_s))
                m_freeDiskSpace = static_cast<qlonglong>(serverState.value(u"free_space_on_disk"_s).toDouble());
        }

        if (data.contains(u"categories"_s))
        {
            const QJsonObject categories = data.value(u"categories"_s).toObject();
            m_categories = categories.keys();
            m_categoryOptions.clear();
            for (auto it = categories.constBegin(); it != categories.constEnd(); ++it)
            {
                const QJsonObject object = it.value().toObject();
                CategoryOptions options;
                options.savePath = Path(object.value(u"savePath"_s).toString());
                const QJsonValue downloadPath = object.value(u"download_path"_s);
                if (downloadPath.isBool())
                    options.downloadPath = {downloadPath.toBool(), {}};
                else if (downloadPath.isString())
                    options.downloadPath = {true, Path(downloadPath.toString())};
                options.shareLimits.ratioLimit = object.value(u"ratio_limit"_s).toDouble(DEFAULT_RATIO_LIMIT);
                options.shareLimits.seedingTimeLimit = object.value(u"seeding_time_limit"_s).toInt(DEFAULT_SEEDING_TIME_LIMIT);
                options.shareLimits.inactiveSeedingTimeLimit = object.value(u"inactive_seeding_time_limit"_s).toInt(DEFAULT_SEEDING_TIME_LIMIT);
                options.shareLimits.action = Utils::String::toEnum<ShareLimitAction>(object.value(u"share_limit_action"_s).toString(), ShareLimitAction::Default);
                options.shareLimits.mode = Utils::String::toEnum<ShareLimitsMode>(object.value(u"share_limits_mode"_s).toString(), ShareLimitsMode::Default);
                m_categoryOptions.insert(it.key(), options);
            }
        }
        if (data.contains(u"tags"_s))
        {
            m_tags = {};
            for (const QJsonValue &tag : data.value(u"tags"_s).toArray())
                m_tags.insert(Tag(tag.toString()));
        }

        if (data.contains(u"torrents_removed"_s))
        {
            for (const QJsonValue &value : data.value(u"torrents_removed"_s).toArray())
            {
                const QString hash = value.toString();
                if (RemoteTorrent *torrent = m_torrents.take(hash))
                {
                    emit torrentAboutToBeRemoved(torrent);
                    torrent->deleteLater();
                }
            }
        }

        QList<Torrent *> newTorrents;
        QList<Torrent *> changedTorrents;
        const QJsonObject torrentsJson = data.value(u"torrents"_s).toObject();
        for (auto it = torrentsJson.constBegin(); it != torrentsJson.constEnd(); ++it)
        {
            const QString hash = it.key();
            const QJsonObject torrentJson = it.value().toObject();
            RemoteTorrent *torrent = m_torrents.value(hash);
            if (!torrent)
            {
                torrent = new RemoteTorrent(this, hash, this);
                m_torrents.insert(hash, torrent);
                torrent->updateFromJson(torrentJson);
                newTorrents.append(torrent);
            }
            else
            {
                torrent->updateFromJson(torrentJson);
                changedTorrents.append(torrent);
            }
        }

        if (data.contains(u"rid"_s))
            m_rid = data.value(u"rid"_s).toInt();

        if (!m_restored)
        {
            m_restored = true;
            emit statsUpdated();
            emit restored();
            return;
        }

        if (!newTorrents.isEmpty())
            emit torrentsLoaded(newTorrents);
        if (!changedTorrents.isEmpty())
            emit torrentsUpdated(changedTorrents);
        emit statsUpdated();
    }

    void RemoteSession::postCommand(const QString &path, const QUrlQuery &form)
    {
        m_api->post(path, form, [path](const bool ok, const QString &error)
        {
            if (!ok)
                qWarning("Remote command '%s' failed: %s", qUtf8Printable(path), qUtf8Printable(error));
        });
    }

    void RemoteSession::getJson(const QString &path, const QUrlQuery &query, const RemoteApiClient::JsonCallback &callback)
    {
        m_api->get(path, query, callback);
    }

    void RemoteSession::requestLog()
    {
        QUrlQuery query;
        query.addQueryItem(u"last_known_id"_s, QString::number(m_logId));
        m_api->get(u"/api/v2/log/main"_s, query, [this](const bool ok, const QJsonDocument &doc, const QString &)
        {
            if (!ok)
                return;

            for (const QJsonValue &value : doc.array())
            {
                const QJsonObject object = value.toObject();
                const int id = object.value(u"id"_s).toInt();
                if (id <= m_logId)
                    continue;

                m_logId = id;
                const Log::MsgType type = static_cast<Log::MsgType>(object.value(u"type"_s).toInt());
                LogMsg(object.value(u"message"_s).toString(), type);
            }
        });

        QUrlQuery peerQuery;
        peerQuery.addQueryItem(u"last_known_id"_s, QString::number(m_peerLogId));
        m_api->get(u"/api/v2/log/peers"_s, peerQuery, [this](const bool ok, const QJsonDocument &doc, const QString &)
        {
            if (!ok || !Logger::instance())
                return;

            for (const QJsonValue &value : doc.array())
            {
                const QJsonObject object = value.toObject();
                const int id = object.value(u"id"_s).toInt();
                if (id <= m_peerLogId)
                    continue;

                m_peerLogId = id;
                Logger::instance()->addPeer(object.value(u"ip"_s).toString()
                    , object.value(u"blocked"_s).toBool()
                    , object.value(u"reason"_s).toString());
            }
        });
    }

    void RemoteSession::banIP(const QString &ip)
    {
        QUrlQuery form;
        form.addQueryItem(u"peers"_s, ip);
        postCommand(u"/api/v2/transfer/banPeers"_s, form);
    }

    QStringList RemoteSession::categories() const { return m_categories; }
    TagSet RemoteSession::tags() const { return m_tags; }
    bool RemoteSession::hasTag(const Tag &tag) const { return m_tags.contains(tag); }

    bool RemoteSession::addCategory(const QString &name, const CategoryOptions &options)
    {
        QUrlQuery form;
        form.addQueryItem(u"category"_s, name);
        if (!options.savePath.isEmpty())
            form.addQueryItem(u"savePath"_s, options.savePath.data());
        postCommand(u"/api/v2/torrents/createCategory"_s, form);
        if (!m_categories.contains(name))
            m_categories.append(name);
        return true;
    }

    bool RemoteSession::removeCategory(const QString &name)
    {
        QUrlQuery form;
        form.addQueryItem(u"categories"_s, name);
        postCommand(u"/api/v2/torrents/removeCategories"_s, form);
        m_categories.removeAll(name);
        return true;
    }

    bool RemoteSession::addTag(const Tag &tag)
    {
        QUrlQuery form;
        form.addQueryItem(u"tags"_s, tag.toString());
        postCommand(u"/api/v2/torrents/createTags"_s, form);
        m_tags.insert(tag);
        return true;
    }

    bool RemoteSession::removeTag(const Tag &tag)
    {
        QUrlQuery form;
        form.addQueryItem(u"tags"_s, tag.toString());
        postCommand(u"/api/v2/torrents/deleteTags"_s, form);
        m_tags.remove(tag);
        return true;
    }

    bool RemoteSession::isRestored() const { return m_restored; }
    bool RemoteSession::isPaused() const { return m_paused; }

    void RemoteSession::pause()
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, u"all"_s);
        postCommand(u"/api/v2/torrents/pause"_s, form);
        m_paused = true;
        emit paused();
    }

    void RemoteSession::resume()
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, u"all"_s);
        postCommand(u"/api/v2/torrents/resume"_s, form);
        m_paused = false;
        emit resumed();
    }

    Torrent *RemoteSession::getTorrent(const TorrentID &id) const
    {
        return m_torrents.value(id.toString());
    }

    Torrent *RemoteSession::findTorrent(const InfoHash &infoHash) const
    {
        for (RemoteTorrent *torrent : m_torrents)
        {
            if (torrent->infoHash() == infoHash)
                return torrent;
        }
        return nullptr;
    }

    QList<Torrent *> RemoteSession::torrents() const
    {
        QList<Torrent *> result;
        result.reserve(m_torrents.size());
        for (RemoteTorrent *torrent : m_torrents)
            result.append(torrent);
        return result;
    }

    qsizetype RemoteSession::torrentsCount() const { return m_torrents.size(); }
    const SessionStatus &RemoteSession::status() const { return m_status; }
    bool RemoteSession::isListening() const { return m_listening; }

    bool RemoteSession::removeTorrent(const TorrentID &id, const TorrentRemoveOption deleteOption)
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, id.toString());
        form.addQueryItem(u"deleteFiles"_s, (deleteOption == TorrentRemoveOption::RemoveContent) ? u"true"_s : u"false"_s);
        postCommand(u"/api/v2/torrents/delete"_s, form);
        return true;
    }

    bool RemoteSession::addTorrent(const TorrentDescriptor &torrentDescr, const AddTorrentParams &params)
    {
        QUrlQuery form;
        if (!params.savePath.isEmpty())
            form.addQueryItem(u"savepath"_s, params.savePath.data());
        if (!params.downloadPath.isEmpty())
            form.addQueryItem(u"downloadPath"_s, params.downloadPath.data());
        if (params.useDownloadPath.has_value())
            form.addQueryItem(u"useDownloadPath"_s, *params.useDownloadPath ? u"true"_s : u"false"_s);
        if (params.useAutoTMM.has_value())
            form.addQueryItem(u"autoTMM"_s, *params.useAutoTMM ? u"true"_s : u"false"_s);
        if (!params.category.isEmpty())
            form.addQueryItem(u"category"_s, params.category);
        if (!params.tags.isEmpty())
        {
            QStringList tags;
            for (const Tag &tag : params.tags)
                tags.append(tag.toString());
            form.addQueryItem(u"tags"_s, tags.join(u','));
        }
        if (params.sequential)
            form.addQueryItem(u"sequentialDownload"_s, u"true"_s);
        if (params.firstLastPiecePriority)
            form.addQueryItem(u"firstLastPiecePrio"_s, u"true"_s);
        if (params.addForced)
            form.addQueryItem(u"forced"_s, u"true"_s);
        if (params.addToQueueTop.has_value())
            form.addQueryItem(u"addToTopOfQueue"_s, *params.addToQueueTop ? u"true"_s : u"false"_s);
        if (params.addStopped.has_value())
        {
            const QString stopped = *params.addStopped ? u"true"_s : u"false"_s;
            form.addQueryItem(u"stopped"_s, stopped);
            // Compatibility with servers predating the `stopped` parameter.
            form.addQueryItem(u"paused"_s, stopped);
        }
        if (params.uploadLimit >= 0)
            form.addQueryItem(u"upLimit"_s, QString::number(params.uploadLimit));
        if (params.downloadLimit >= 0)
            form.addQueryItem(u"dlLimit"_s, QString::number(params.downloadLimit));
        if (params.contentLayout.has_value())
            form.addQueryItem(u"contentLayout"_s, Utils::String::fromEnum(*params.contentLayout));
        if (params.stopCondition.has_value())
            form.addQueryItem(u"stopCondition"_s, Utils::String::fromEnum(*params.stopCondition));
        if (!params.name.isEmpty())
            form.addQueryItem(u"rename"_s, params.name);
        form.addQueryItem(u"ratioLimit"_s, QString::number(params.shareLimits.ratioLimit));
        form.addQueryItem(u"seedingTimeLimit"_s, QString::number(params.shareLimits.seedingTimeLimit));
        form.addQueryItem(u"inactiveSeedingTimeLimit"_s, QString::number(params.shareLimits.inactiveSeedingTimeLimit));
        form.addQueryItem(u"shareLimitsMode"_s, Utils::String::fromEnum(params.shareLimits.mode));
        form.addQueryItem(u"shareLimitAction"_s, Utils::String::fromEnum(params.shareLimits.action));

        const auto callback = [](const bool ok, const QString &error)
        {
            if (!ok)
                qWarning("Remote add-torrent failed: %s", qUtf8Printable(error));
        };

        if (torrentDescr.info())
        {
            const auto content = torrentDescr.saveToBuffer();
            if (!content)
                return false;
            const QString fileName = params.name.isEmpty() ? u"upload.torrent"_s : (params.name + u".torrent"_s);
            m_api->postFile(u"/api/v2/torrents/add"_s, form, fileName, content.value(), callback);
        }
        else
        {
            const QString source = torrentDescr.source();
            if (source.isEmpty())
                return false;
            form.addQueryItem(u"urls"_s, source);
            if (!params.filePriorities.isEmpty())
            {
                QStringList priorities;
                for (const DownloadPriority priority : params.filePriorities)
                    priorities.append(QString::number(static_cast<int>(priority)));
                form.addQueryItem(u"filePriorities"_s, priorities.join(u','));
            }
            m_api->post(u"/api/v2/torrents/add"_s, form, callback);
        }
        return true;
    }

    void RemoteSession::sendQueueCommand(const QString &path, const QList<TorrentID> &ids)
    {
        if (ids.isEmpty())
            return;

        QStringList hashes;
        hashes.reserve(ids.size());
        for (const TorrentID &id : ids)
            hashes.append(id.toString());

        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, hashes.join(u'|'));
        postCommand(path, form);
    }

    void RemoteSession::increaseTorrentsQueuePos(const QList<TorrentID> &ids)
    {
        sendQueueCommand(u"/api/v2/torrents/increasePrio"_s, ids);
    }

    void RemoteSession::decreaseTorrentsQueuePos(const QList<TorrentID> &ids)
    {
        sendQueueCommand(u"/api/v2/torrents/decreasePrio"_s, ids);
    }

    void RemoteSession::topTorrentsQueuePos(const QList<TorrentID> &ids)
    {
        sendQueueCommand(u"/api/v2/torrents/topPrio"_s, ids);
    }

    void RemoteSession::bottomTorrentsQueuePos(const QList<TorrentID> &ids)
    {
        sendQueueCommand(u"/api/v2/torrents/bottomPrio"_s, ids);
    }

    bool RemoteSession::isKnownTorrent(const InfoHash &infoHash) const
    {
        return findTorrent(infoHash) != nullptr;
    }

    void RemoteSession::reannounceToAllTrackers() const
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, u"all"_s);
        const_cast<RemoteSession *>(this)->postCommand(u"/api/v2/torrents/reannounce"_s, form);
    }

    qlonglong RemoteSession::freeDiskSpace() const { return m_freeDiskSpace; }
    QString RemoteSession::lastExternalIPv4Address() const { return m_extIPv4; }
    QString RemoteSession::lastExternalIPv6Address() const { return m_extIPv6; }

    CategoryOptions RemoteSession::categoryOptions(const QString &categoryName) const
    {
        return m_categoryOptions.value(categoryName);
    }

    bool RemoteSession::setCategoryOptions(const QString &categoryName, const CategoryOptions &options)
    {
        bool isNew = false;
        if (!m_categories.contains(categoryName))
        {
            QUrlQuery createForm;
            createForm.addQueryItem(u"category"_s, categoryName);
            createForm.addQueryItem(u"savePath"_s, options.savePath.data());
            postCommand(u"/api/v2/torrents/createCategory"_s, createForm);
            m_categories.append(categoryName);
            isNew = true;
        }

        QUrlQuery form;
        form.addQueryItem(u"category"_s, categoryName);
        form.addQueryItem(u"savePath"_s, options.savePath.data());
        if (options.downloadPath.has_value())
        {
            form.addQueryItem(u"downloadPathEnabled"_s, options.downloadPath->enabled ? u"true"_s : u"false"_s);
            if (options.downloadPath->enabled)
                form.addQueryItem(u"downloadPath"_s, options.downloadPath->path.data());
        }
        else
        {
            form.addQueryItem(u"downloadPathEnabled"_s, QString());
        }
        form.addQueryItem(u"ratioLimit"_s, QString::number(options.shareLimits.ratioLimit));
        form.addQueryItem(u"seedingTimeLimit"_s, QString::number(options.shareLimits.seedingTimeLimit));
        form.addQueryItem(u"inactiveSeedingTimeLimit"_s, QString::number(options.shareLimits.inactiveSeedingTimeLimit));
        form.addQueryItem(u"shareLimitsMode"_s, Utils::String::fromEnum(options.shareLimits.mode));
        form.addQueryItem(u"shareLimitAction"_s, Utils::String::fromEnum(options.shareLimits.action));
        if (!isNew)
            postCommand(u"/api/v2/torrents/editCategory"_s, form);

        m_categoryOptions.insert(categoryName, options);
        return true;
    }

    Path RemoteSession::categorySavePath(const QString &categoryName) const
    {
        return categorySavePath(categoryName, categoryOptions(categoryName));
    }

    Path RemoteSession::categorySavePath(const QString &categoryName, const CategoryOptions &options) const
    {
        Q_UNUSED(categoryName);
        return options.savePath.isEmpty() ? savePath() : options.savePath;
    }

    Path RemoteSession::categoryDownloadPath(const QString &categoryName) const
    {
        return categoryDownloadPath(categoryName, categoryOptions(categoryName));
    }

    Path RemoteSession::categoryDownloadPath(const QString &categoryName, const CategoryOptions &options) const
    {
        if (options.downloadPath.has_value() && options.downloadPath->enabled && !options.downloadPath->path.isEmpty())
            return options.downloadPath->path;
        return categorySavePath(categoryName, options);
    }

    ShareLimits RemoteSession::categoryShareLimits(const QString &categoryName) const
    {
        return categoryOptions(categoryName).shareLimits;
    }

    Path RemoteSession::suggestedSavePath(const QString &categoryName, const std::optional<bool> useAutoTMM) const
    {
        if (useAutoTMM.has_value() && !*useAutoTMM)
            return savePath();
        const Path path = categorySavePath(categoryName);
        return path.isEmpty() ? savePath() : path;
    }

    Path RemoteSession::suggestedDownloadPath(const QString &categoryName, const std::optional<bool> useAutoTMM) const
    {
        if (useAutoTMM.has_value() && !*useAutoTMM)
            return downloadPath();
        const Path path = categoryDownloadPath(categoryName);
        return path.isEmpty() ? downloadPath() : path;
    }

    void RemoteSession::applyFilenameFilter(const PathList &files, QList<DownloadPriority> &priorities)
    {
        // Filename filtering is applied by the remote server.
        Q_UNUSED(files);
        Q_UNUSED(priorities);
    }

    bool RemoteSession::cancelDownloadMetadata(const TorrentID &id)
    {
        Q_UNUSED(id);
        return false;
    }
}
