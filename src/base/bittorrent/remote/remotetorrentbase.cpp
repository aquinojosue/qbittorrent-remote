#include "remotetorrentbase.h"

#include <QBitArray>
#include <QDateTime>
#include <QFuture>
#include <QList>
#include <QUrl>
#include "base/bittorrent/infohash.h"
#include "base/bittorrent/peerinfo.h"
#include "base/bittorrent/sharelimits.h"
#include "base/bittorrent/sslparameters.h"
#include "base/bittorrent/torrentinfo.h"
#include "base/bittorrent/trackerentrystatus.h"
#include "base/path.h"

namespace BitTorrent
{

bool RemoteTorrentBase::hasMetadata() const
{
    return false;
}

int RemoteTorrentBase::filesCount() const
{
    return 0;
}

Path RemoteTorrentBase::filePath(int index) const
{
    return {};
}

qlonglong RemoteTorrentBase::fileSize(int index) const
{
    return 0;
}

Path RemoteTorrentBase::actualStorageLocation() const
{
    return {};
}

Path RemoteTorrentBase::actualFilePath(int fileIndex) const
{
    return {};
}

QList<DownloadPriority> RemoteTorrentBase::filePriorities() const
{
    return {};
}

QList<qreal> RemoteTorrentBase::filesProgress() const
{
    return {};
}

QFuture<QList<qreal>> RemoteTorrentBase::fetchAvailableFileFractions() const
{
    return {};
}

void RemoteTorrentBase::renameFile(int index, const Path &newPath)
{
}

void RemoteTorrentBase::prioritizeFiles(const QList<DownloadPriority> &priorities)
{
}

void RemoteTorrentBase::flushCache() const
{
}

void RemoteTorrentBase::doRenameFolder(const Path &oldFolderPath, const Path &newFolderPath)
{
}

Session *RemoteTorrentBase::session() const
{
    return {};
}

InfoHash RemoteTorrentBase::infoHash() const
{
    return {};
}

QString RemoteTorrentBase::name() const
{
    return {};
}

QDateTime RemoteTorrentBase::creationDate() const
{
    return {};
}

QString RemoteTorrentBase::creator() const
{
    return {};
}

QString RemoteTorrentBase::comment() const
{
    return {};
}

void RemoteTorrentBase::setComment(const QString &comment)
{
}

bool RemoteTorrentBase::isPrivate() const
{
    return false;
}

qlonglong RemoteTorrentBase::totalSize() const
{
    return 0;
}

qlonglong RemoteTorrentBase::wantedSize() const
{
    return 0;
}

qlonglong RemoteTorrentBase::completedSize() const
{
    return 0;
}

qlonglong RemoteTorrentBase::pieceLength() const
{
    return 0;
}

qlonglong RemoteTorrentBase::wastedSize() const
{
    return 0;
}

QString RemoteTorrentBase::currentTracker() const
{
    return {};
}

bool RemoteTorrentBase::isAutoTMMEnabled() const
{
    return false;
}

void RemoteTorrentBase::setAutoTMMEnabled(bool enabled)
{
}

Path RemoteTorrentBase::savePath() const
{
    return {};
}

void RemoteTorrentBase::setSavePath(const Path &savePath)
{
}

Path RemoteTorrentBase::downloadPath() const
{
    return {};
}

void RemoteTorrentBase::setDownloadPath(const Path &downloadPath)
{
}

Path RemoteTorrentBase::rootPath() const
{
    return {};
}

Path RemoteTorrentBase::contentPath() const
{
    return {};
}

QString RemoteTorrentBase::category() const
{
    return {};
}

bool RemoteTorrentBase::belongsToCategory(const QString &category) const
{
    return false;
}

bool RemoteTorrentBase::setCategory(const QString &category)
{
    return false;
}

TagSet RemoteTorrentBase::tags() const
{
    return {};
}

bool RemoteTorrentBase::hasTag(const Tag &tag) const
{
    return false;
}

bool RemoteTorrentBase::addTag(const Tag &tag)
{
    return false;
}

bool RemoteTorrentBase::removeTag(const Tag &tag)
{
    return false;
}

void RemoteTorrentBase::clearTags()
{
}

int RemoteTorrentBase::piecesCount() const
{
    return 0;
}

int RemoteTorrentBase::piecesHave() const
{
    return 0;
}

qreal RemoteTorrentBase::progress() const
{
    return 0;
}

QDateTime RemoteTorrentBase::addedTime() const
{
    return {};
}

QDateTime RemoteTorrentBase::completedTime() const
{
    return {};
}

QDateTime RemoteTorrentBase::lastSeenComplete() const
{
    return {};
}

qlonglong RemoteTorrentBase::activeTime() const
{
    return 0;
}

qlonglong RemoteTorrentBase::finishedTime() const
{
    return 0;
}

qlonglong RemoteTorrentBase::timeSinceUpload() const
{
    return 0;
}

qlonglong RemoteTorrentBase::timeSinceDownload() const
{
    return 0;
}

qlonglong RemoteTorrentBase::timeSinceActivity() const
{
    return 0;
}

const ShareLimits &RemoteTorrentBase::shareLimits() const
{
    static const ShareLimits defaultValue {};
    return defaultValue;
}

void RemoteTorrentBase::setShareLimits(ShareLimits shareLimits)
{
}

ShareLimits RemoteTorrentBase::effectiveShareLimits() const
{
    return {};
}

PathList RemoteTorrentBase::filePaths() const
{
    return {};
}

PathList RemoteTorrentBase::actualFilePaths() const
{
    return {};
}

TorrentInfo RemoteTorrentBase::info() const
{
    return {};
}

bool RemoteTorrentBase::isFinished() const
{
    return false;
}

bool RemoteTorrentBase::isStopped() const
{
    return false;
}

bool RemoteTorrentBase::isQueued() const
{
    return false;
}

bool RemoteTorrentBase::isForced() const
{
    return false;
}

bool RemoteTorrentBase::isChecking() const
{
    return false;
}

bool RemoteTorrentBase::isDownloading() const
{
    return false;
}

bool RemoteTorrentBase::isMoving() const
{
    return false;
}

bool RemoteTorrentBase::isUploading() const
{
    return false;
}

bool RemoteTorrentBase::isCompleted() const
{
    return false;
}

bool RemoteTorrentBase::isActive() const
{
    return false;
}

bool RemoteTorrentBase::isInactive() const
{
    return false;
}

bool RemoteTorrentBase::isErrored() const
{
    return false;
}

bool RemoteTorrentBase::isSequentialDownload() const
{
    return false;
}

bool RemoteTorrentBase::hasFirstLastPiecePriority() const
{
    return false;
}

TorrentState RemoteTorrentBase::state() const
{
    return {};
}

bool RemoteTorrentBase::hasMissingFiles() const
{
    return false;
}

bool RemoteTorrentBase::hasError() const
{
    return false;
}

int RemoteTorrentBase::queuePosition() const
{
    return 0;
}

QList<TrackerEntryStatus> RemoteTorrentBase::trackers() const
{
    return {};
}

QList<QUrl> RemoteTorrentBase::urlSeeds() const
{
    return {};
}

QString RemoteTorrentBase::error() const
{
    return {};
}

qlonglong RemoteTorrentBase::totalDownload() const
{
    return 0;
}

qlonglong RemoteTorrentBase::totalUpload() const
{
    return 0;
}

qlonglong RemoteTorrentBase::eta() const
{
    return 0;
}

int RemoteTorrentBase::seedsCount() const
{
    return 0;
}

int RemoteTorrentBase::peersCount() const
{
    return 0;
}

int RemoteTorrentBase::leechsCount() const
{
    return 0;
}

int RemoteTorrentBase::totalSeedsCount() const
{
    return 0;
}

int RemoteTorrentBase::totalPeersCount() const
{
    return 0;
}

int RemoteTorrentBase::totalLeechersCount() const
{
    return 0;
}

int RemoteTorrentBase::downloadLimit() const
{
    return 0;
}

int RemoteTorrentBase::uploadLimit() const
{
    return 0;
}

bool RemoteTorrentBase::superSeeding() const
{
    return false;
}

bool RemoteTorrentBase::isDHTDisabled() const
{
    return false;
}

bool RemoteTorrentBase::isPEXDisabled() const
{
    return false;
}

bool RemoteTorrentBase::isLSDDisabled() const
{
    return false;
}

QBitArray RemoteTorrentBase::pieces() const
{
    return {};
}

qreal RemoteTorrentBase::distributedCopies() const
{
    return 0;
}

qreal RemoteTorrentBase::realRatio() const
{
    return 0;
}

qreal RemoteTorrentBase::popularity() const
{
    return 0;
}

int RemoteTorrentBase::uploadPayloadRate() const
{
    return 0;
}

int RemoteTorrentBase::downloadPayloadRate() const
{
    return 0;
}

qlonglong RemoteTorrentBase::totalPayloadUpload() const
{
    return 0;
}

qlonglong RemoteTorrentBase::totalPayloadDownload() const
{
    return 0;
}

int RemoteTorrentBase::connectionsCount() const
{
    return 0;
}

int RemoteTorrentBase::connectionsLimit() const
{
    return 0;
}

qlonglong RemoteTorrentBase::nextAnnounce() const
{
    return 0;
}

TorrentAnnounceStatus RemoteTorrentBase::announceStatus() const
{
    return {};
}

void RemoteTorrentBase::setName(const QString &name)
{
}

void RemoteTorrentBase::setSequentialDownload(bool enable)
{
}

void RemoteTorrentBase::setFirstLastPiecePriority(bool enabled)
{
}

void RemoteTorrentBase::stop()
{
}

void RemoteTorrentBase::start(TorrentOperatingMode mode)
{
}

void RemoteTorrentBase::forceReannounce(int index)
{
}

void RemoteTorrentBase::forceDHTAnnounce()
{
}

void RemoteTorrentBase::forceRecheck()
{
}

void RemoteTorrentBase::setUploadLimit(int limit)
{
}

void RemoteTorrentBase::setDownloadLimit(int limit)
{
}

void RemoteTorrentBase::setSuperSeeding(bool enable)
{
}

void RemoteTorrentBase::setDHTDisabled(bool disable)
{
}

void RemoteTorrentBase::setPEXDisabled(bool disable)
{
}

void RemoteTorrentBase::setLSDDisabled(bool disable)
{
}

void RemoteTorrentBase::addTrackers(QList<TrackerEntry> trackers)
{
}

void RemoteTorrentBase::removeTrackers(const QStringList &trackers)
{
}

void RemoteTorrentBase::replaceTrackers(QList<TrackerEntry> trackers)
{
}

void RemoteTorrentBase::addUrlSeeds(const QList<QUrl> &urlSeeds)
{
}

void RemoteTorrentBase::removeUrlSeeds(const QList<QUrl> &urlSeeds)
{
}

bool RemoteTorrentBase::connectPeer(const PeerAddress &peerAddress)
{
    return false;
}

void RemoteTorrentBase::clearPeers()
{
}

void RemoteTorrentBase::setMetadata(const TorrentInfo &torrentInfo)
{
}

Torrent::StopCondition RemoteTorrentBase::stopCondition() const
{
    return {};
}

void RemoteTorrentBase::setStopCondition(Torrent::StopCondition stopCondition)
{
}

SSLParameters RemoteTorrentBase::getSSLParameters() const
{
    return {};
}

void RemoteTorrentBase::setSSLParameters(const SSLParameters &sslParams)
{
}

QString RemoteTorrentBase::createMagnetURI() const
{
    return {};
}

nonstd::expected<QByteArray, QString> RemoteTorrentBase::exportToBuffer() const
{
    return {};
}

nonstd::expected<void, QString> RemoteTorrentBase::exportToFile(const Path &path) const
{
    return {};
}

QFuture<QList<PeerInfo>> RemoteTorrentBase::fetchPeerInfo() const
{
    return {};
}

QFuture<QList<QUrl>> RemoteTorrentBase::fetchURLSeeds() const
{
    return {};
}

QFuture<QList<int>> RemoteTorrentBase::fetchPieceAvailability() const
{
    return {};
}

QFuture<QBitArray> RemoteTorrentBase::fetchDownloadingPieces() const
{
    return {};
}

}
