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

#pragma once

#include <QDateTime>
#include <QFuture>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

#include "base/bittorrent/downloadpriority.h"
#include "base/bittorrent/infohash.h"
#include "base/bittorrent/peerinfo.h"
#include "base/bittorrent/remote/remotetorrentbase.h"
#include "base/bittorrent/sharelimits.h"
#include "base/bittorrent/torrent.h"
#include "base/bittorrent/trackerentrystatus.h"
#include "base/tag.h"
#include "base/tagset.h"

class QJsonObject;

namespace BitTorrent
{
    class RemoteSession;

    class RemoteTorrent final : public RemoteTorrentBase
    {
        Q_OBJECT
        Q_DISABLE_COPY_MOVE(RemoteTorrent)

    public:
        RemoteTorrent(RemoteSession *session, const QString &hash, QObject *parent = nullptr);

        QString hash() const;
        void updateFromJson(const QJsonObject &json);

        Session *session() const override;
        InfoHash infoHash() const override;
        QString name() const override;
        QDateTime creationDate() const override;
        QString creator() const override;
        QString comment() const override;
        bool isPrivate() const override;
        qlonglong totalSize() const override;
        qlonglong wantedSize() const override;
        qlonglong completedSize() const override;
        qlonglong wastedSize() const override;
        QString currentTracker() const override;

        Path savePath() const override;
        Path downloadPath() const override;
        Path contentPath() const override;
        QString category() const override;
        bool belongsToCategory(const QString &category) const override;
        bool setCategory(const QString &category) override;
        void setName(const QString &name) override;
        TagSet tags() const override;
        bool hasTag(const Tag &tag) const override;
        bool addTag(const Tag &tag) override;
        bool removeTag(const Tag &tag) override;
        void clearTags() override;

        qreal progress() const override;
        QDateTime addedTime() const override;
        QDateTime completedTime() const override;
        QDateTime lastSeenComplete() const override;
        qlonglong activeTime() const override;
        qlonglong finishedTime() const override;
        qlonglong timeSinceUpload() const override;
        qlonglong timeSinceDownload() const override;
        qlonglong timeSinceActivity() const override;
        const ShareLimits &shareLimits() const override;
        void setShareLimits(ShareLimits shareLimits) override;
        ShareLimits effectiveShareLimits() const override;

        bool hasMetadata() const override;
        bool isFinished() const override;
        bool isStopped() const override;
        bool isQueued() const override;
        bool isForced() const override;
        bool isChecking() const override;
        bool isDownloading() const override;
        bool isMoving() const override;
        bool isUploading() const override;
        bool isCompleted() const override;
        bool isActive() const override;
        bool isInactive() const override;
        bool isErrored() const override;
        bool isSequentialDownload() const override;
        bool hasFirstLastPiecePriority() const override;
        TorrentState state() const override;
        bool hasMissingFiles() const override;
        bool hasError() const override;
        int queuePosition() const override;
        QString error() const override;
        qlonglong totalDownload() const override;
        qlonglong totalUpload() const override;
        qlonglong eta() const override;
        int seedsCount() const override;
        int peersCount() const override;
        int leechsCount() const override;
        int totalSeedsCount() const override;
        int totalPeersCount() const override;
        int totalLeechersCount() const override;
        int downloadLimit() const override;
        int uploadLimit() const override;
        bool superSeeding() const override;
        qreal distributedCopies() const override;
        qreal realRatio() const override;
        qreal popularity() const override;
        int uploadPayloadRate() const override;
        int downloadPayloadRate() const override;
        qlonglong totalPayloadUpload() const override;
        qlonglong totalPayloadDownload() const override;
        qlonglong nextAnnounce() const override;

        void setSequentialDownload(bool enable) override;
        void setFirstLastPiecePriority(bool enabled) override;
        void stop() override;
        void start(TorrentOperatingMode mode = TorrentOperatingMode::AutoManaged) override;
        void forceReannounce(int index = -1) override;
        void forceRecheck() override;
        void setUploadLimit(int limit) override;
        void setDownloadLimit(int limit) override;
        void setSuperSeeding(bool enable) override;
        void setSavePath(const Path &savePath) override;
        void setAutoTMMEnabled(bool enabled) override;
        void setComment(const QString &comment) override;

        int filesCount() const override;
        Path filePath(int index) const override;
        qlonglong fileSize(int index) const override;
        QList<DownloadPriority> filePriorities() const override;
        QList<qreal> filesProgress() const override;
        void renameFile(int index, const Path &newPath) override;
        void prioritizeFiles(const QList<DownloadPriority> &priorities) override;

