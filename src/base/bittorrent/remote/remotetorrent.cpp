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

#include "remotetorrent.h"

#include <QBitArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QPromise>
#include <QUrl>
#include <QUrlQuery>

#include <libtorrent/address.hpp>
#include <libtorrent/error_code.hpp>
#include <libtorrent/peer_info.hpp>
#include <libtorrent/socket.hpp>

#include "base/bittorrent/remote/remotesession.h"
#include "base/bittorrent/torrentinfo.h"
#include "base/global.h"
#include "base/path.h"
#include "base/utils/string.h"

using namespace Qt::Literals::StringLiterals;

namespace BitTorrent
{
    namespace
    {
        qlonglong jsonInt(const QJsonObject &json, const QString &key)
        {
            return static_cast<qlonglong>(json.value(key).toDouble());
        }

        QString jsonString(const QJsonObject &json, const QString &key)
        {
            return json.value(key).toString();
        }

        TorrentState stateFromString(const QString &state)
        {
            static const QHash<QString, TorrentState> states {
                {u"error"_s, TorrentState::Error},
                {u"missingFiles"_s, TorrentState::MissingFiles},
                {u"uploading"_s, TorrentState::Uploading},
                {u"pausedUP"_s, TorrentState::StoppedUploading},
                {u"stoppedUP"_s, TorrentState::StoppedUploading},
                {u"queuedUP"_s, TorrentState::QueuedUploading},
                {u"stalledUP"_s, TorrentState::StalledUploading},
                {u"checkingUP"_s, TorrentState::CheckingUploading},
                {u"forcedUP"_s, TorrentState::ForcedUploading},
                {u"allocating"_s, TorrentState::Downloading},
                {u"downloading"_s, TorrentState::Downloading},
                {u"metaDL"_s, TorrentState::DownloadingMetadata},
                {u"forcedMetaDL"_s, TorrentState::ForcedDownloadingMetadata},
                {u"pausedDL"_s, TorrentState::StoppedDownloading},
                {u"stoppedDL"_s, TorrentState::StoppedDownloading},
                {u"queuedDL"_s, TorrentState::QueuedDownloading},
                {u"stalledDL"_s, TorrentState::StalledDownloading},
                {u"checkingDL"_s, TorrentState::CheckingDownloading},
                {u"forcedDL"_s, TorrentState::ForcedDownloading},
                {u"checkingResumeData"_s, TorrentState::CheckingResumeData},
                {u"moving"_s, TorrentState::Moving}
            };
            return states.value(state, TorrentState::Unknown);
        }
    }

    RemoteTorrent::RemoteTorrent(RemoteSession *session, const QString &hash, QObject *parent)
        : RemoteTorrentBase(parent)
        , m_session(session)
        , m_hash(hash)
    {
        SHA1Hash v1;
        SHA256Hash v2;
        if (hash.size() == 40)
            v1 = SHA1Hash::fromString(hash);
        else if (hash.size() == 64)
            v2 = SHA256Hash::fromString(hash);
        m_infoHash = InfoHash(v1, v2);
        requestDetails();
    }

    QString RemoteTorrent::hash() const
    {
        return m_hash;
    }

    void RemoteTorrent::updateFromJson(const QJsonObject &json)
    {
        if (json.contains(u"name"_s))
            m_name = jsonString(json, u"name"_s);
        if (json.contains(u"category"_s))
            m_category = jsonString(json, u"category"_s);
        if (json.contains(u"tags"_s))
        {
            m_tags.clear();
            for (const QJsonValue &tag : json.value(u"tags"_s).toArray())
                m_tags.append(tag.toString());
        }
        if (json.contains(u"save_path"_s))
            m_savePath = jsonString(json, u"save_path"_s);
        if (json.contains(u"download_path"_s) && !jsonString(json, u"download_path"_s).isEmpty())
            m_downloadPath = jsonString(json, u"download_path"_s);
        if (json.contains(u"tracker"_s))
            m_tracker = jsonString(json, u"tracker"_s);
        if (json.contains(u"state"_s))
            m_state = stateFromString(jsonString(json, u"state"_s));
        if (json.contains(u"error"_s))
            m_error = jsonString(json, u"error"_s);
        if (json.contains(u"progress"_s))
            m_progress = json.value(u"progress"_s).toDouble();
        if (json.contains(u"ratio"_s))
            m_ratio = json.value(u"ratio"_s).toDouble();
        if (json.contains(u"popularity"_s))
            m_popularity = json.value(u"popularity"_s).toDouble();
        if (json.contains(u"availability"_s))
            m_distributedCopies = json.value(u"availability"_s).toDouble();
        if (json.contains(u"total_size"_s))
            m_totalSize = jsonInt(json, u"total_size"_s);
        if (json.contains(u"size"_s))
            m_totalSize = jsonInt(json, u"size"_s);
        if (json.contains(u"completed"_s))
            m_completedSize = jsonInt(json, u"completed"_s);
        if (json.contains(u"amount_left"_s))
            m_amountLeft = jsonInt(json, u"amount_left"_s);
        if (json.contains(u"wanted_size"_s))
            m_wantedSize = jsonInt(json, u"wanted_size"_s);
        if (json.contains(u"downloaded"_s))
            m_totalDownload = jsonInt(json, u"downloaded"_s);
        if (json.contains(u"uploaded"_s))
            m_totalUpload = jsonInt(json, u"uploaded"_s);
        if (json.contains(u"dlspeed"_s))
            m_dlSpeed = jsonInt(json, u"dlspeed"_s);
        if (json.contains(u"upspeed"_s))
            m_upSpeed = jsonInt(json, u"upspeed"_s);
        if (json.contains(u"eta"_s))
            m_eta = jsonInt(json, u"eta"_s);
        if (json.contains(u"added_on"_s))
            m_addedTime = jsonInt(json, u"added_on"_s);
        if (json.contains(u"completion_on"_s))
            m_completedTime = jsonInt(json, u"completion_on"_s);
        if (json.contains(u"time_active"_s))
            m_activeTime = jsonInt(json, u"time_active"_s);
        if (json.contains(u"num_seeds"_s))
            m_seeds = static_cast<int>(jsonInt(json, u"num_seeds"_s));
        if (json.contains(u"num_complete"_s))
            m_seedsTotal = static_cast<int>(jsonInt(json, u"num_complete"_s));
        if (json.contains(u"num_leechs"_s))
            m_leechs = static_cast<int>(jsonInt(json, u"num_leechs"_s));
        if (json.contains(u"num_incomplete"_s))
            m_leechsTotal = static_cast<int>(jsonInt(json, u"num_incomplete"_s));
        if (json.contains(u"dl_limit"_s))
            m_dlLimit = static_cast<int>(jsonInt(json, u"dl_limit"_s));
        if (json.contains(u"up_limit"_s))
            m_upLimit = static_cast<int>(jsonInt(json, u"up_limit"_s));
        if (json.contains(u"priority"_s))
            m_queuePosition = static_cast<int>(jsonInt(json, u"priority"_s));
        if (json.contains(u"ratio_limit"_s))
            m_shareLimits.ratioLimit = json.value(u"ratio_limit"_s).toDouble();
        if (json.contains(u"seeding_time_limit"_s))
            m_shareLimits.seedingTimeLimit = static_cast<int>(jsonInt(json, u"seeding_time_limit"_s));
        if (json.contains(u"inactive_seeding_time_limit"_s))
            m_shareLimits.inactiveSeedingTimeLimit = static_cast<int>(jsonInt(json, u"inactive_seeding_time_limit"_s));
        if (json.contains(u"next_announce"_s))
            m_nextAnnounce = QDateTime::currentSecsSinceEpoch() + jsonInt(json, u"next_announce"_s);
        if (json.contains(u"private"_s))
            m_private = json.value(u"private"_s).toBool();
        if (json.contains(u"seq_dl"_s))
            m_sequential = json.value(u"seq_dl"_s).toBool();
        if (json.contains(u"f_l_piece_prio"_s))
            m_firstLastPiece = json.value(u"f_l_piece_prio"_s).toBool();
        if (json.contains(u"super_seeding"_s))
            m_superSeeding = json.value(u"super_seeding"_s).toBool();
        if (json.contains(u"auto_tmm"_s))
            m_autoTmm = json.value(u"auto_tmm"_s).toBool();
    }

    Session *RemoteTorrent::session() const { return m_session; }
    InfoHash RemoteTorrent::infoHash() const { return m_infoHash; }
    QString RemoteTorrent::name() const { return m_name; }
    QDateTime RemoteTorrent::creationDate() const { return m_creationDate; }
    QString RemoteTorrent::creator() const { return m_creator; }
    QString RemoteTorrent::comment() const { return m_comment; }
    bool RemoteTorrent::isPrivate() const { return m_private; }
    qlonglong RemoteTorrent::totalSize() const { return m_totalSize; }
    qlonglong RemoteTorrent::wantedSize() const { return (m_wantedSize > 0) ? m_wantedSize : m_totalSize; }
    qlonglong RemoteTorrent::completedSize() const { return m_completedSize; }
    qlonglong RemoteTorrent::wastedSize() const { return m_wastedSize; }
    QString RemoteTorrent::currentTracker() const { return m_tracker; }
    Path RemoteTorrent::savePath() const { return Path(m_savePath); }
    Path RemoteTorrent::downloadPath() const { return Path(m_downloadPath.isEmpty() ? m_savePath : m_downloadPath); }
    Path RemoteTorrent::contentPath() const { return Path(m_savePath); }
    QString RemoteTorrent::category() const { return m_category; }