        QList<TrackerEntryStatus> trackers() const override;
        void addTrackers(QList<TrackerEntry> trackers) override;
        void removeTrackers(const QStringList &trackers) override;
        void replaceTrackers(QList<TrackerEntry> trackers) override;
        QList<QUrl> urlSeeds() const override;
        void addUrlSeeds(const QList<QUrl> &urlSeeds) override;
        void removeUrlSeeds(const QList<QUrl> &urlSeeds) override;
        QFuture<QList<PeerInfo>> fetchPeerInfo() const override;
        QFuture<QList<QUrl>> fetchURLSeeds() const override;
        QFuture<QList<int>> fetchPieceAvailability() const override;
        QFuture<QBitArray> fetchDownloadingPieces() const override;

        int piecesCount() const override;
        int piecesHave() const override;
        qlonglong pieceLength() const override;
        QBitArray pieces() const override;
        int connectionsCount() const override;
        int connectionsLimit() const override;
        void doRenameFolder(const Path &oldFolderPath, const Path &newFolderPath) override;
        bool isAutoTMMEnabled() const override;
        void setDownloadPath(const Path &downloadPath) override;
        bool isDHTDisabled() const override;
        void setDHTDisabled(bool disable) override;
        bool isPEXDisabled() const override;
        void setPEXDisabled(bool disable) override;
        bool isLSDDisabled() const override;
        void setLSDDisabled(bool disable) override;
        QString createMagnetURI() const override;
        Path actualStorageLocation() const override;
        Path actualFilePath(int fileIndex) const override;
        PathList filePaths() const override;
        TorrentInfo info() const override;
        TorrentAnnounceStatus announceStatus() const override;
        bool connectPeer(const PeerAddress &peerAddress) override;
        void forceDHTAnnounce() override;
        void flushCache() const override;
        void setMetadata(const TorrentInfo &torrentInfo) override;

    private:
        struct RemoteFile
        {
            QString name;
            qlonglong size = 0;
            qreal progress = 0;
            DownloadPriority priority = DownloadPriority::Normal;
        };

        void requestDetails() const;
        void requestPeers() const;

        RemoteSession *m_session = nullptr;
        QString m_hash;
        InfoHash m_infoHash;
        QString m_name;
        QString m_category;
        QStringList m_tags;
        QString m_savePath;
        QString m_downloadPath;
        QString m_tracker;
        QString m_error;
        TorrentState m_state = TorrentState::Unknown;
        ShareLimits m_shareLimits;
        qreal m_progress = 0;
        qreal m_ratio = 0;
        qreal m_popularity = 0;
        qreal m_distributedCopies = 0;
        qlonglong m_totalSize = 0;
        qlonglong m_completedSize = 0;
        qlonglong m_wantedSize = 0;
        qlonglong m_totalDownload = 0;
        qlonglong m_totalUpload = 0;
        qlonglong m_dlSpeed = 0;
        qlonglong m_upSpeed = 0;
        qlonglong m_eta = -1;
        qlonglong m_addedTime = 0;
        qlonglong m_completedTime = 0;
        qlonglong m_activeTime = 0;
        qlonglong m_amountLeft = 0;
        qlonglong m_nextAnnounce = 0;
        int m_seeds = 0;
        int m_seedsTotal = 0;
        int m_leechs = 0;
        int m_leechsTotal = 0;
        int m_dlLimit = 0;
        int m_upLimit = 0;
        int m_queuePosition = 0;
        mutable bool m_private = false;
        bool m_superSeeding = false;
        bool m_sequential = false;
        bool m_firstLastPiece = false;
        bool m_autoTmm = false;

        mutable QList<RemoteFile> m_files;
        mutable QList<TrackerEntryStatus> m_trackers;
        mutable QList<QUrl> m_urlSeeds;
        mutable QList<PeerInfo> m_peers;
        mutable bool m_detailsRequested = false;
        mutable bool m_peersRequested = false;
        mutable QDateTime m_creationDate;
        mutable QString m_creator;
        mutable QString m_comment;
        mutable qlonglong m_piecesCount = 0;
        mutable qlonglong m_piecesHave = 0;
        mutable qlonglong m_pieceLength = 0;
        mutable qlonglong m_wastedSize = 0;
        mutable int m_connections = 0;
        mutable int m_connectionsLimit = 0;
        bool m_dhtDisabled = false;
        bool m_pexDisabled = false;
        bool m_lsdDisabled = false;
        mutable QBitArray m_pieces;
        mutable QBitArray m_downloadingPieces;
        mutable QList<int> m_pieceAvailability;
    };
}