    bool RemoteTorrent::belongsToCategory(const QString &category) const
    {
        return m_category == category
            || m_category.startsWith(category + u'/');
    }

    bool RemoteTorrent::setCategory(const QString &category)
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, m_hash);
        form.addQueryItem(u"category"_s, category);
        m_session->postCommand(u"/api/v2/torrents/setCategory"_s, form);
        m_category = category;
        return true;
    }

    void RemoteTorrent::setName(const QString &name)
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, m_hash);
        form.addQueryItem(u"name"_s, name);
        m_session->postCommand(u"/api/v2/torrents/rename"_s, form);
        m_name = name;
    }

    TagSet RemoteTorrent::tags() const
    {
        TagSet result;
        for (const QString &tag : m_tags)
            result.insert(Tag(tag));
        return result;
    }

    bool RemoteTorrent::hasTag(const Tag &tag) const { return m_tags.contains(tag.toString()); }

    bool RemoteTorrent::addTag(const Tag &tag)
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, m_hash);
        form.addQueryItem(u"tags"_s, tag.toString());
        m_session->postCommand(u"/api/v2/torrents/addTags"_s, form);
        if (!m_tags.contains(tag.toString()))
            m_tags.append(tag.toString());
        return true;
    }

    bool RemoteTorrent::removeTag(const Tag &tag)
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, m_hash);
        form.addQueryItem(u"tags"_s, tag.toString());
        m_session->postCommand(u"/api/v2/torrents/removeTags"_s, form);
        m_tags.removeAll(tag.toString());
        return true;
    }

    void RemoteTorrent::clearTags()
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, m_hash);
        m_session->postCommand(u"/api/v2/torrents/removeTags"_s, form);
        m_tags.clear();
    }

    qreal RemoteTorrent::progress() const { return m_progress; }
    QDateTime RemoteTorrent::addedTime() const { return QDateTime::fromSecsSinceEpoch(m_addedTime); }
    QDateTime RemoteTorrent::completedTime() const { return (m_completedTime > 0) ? QDateTime::fromSecsSinceEpoch(m_completedTime) : QDateTime(); }
    QDateTime RemoteTorrent::lastSeenComplete() const { return {}; }
    qlonglong RemoteTorrent::activeTime() const { return m_activeTime; }
    qlonglong RemoteTorrent::finishedTime() const { return 0; }
    qlonglong RemoteTorrent::timeSinceUpload() const { return 0; }
    qlonglong RemoteTorrent::timeSinceDownload() const { return 0; }
    qlonglong RemoteTorrent::timeSinceActivity() const { return 0; }
    const ShareLimits &RemoteTorrent::shareLimits() const { return m_shareLimits; }
    void RemoteTorrent::setShareLimits(ShareLimits shareLimits)
    {
        m_shareLimits = shareLimits;
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, m_hash);
        form.addQueryItem(u"ratioLimit"_s, QString::number(shareLimits.ratioLimit));
        form.addQueryItem(u"seedingTimeLimit"_s, QString::number(shareLimits.seedingTimeLimit));
        form.addQueryItem(u"inactiveSeedingTimeLimit"_s, QString::number(shareLimits.inactiveSeedingTimeLimit));
        form.addQueryItem(u"shareLimitsMode"_s, Utils::String::fromEnum(shareLimits.mode));
        form.addQueryItem(u"shareLimitAction"_s, Utils::String::fromEnum(shareLimits.action));
        m_session->postCommand(u"/api/v2/torrents/setShareLimits"_s, form);
    }
    ShareLimits RemoteTorrent::effectiveShareLimits() const { return m_shareLimits; }

    bool RemoteTorrent::hasMetadata() const { return true; }
    bool RemoteTorrent::isFinished() const { return (m_progress >= 1) && !isActive(); }
    bool RemoteTorrent::isStopped() const { return (m_state == TorrentState::StoppedDownloading) || (m_state == TorrentState::StoppedUploading); }
    bool RemoteTorrent::isQueued() const { return (m_state == TorrentState::QueuedDownloading) || (m_state == TorrentState::QueuedUploading); }
    bool RemoteTorrent::isForced() const { return (m_state == TorrentState::ForcedDownloading) || (m_state == TorrentState::ForcedUploading) || (m_state == TorrentState::ForcedDownloadingMetadata); }
    bool RemoteTorrent::isChecking() const { return (m_state == TorrentState::CheckingDownloading) || (m_state == TorrentState::CheckingUploading) || (m_state == TorrentState::CheckingResumeData); }
    bool RemoteTorrent::isDownloading() const { return (m_state == TorrentState::Downloading) || (m_state == TorrentState::StalledDownloading) || (m_state == TorrentState::DownloadingMetadata); }
    bool RemoteTorrent::isMoving() const { return m_state == TorrentState::Moving; }
    bool RemoteTorrent::isUploading() const { return (m_state == TorrentState::Uploading) || (m_state == TorrentState::StalledUploading); }
    bool RemoteTorrent::isCompleted() const { return m_progress >= 1; }
    bool RemoteTorrent::isActive() const { return (m_dlSpeed > 0) || (m_upSpeed > 0); }
    bool RemoteTorrent::isInactive() const { return !isActive(); }
    bool RemoteTorrent::isErrored() const { return m_state == TorrentState::Error; }
    bool RemoteTorrent::isSequentialDownload() const { return m_sequential; }
    bool RemoteTorrent::hasFirstLastPiecePriority() const { return m_firstLastPiece; }
    TorrentState RemoteTorrent::state() const { return m_state; }
    bool RemoteTorrent::hasMissingFiles() const { return m_state == TorrentState::MissingFiles; }
    bool RemoteTorrent::hasError() const { return !m_error.isEmpty() || (m_state == TorrentState::Error); }
    int RemoteTorrent::queuePosition() const { return m_queuePosition; }
    QString RemoteTorrent::error() const { return m_error; }
    qlonglong RemoteTorrent::totalDownload() const { return m_totalDownload; }
    qlonglong RemoteTorrent::totalUpload() const { return m_totalUpload; }
    qlonglong RemoteTorrent::eta() const { return m_eta; }
    int RemoteTorrent::seedsCount() const { return m_seeds; }
    int RemoteTorrent::peersCount() const { return m_seeds + m_leechs; }
    int RemoteTorrent::leechsCount() const { return m_leechs; }
    int RemoteTorrent::totalSeedsCount() const { return m_seedsTotal; }
    int RemoteTorrent::totalPeersCount() const { return m_seedsTotal + m_leechsTotal; }
    int RemoteTorrent::totalLeechersCount() const { return m_leechsTotal; }
    int RemoteTorrent::downloadLimit() const { return m_dlLimit; }
    int RemoteTorrent::uploadLimit() const { return m_upLimit; }
    bool RemoteTorrent::superSeeding() const { return m_superSeeding; }
    qreal RemoteTorrent::distributedCopies() const { return m_distributedCopies; }
    qreal RemoteTorrent::realRatio() const { return m_ratio; }
    qreal RemoteTorrent::popularity() const { return m_popularity; }
    int RemoteTorrent::uploadPayloadRate() const { return static_cast<int>(m_upSpeed); }
    int RemoteTorrent::downloadPayloadRate() const { return static_cast<int>(m_dlSpeed); }
    qlonglong RemoteTorrent::totalPayloadUpload() const { return m_totalUpload; }
    qlonglong RemoteTorrent::totalPayloadDownload() const { return m_totalDownload; }
    qlonglong RemoteTorrent::nextAnnounce() const { return m_nextAnnounce; }

    void RemoteTorrent::setSequentialDownload(const bool enable)
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, m_hash);
        form.addQueryItem(u"sequentialDownload"_s, enable ? u"true"_s : u"false"_s);
        m_session->postCommand(u"/api/v2/torrents/toggleSequentialDownload"_s, form);
        m_sequential = enable;
    }

    void RemoteTorrent::setFirstLastPiecePriority(const bool enabled)
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, m_hash);
        form.addQueryItem(u"firstLastPiecePrio"_s, enabled ? u"true"_s : u"false"_s);
        m_session->postCommand(u"/api/v2/torrents/toggleFirstLastPiecePrio"_s, form);
        m_firstLastPiece = enabled;
    }

    void RemoteTorrent::stop()
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, m_hash);
        m_session->postCommand(u"/api/v2/torrents/stop"_s, form);
    }

    void RemoteTorrent::start(const TorrentOperatingMode)
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, m_hash);
        m_session->postCommand(u"/api/v2/torrents/start"_s, form);
    }

    void RemoteTorrent::forceReannounce(const int)
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, m_hash);
        m_session->postCommand(u"/api/v2/torrents/reannounce"_s, form);
    }

    void RemoteTorrent::forceRecheck()
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, m_hash);
        m_session->postCommand(u"/api/v2/torrents/recheck"_s, form);
    }

    void RemoteTorrent::setUploadLimit(const int limit)
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, m_hash);
        form.addQueryItem(u"limit"_s, QString::number(limit));
        m_session->postCommand(u"/api/v2/torrents/setUploadLimit"_s, form);
        m_upLimit = limit;
    }

    void RemoteTorrent::setDownloadLimit(const int limit)
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, m_hash);
        form.addQueryItem(u"limit"_s, QString::number(limit));
        m_session->postCommand(u"/api/v2/torrents/setDownloadLimit"_s, form);
        m_dlLimit = limit;
    }

    void RemoteTorrent::setSuperSeeding(const bool enable)
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, m_hash);
        form.addQueryItem(u"value"_s, enable ? u"true"_s : u"false"_s);
        m_session->postCommand(u"/api/v2/torrents/toggleSuperSeeding"_s, form);
        m_superSeeding = enable;
    }

    void RemoteTorrent::setSavePath(const Path &savePath)
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, m_hash);
        form.addQueryItem(u"location"_s, savePath.data());
        m_session->postCommand(u"/api/v2/torrents/setLocation"_s, form);
        m_savePath = savePath.data();
    }

    void RemoteTorrent::setAutoTMMEnabled(const bool enabled)
    {
        QUrlQuery form;
        form.addQueryItem(u"hashes"_s, m_hash);
        form.addQueryItem(u"enable"_s, enabled ? u"true"_s : u"false"_s);
        m_session->postCommand(u"/api/v2/torrents/setAutoManagement"_s, form);
        m_autoTmm = enabled;
    }

    void RemoteTorrent::setComment(const QString &comment)
    {
        m_comment = comment;
    }

    void RemoteTorrent::requestDetails() const
    {
        if (m_detailsRequested)
            return;
        m_detailsRequested = true;

        QUrlQuery query;
        query.addQueryItem(u"hash"_s, m_hash);

        m_session->getJson(u"/api/v2/torrents/files"_s, query, [this](const bool ok, const QJsonDocument &doc, const QString &)
        {
            if (!ok)
                return;
            m_files.clear();
            for (const QJsonValue &value : doc.array())
            {
                const QJsonObject object = value.toObject();
                m_files.append({object.value(u"name"_s).toString()
                    , static_cast<qlonglong>(object.value(u"size"_s).toDouble())
                    , object.value(u"progress"_s).toDouble()
                    , static_cast<DownloadPriority>(object.value(u"priority"_s).toInt())});
            }
        });

        m_session->getJson(u"/api/v2/torrents/trackers"_s, query, [this](const bool ok, const QJsonDocument &doc, const QString &)
        {
            if (!ok)
                return;
            m_trackers.clear();
            for (const QJsonValue &value : doc.array())
            {
                const QJsonObject object = value.toObject();
                TrackerEntryStatus tracker;
                tracker.url = object.value(u"url"_s).toString();
                tracker.tier = object.value(u"tier"_s).toInt();
                tracker.numPeers = object.value(u"num_peers"_s).toInt(-1);
                tracker.numSeeds = object.value(u"num_seeds"_s).toInt(-1);
                tracker.numLeeches = object.value(u"num_leeches"_s).toInt(-1);
                tracker.numDownloaded = object.value(u"num_downloaded"_s).toInt(-1);
                tracker.message = object.value(u"msg"_s).toString();
                switch (object.value(u"status"_s).toInt())
                {
                case 2:
                    tracker.state = TrackerEndpointState::Working;
                    break;
                case 3:
                    tracker.state = TrackerEndpointState::Working;
                    tracker.isUpdating = true;
                    break;
                case 4:
                    tracker.state = TrackerEndpointState::NotWorking;
                    break;
                case 5:
                    tracker.state = TrackerEndpointState::TrackerError;
                    break;
                case 6:
                    tracker.state = TrackerEndpointState::Unreachable;
                    break;
                default:
                    tracker.state = TrackerEndpointState::NotContacted;
                    break;
                }
                m_trackers.append(tracker);
            }
        });

        m_session->getJson(u"/api/v2/torrents/webseeds"_s, query, [this](const bool ok, const QJsonDocument &doc, const QString &)
        {
            if (!ok)
                return;
            m_urlSeeds.clear();
            for (const QJsonValue &value : doc.array())
                m_urlSeeds.append(QUrl(value.toObject().value(u"url"_s).toString()));
        });

        m_session->getJson(u"/api/v2/torrents/properties"_s, query, [this](const bool ok, const QJsonDocument &doc, const QString &)
        {
            if (!ok)
                return;
            const QJsonObject object = doc.object();
            m_piecesCount = static_cast<qlonglong>(object.value(u"pieces_num"_s).toDouble());
            m_piecesHave = static_cast<qlonglong>(object.value(u"pieces_have"_s).toDouble());
            m_pieceLength = static_cast<qlonglong>(object.value(u"piece_size"_s).toDouble());
            m_wastedSize = static_cast<qlonglong>(object.value(u"total_wasted"_s).toDouble());
            m_connections = object.value(u"nb_connections"_s).toInt();
            m_connectionsLimit = object.value(u"nb_connections_limit"_s).toInt();
            m_creator = object.value(u"created_by"_s).toString();
            m_comment = object.value(u"comment"_s).toString();
            m_private = object.value(u"is_private"_s).toBool() || object.value(u"private"_s).toBool();
            const qlonglong created = static_cast<qlonglong>(object.value(u"creation_date"_s).toDouble());
            if (created > 0)
                m_creationDate = QDateTime::fromSecsSinceEpoch(created);
        });

        m_session->getJson(u"/api/v2/torrents/pieceStates"_s, query, [this](const bool ok, const QJsonDocument &doc, const QString &)
        {
            if (!ok)
                return;
            const QJsonArray states = doc.array();
            m_pieces = QBitArray(states.size());
            m_downloadingPieces = QBitArray(states.size());
            for (qsizetype i = 0; i < states.size(); ++i)
            {
                const int state = states.at(i).toInt();
                if (state == 2)
                    m_pieces.setBit(i);
                else if (state == 1)
                    m_downloadingPieces.setBit(i);
            }
        });

        m_session->getJson(u"/api/v2/torrents/pieceAvailability"_s, query, [this](const bool ok, const QJsonDocument &doc, const QString &)
        {
            if (!ok)
                return;
            m_pieceAvailability.clear();
            for (const QJsonValue &value : doc.array())
                m_pieceAvailability.append(value.toInt());
        });
    }

    void RemoteTorrent::requestPeers() const
    {
        if (m_peersRequested)
            return;
        m_peersRequested = true;

        QUrlQuery query;
        query.addQueryItem(u"hash"_s, m_hash);
        m_session->getJson(u"/api/v2/torrents/peers"_s, query, [this](const bool ok, const QJsonDocument &doc, const QString &)
        {
            m_peersRequested = false;
            if (!ok)
                return;

            m_peers.clear();
            const QJsonObject peers = doc.object().value(u"peers"_s).toObject();
            for (auto it = peers.constBegin(); it != peers.constEnd(); ++it)
            {
                const QJsonObject object = it.value().toObject();
                lt::peer_info info;
                lt::error_code error;
                const auto address = lt::make_address(it.key().toLatin1().constData(), error);
                if (!error)
                    info.set_endpoints(lt::tcp::endpoint(), lt::tcp::endpoint(address, static_cast<unsigned short>(object.value(u"port"_s).toInt())));
                info.client = object.value(u"client"_s).toString().toStdString();
                info.up_speed = object.value(u"up_speed"_s).toInt();
                info.payload_up_speed = info.up_speed;
                info.down_speed = object.value(u"down_speed"_s).toInt();
                info.payload_down_speed = info.down_speed;
                info.total_upload = object.value(u"uploaded"_s).toDouble();
                info.total_download = object.value(u"downloaded"_s).toDouble();
                info.progress = static_cast<float>(object.value(u"progress"_s).toDouble());
                m_peers.append(PeerInfo(info, QBitArray()));
            }
        });
    }

    int RemoteTorrent::filesCount() const
    {
        return m_files.size();
    }

    Path RemoteTorrent::filePath(const int index) const
    {
        return ((index >= 0) && (index < m_files.size())) ? Path(m_files.at(index).name) : Path();
    }

    qlonglong RemoteTorrent::fileSize(const int index) const
    {
        return ((index >= 0) && (index < m_files.size())) ? m_files.at(index).size : 0;
    }

    QList<DownloadPriority> RemoteTorrent::filePriorities() const
    {
        QList<DownloadPriority> priorities;
        priorities.reserve(m_files.size());
        for (const RemoteFile &file : m_files)
            priorities.append(file.priority);
        return priorities;
    }

    QList<qreal> RemoteTorrent::filesProgress() const
    {
        QList<qreal> progress;
        progress.reserve(m_files.size());
        for (const RemoteFile &file : m_files)
            progress.append(file.progress);
        return progress;
    }

    void RemoteTorrent::renameFile(const int index, const Path &newPath)
    {
        if ((index < 0) || (index >= m_files.size()))
            return;

        QUrlQuery form;
        form.addQueryItem(u"hash"_s, m_hash);
        form.addQueryItem(u"oldPath"_s, m_files.at(index).name);
        form.addQueryItem(u"newPath"_s, newPath.data());
        m_session->postCommand(u"/api/v2/torrents/renameFile"_s, form);
        m_files[index].name = newPath.data();
    }

    void RemoteTorrent::prioritizeFiles(const QList<DownloadPriority> &priorities)
    {
        QHash<int, QStringList> groups;
        const int count = qMin<int>(priorities.size(), m_files.size());
        for (int i = 0; i < count; ++i)
        {
            groups[static_cast<int>(priorities.at(i))].append(QString::number(i));
            m_files[i].priority = priorities.at(i);
        }

        for (auto it = groups.constBegin(); it != groups.constEnd(); ++it)
        {
            QUrlQuery form;
            form.addQueryItem(u"hash"_s, m_hash);
            form.addQueryItem(u"id"_s, it.value().join(u'|'));
            form.addQueryItem(u"priority"_s, QString::number(it.key()));
            m_session->postCommand(u"/api/v2/torrents/filePrio"_s, form);
        }
    }

    QList<TrackerEntryStatus> RemoteTorrent::trackers() const
    {
        return m_trackers;
    }

    void RemoteTorrent::addTrackers(QList<TrackerEntry> trackerEntries)
    {
        if (trackerEntries.isEmpty())
            return;

        QStringList urls;
        for (const TrackerEntry &entry : trackerEntries)
        {
            urls.append(entry.url);
            TrackerEntryStatus tracker;
            tracker.url = entry.url;
            tracker.tier = entry.tier;
            m_trackers.append(tracker);
        }

        QUrlQuery form;
        form.addQueryItem(u"hash"_s, m_hash);
        form.addQueryItem(u"urls"_s, urls.join(u'\n'));
        m_session->postCommand(u"/api/v2/torrents/addTrackers"_s, form);
    }

    void RemoteTorrent::removeTrackers(const QStringList &trackerUrls)
    {
        if (trackerUrls.isEmpty())
            return;

        QUrlQuery form;
        form.addQueryItem(u"hash"_s, m_hash);
        form.addQueryItem(u"urls"_s, trackerUrls.join(u'\n'));
        m_session->postCommand(u"/api/v2/torrents/removeTrackers"_s, form);

        m_trackers.removeIf([&trackerUrls](const TrackerEntryStatus &tracker) { return trackerUrls.contains(tracker.url); });
    }

    void RemoteTorrent::replaceTrackers(QList<TrackerEntry> trackerEntries)
    {
        QStringList currentUrls;
        for (const TrackerEntryStatus &tracker : m_trackers)
            currentUrls.append(tracker.url);
        removeTrackers(currentUrls);
        addTrackers(trackerEntries);
    }

    QList<QUrl> RemoteTorrent::urlSeeds() const
    {
        return m_urlSeeds;
    }

    void RemoteTorrent::addUrlSeeds(const QList<QUrl> &seeds)
    {
        if (seeds.isEmpty())
            return;

        QStringList urls;
        for (const QUrl &seed : seeds)
        {
            urls.append(seed.toString());
            if (!m_urlSeeds.contains(seed))
                m_urlSeeds.append(seed);
        }

        QUrlQuery form;
        form.addQueryItem(u"hash"_s, m_hash);
        form.addQueryItem(u"urls"_s, urls.join(u'\n'));
        m_session->postCommand(u"/api/v2/torrents/addWebSeeds"_s, form);
    }

    void RemoteTorrent::removeUrlSeeds(const QList<QUrl> &seeds)
    {
        if (seeds.isEmpty())
            return;

        QStringList urls;
        for (const QUrl &seed : seeds)
        {
            urls.append(seed.toString());
            m_urlSeeds.removeAll(seed);
        }

        QUrlQuery form;
        form.addQueryItem(u"hash"_s, m_hash);
        form.addQueryItem(u"urls"_s, urls.join(u'\n'));
        m_session->postCommand(u"/api/v2/torrents/removeWebSeeds"_s, form);
    }

    QFuture<QList<PeerInfo>> RemoteTorrent::fetchPeerInfo() const
    {
        requestPeers();
        QPromise<QList<PeerInfo>> promise;
        promise.start();
        promise.addResult(m_peers);
        promise.finish();
        return promise.future();
    }

    QFuture<QList<QUrl>> RemoteTorrent::fetchURLSeeds() const
    {
        requestDetails();
        QPromise<QList<QUrl>> promise;
        promise.start();
        promise.addResult(m_urlSeeds);
        promise.finish();
        return promise.future();
    }

    QFuture<QList<int>> RemoteTorrent::fetchPieceAvailability() const
    {
        QPromise<QList<int>> promise;
        promise.start();
        promise.addResult(m_pieceAvailability);
        promise.finish();
        return promise.future();
    }

    QFuture<QBitArray> RemoteTorrent::fetchDownloadingPieces() const
    {
        QPromise<QBitArray> promise;
        promise.start();
        promise.addResult(m_downloadingPieces);
        promise.finish();
        return promise.future();
    }

    int RemoteTorrent::piecesCount() const { return static_cast<int>(m_piecesCount); }
    int RemoteTorrent::piecesHave() const { return static_cast<int>(m_piecesHave); }
    qlonglong RemoteTorrent::pieceLength() const { return m_pieceLength; }
    QBitArray RemoteTorrent::pieces() const { return m_pieces; }
    int RemoteTorrent::connectionsCount() const { return m_connections; }
    int RemoteTorrent::connectionsLimit() const { return m_connectionsLimit; }

    void RemoteTorrent::doRenameFolder(const Path &oldFolderPath, const Path &newFolderPath)
    {
        QUrlQuery form;
        form.addQueryItem(u"hash"_s, m_hash);
        form.addQueryItem(u"oldPath"_s, oldFolderPath.data());
        form.addQueryItem(u"newPath"_s, newFolderPath.data());
        m_session->postCommand(u"/api/v2/torrents/renameFolder"_s, form);
    }

    bool RemoteTorrent::isAutoTMMEnabled() const { return m_autoTmm; }
    void RemoteTorrent::setDownloadPath(const Path &downloadPath) { m_downloadPath = downloadPath.data(); }
    bool RemoteTorrent::isDHTDisabled() const { return m_dhtDisabled; }
    void RemoteTorrent::setDHTDisabled(const bool disable) { m_dhtDisabled = disable; }
    bool RemoteTorrent::isPEXDisabled() const { return m_pexDisabled; }
    void RemoteTorrent::setPEXDisabled(const bool disable) { m_pexDisabled = disable; }
    bool RemoteTorrent::isLSDDisabled() const { return m_lsdDisabled; }
    void RemoteTorrent::setLSDDisabled(const bool disable) { m_lsdDisabled = disable; }

    QString RemoteTorrent::createMagnetURI() const
    {
        QString magnet;
        if (m_infoHash.v1().isValid())
            magnet = u"magnet:?xt=urn:btih:"_s + m_infoHash.v1().toString();
        else if (m_infoHash.v2().isValid())
            magnet = u"magnet:?xt=urn:btmh:1220"_s + m_infoHash.v2().toString();
        else
            return {};

        if (!m_name.isEmpty())
            magnet += u"&dn="_s + QString::fromLatin1(QUrl::toPercentEncoding(m_name));
        return magnet;
    }

    Path RemoteTorrent::actualStorageLocation() const { return Path(m_savePath); }

    Path RemoteTorrent::actualFilePath(const int fileIndex) const
    {
        if ((fileIndex < 0) || (fileIndex >= m_files.size()))
            return {};
        return Path(m_savePath) / Path(m_files.at(fileIndex).name);
    }

    PathList RemoteTorrent::filePaths() const
    {
        PathList paths;
        paths.reserve(m_files.size());
        for (const RemoteFile &file : m_files)
            paths.append(Path(file.name));
        return paths;
    }

    TorrentInfo RemoteTorrent::info() const { return {}; }

    TorrentAnnounceStatus RemoteTorrent::announceStatus() const
    {
        TorrentAnnounceStatus status = TorrentAnnounceStatusFlag::HasNoProblem;
        for (const TrackerEntryStatus &tracker : m_trackers)
        {
            switch (tracker.state)
            {
            case TrackerEndpointState::TrackerError:
                status |= TorrentAnnounceStatusFlag::HasTrackerError;
                break;
            case TrackerEndpointState::NotWorking:
            case TrackerEndpointState::Unreachable:
                status |= TorrentAnnounceStatusFlag::HasOtherError;
                break;
            default:
                break;
            }
        }
        return status;
    }

    bool RemoteTorrent::connectPeer(const PeerAddress &) { return false; }
    void RemoteTorrent::forceDHTAnnounce() {}
    void RemoteTorrent::flushCache() const {}
    void RemoteTorrent::setMetadata(const TorrentInfo &) {}
}
