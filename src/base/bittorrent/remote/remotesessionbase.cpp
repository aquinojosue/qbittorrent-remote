#include "remotesessionbase.h"

#include <QDateTime>
#include <QUrl>
#include <QVariant>
#include "base/bittorrent/cachestatus.h"
#include "base/bittorrent/sessionstatus.h"
#include "base/bittorrent/sharelimits.h"
#include "base/logger.h"
#include "base/path.h"

namespace BitTorrent
{

Path RemoteSessionBase::savePath() const
{
    return {};
}

void RemoteSessionBase::setSavePath(const Path &path)
{
}

Path RemoteSessionBase::downloadPath() const
{
    return {};
}

void RemoteSessionBase::setDownloadPath(const Path &path)
{
}

bool RemoteSessionBase::isDownloadPathEnabled() const
{
    return false;
}

void RemoteSessionBase::setDownloadPathEnabled(bool enabled)
{
}

QStringList RemoteSessionBase::categories() const
{
    return {};
}

CategoryOptions RemoteSessionBase::categoryOptions(const QString &categoryName) const
{
    return {};
}

bool RemoteSessionBase::setCategoryOptions(const QString &categoryName, const CategoryOptions &options)
{
    return false;
}

Path RemoteSessionBase::categorySavePath(const QString &categoryName) const
{
    return {};
}

Path RemoteSessionBase::categorySavePath(const QString &categoryName, const CategoryOptions &options) const
{
    return {};
}

Path RemoteSessionBase::categoryDownloadPath(const QString &categoryName) const
{
    return {};
}

Path RemoteSessionBase::categoryDownloadPath(const QString &categoryName, const CategoryOptions &options) const
{
    return {};
}

ShareLimits RemoteSessionBase::categoryShareLimits(const QString &categoryName) const
{
    return {};
}

bool RemoteSessionBase::addCategory(const QString &name, const CategoryOptions &options)
{
    return false;
}

bool RemoteSessionBase::removeCategory(const QString &name)
{
    return false;
}

bool RemoteSessionBase::useCategoryPathsInManualMode() const
{
    return false;
}

void RemoteSessionBase::setUseCategoryPathsInManualMode(bool value)
{
}

Path RemoteSessionBase::suggestedSavePath(const QString &categoryName, std::optional<bool> useAutoTMM) const
{
    return {};
}

Path RemoteSessionBase::suggestedDownloadPath(const QString &categoryName, std::optional<bool> useAutoTMM) const
{
    return {};
}

TagSet RemoteSessionBase::tags() const
{
    return {};
}

bool RemoteSessionBase::hasTag(const Tag &tag) const
{
    return false;
}

bool RemoteSessionBase::addTag(const Tag &tag)
{
    return false;
}

bool RemoteSessionBase::removeTag(const Tag &tag)
{
    return false;
}

bool RemoteSessionBase::isAutoTMMDisabledByDefault() const
{
    return false;
}

void RemoteSessionBase::setAutoTMMDisabledByDefault(bool value)
{
}

bool RemoteSessionBase::isDisableAutoTMMWhenCategoryChanged() const
{
    return false;
}

void RemoteSessionBase::setDisableAutoTMMWhenCategoryChanged(bool value)
{
}

bool RemoteSessionBase::isDisableAutoTMMWhenDefaultSavePathChanged() const
{
    return false;
}

void RemoteSessionBase::setDisableAutoTMMWhenDefaultSavePathChanged(bool value)
{
}

bool RemoteSessionBase::isDisableAutoTMMWhenCategorySavePathChanged() const
{
    return false;
}

void RemoteSessionBase::setDisableAutoTMMWhenCategorySavePathChanged(bool value)
{
}

const ShareLimits &RemoteSessionBase::shareLimits() const
{
    static const ShareLimits defaultValue {};
    return defaultValue;
}

void RemoteSessionBase::setShareLimits(ShareLimits shareLimits)
{
}

QString RemoteSessionBase::getDHTBootstrapNodes() const
{
    return {};
}

void RemoteSessionBase::setDHTBootstrapNodes(const QString &nodes)
{
}

QString RemoteSessionBase::getWebTorrentSTUNServer() const
{
    return {};
}

void RemoteSessionBase::setWebTorrentSTUNServer(const QString &server)
{
}

bool RemoteSessionBase::isDHTEnabled() const
{
    return false;
}

void RemoteSessionBase::setDHTEnabled(bool enabled)
{
}

bool RemoteSessionBase::isLSDEnabled() const
{
    return false;
}

void RemoteSessionBase::setLSDEnabled(bool enabled)
{
}

bool RemoteSessionBase::isPeXEnabled() const
{
    return false;
}

void RemoteSessionBase::setPeXEnabled(bool enabled)
{
}

bool RemoteSessionBase::isAddTorrentToQueueTop() const
{
    return false;
}

void RemoteSessionBase::setAddTorrentToQueueTop(bool value)
{
}

bool RemoteSessionBase::isAddTorrentStopped() const
{
    return false;
}

void RemoteSessionBase::setAddTorrentStopped(bool value)
{
}

Torrent::StopCondition RemoteSessionBase::torrentStopCondition() const
{
    return {};
}

void RemoteSessionBase::setTorrentStopCondition(Torrent::StopCondition stopCondition)
{
}

TorrentContentLayout RemoteSessionBase::torrentContentLayout() const
{
    return {};
}

void RemoteSessionBase::setTorrentContentLayout(TorrentContentLayout value)
{
}

bool RemoteSessionBase::isTrackerEnabled() const
{
    return false;
}

void RemoteSessionBase::setTrackerEnabled(bool enabled)
{
}

bool RemoteSessionBase::isAppendExtensionEnabled() const
{
    return false;
}

void RemoteSessionBase::setAppendExtensionEnabled(bool enabled)
{
}

bool RemoteSessionBase::isUnwantedFolderEnabled() const
{
    return false;
}

void RemoteSessionBase::setUnwantedFolderEnabled(bool enabled)
{
}

int RemoteSessionBase::refreshInterval() const
{
    return 0;
}

void RemoteSessionBase::setRefreshInterval(int value)
{
}

bool RemoteSessionBase::isPreallocationEnabled() const
{
    return false;
}

void RemoteSessionBase::setPreallocationEnabled(bool enabled)
{
}

bool RemoteSessionBase::isTorrentFileBackupEnabled() const
{
    return false;
}

void RemoteSessionBase::setTorrentFileBackupEnabled(bool enabled)
{
}

Path RemoteSessionBase::torrentBackupDirectory() const
{
    return {};
}

void RemoteSessionBase::setTorrentBackupDirectory(const Path &path)
{
}

bool RemoteSessionBase::isFinishedTorrentBackupDirectoryEnabled() const
{
    return false;
}

void RemoteSessionBase::setFinishedTorrentBackupDirectoryEnabled(bool enabled)
{
}

Path RemoteSessionBase::finishedTorrentBackupDirectory() const
{
    return {};
}

void RemoteSessionBase::setFinishedTorrentBackupDirectory(const Path &path)
{
}

bool RemoteSessionBase::removeTorrentFileBackup() const
{
    return false;
}

void RemoteSessionBase::setRemoveTorrentFileBackup(bool remove)
{
}

bool RemoteSessionBase::isAddTrackersFromURLEnabled() const
{
    return false;
}

void RemoteSessionBase::setAddTrackersFromURLEnabled(bool enabled)
{
}

QString RemoteSessionBase::additionalTrackersURL() const
{
    return {};
}

void RemoteSessionBase::setAdditionalTrackersURL(const QString &url)
{
}

QString RemoteSessionBase::additionalTrackersFromURL() const
{
    return {};
}

int RemoteSessionBase::globalDownloadSpeedLimit() const
{
    return 0;
}

void RemoteSessionBase::setGlobalDownloadSpeedLimit(int limit)
{
}

int RemoteSessionBase::globalUploadSpeedLimit() const
{
    return 0;
}

void RemoteSessionBase::setGlobalUploadSpeedLimit(int limit)
{
}

int RemoteSessionBase::altGlobalDownloadSpeedLimit() const
{
    return 0;
}

void RemoteSessionBase::setAltGlobalDownloadSpeedLimit(int limit)
{
}

int RemoteSessionBase::altGlobalUploadSpeedLimit() const
{
    return 0;
}

void RemoteSessionBase::setAltGlobalUploadSpeedLimit(int limit)
{
}

int RemoteSessionBase::downloadSpeedLimit() const
{
    return 0;
}

void RemoteSessionBase::setDownloadSpeedLimit(int limit)
{
}

int RemoteSessionBase::uploadSpeedLimit() const
{
    return 0;
}

void RemoteSessionBase::setUploadSpeedLimit(int limit)
{
}

bool RemoteSessionBase::isAltGlobalSpeedLimitEnabled() const
{
    return false;
}

void RemoteSessionBase::setAltGlobalSpeedLimitEnabled(bool enabled)
{
}

bool RemoteSessionBase::isBandwidthSchedulerEnabled() const
{
    return false;
}

void RemoteSessionBase::setBandwidthSchedulerEnabled(bool enabled)
{
}

bool RemoteSessionBase::isPerformanceWarningEnabled() const
{
    return false;
}

void RemoteSessionBase::setPerformanceWarningEnabled(bool enable)
{
}

int RemoteSessionBase::saveResumeDataInterval() const
{
    return 0;
}

void RemoteSessionBase::setSaveResumeDataInterval(int value)
{
}

std::chrono::minutes RemoteSessionBase::saveStatisticsInterval() const
{
    return {};
}

void RemoteSessionBase::setSaveStatisticsInterval(std::chrono::minutes value)
{
}

int RemoteSessionBase::shutdownTimeout() const
{
    return 0;
}

void RemoteSessionBase::setShutdownTimeout(int value)
{
}

int RemoteSessionBase::port() const
{
    return 0;
}

void RemoteSessionBase::setPort(int port)
{
}

bool RemoteSessionBase::isSSLEnabled() const
{
    return false;
}

void RemoteSessionBase::setSSLEnabled(bool enabled)
{
}

int RemoteSessionBase::sslPort() const
{
    return 0;
}

void RemoteSessionBase::setSSLPort(int port)
{
}

QString RemoteSessionBase::networkInterface() const
{
    return {};
}

void RemoteSessionBase::setNetworkInterface(const QString &iface)
{
}

QString RemoteSessionBase::networkInterfaceName() const
{
    return {};
}

void RemoteSessionBase::setNetworkInterfaceName(const QString &name)
{
}

QString RemoteSessionBase::networkInterfaceAddress() const
{
    return {};
}

void RemoteSessionBase::setNetworkInterfaceAddress(const QString &address)
{
}

int RemoteSessionBase::encryption() const
{
    return 0;
}

void RemoteSessionBase::setEncryption(int state)
{
}

int RemoteSessionBase::maxActiveCheckingTorrents() const
{
    return 0;
}

void RemoteSessionBase::setMaxActiveCheckingTorrents(int val)
{
}

bool RemoteSessionBase::isI2PEnabled() const
{
    return false;
}

void RemoteSessionBase::setI2PEnabled(bool enabled)
{
}

QString RemoteSessionBase::I2PAddress() const
{
    return {};
}

void RemoteSessionBase::setI2PAddress(const QString &address)
{
}

int RemoteSessionBase::I2PPort() const
{
    return 0;
}

void RemoteSessionBase::setI2PPort(int port)
{
}

bool RemoteSessionBase::I2PMixedMode() const
{
    return false;
}

void RemoteSessionBase::setI2PMixedMode(bool enabled)
{
}

bool RemoteSessionBase::isI2PPeXEnabled() const
{
    return false;
}

void RemoteSessionBase::setI2PPeXEnabled(bool enabled)
{
}

int RemoteSessionBase::I2PInboundQuantity() const
{
    return 0;
}

void RemoteSessionBase::setI2PInboundQuantity(int value)
{
}

int RemoteSessionBase::I2POutboundQuantity() const
{
    return 0;
}

void RemoteSessionBase::setI2POutboundQuantity(int value)
{
}

int RemoteSessionBase::I2PInboundLength() const
{
    return 0;
}

void RemoteSessionBase::setI2PInboundLength(int value)
{
}

int RemoteSessionBase::I2POutboundLength() const
{
    return 0;
}

void RemoteSessionBase::setI2POutboundLength(int value)
{
}

int RemoteSessionBase::I2PInboundLengthVariance() const
{
    return 0;
}

void RemoteSessionBase::setI2PInboundLengthVariance(int value)
{
}

int RemoteSessionBase::I2POutboundLengthVariance() const
{
    return 0;
}

void RemoteSessionBase::setI2POutboundLengthVariance(int value)
{
}

bool RemoteSessionBase::isProxyPeerConnectionsEnabled() const
{
    return false;
}

void RemoteSessionBase::setProxyPeerConnectionsEnabled(bool enabled)
{
}

ChokingAlgorithm RemoteSessionBase::chokingAlgorithm() const
{
    return {};
}

void RemoteSessionBase::setChokingAlgorithm(ChokingAlgorithm mode)
{
}

SeedChokingAlgorithm RemoteSessionBase::seedChokingAlgorithm() const
{
    return {};
}

void RemoteSessionBase::setSeedChokingAlgorithm(SeedChokingAlgorithm mode)
{
}

bool RemoteSessionBase::isAddTrackersEnabled() const
{
    return false;
}

void RemoteSessionBase::setAddTrackersEnabled(bool enabled)
{
}

QString RemoteSessionBase::additionalTrackers() const
{
    return {};
}

void RemoteSessionBase::setAdditionalTrackers(const QString &trackers)
{
}

bool RemoteSessionBase::isIPFilteringEnabled() const
{
    return false;
}

void RemoteSessionBase::setIPFilteringEnabled(bool enabled)
{
}

Path RemoteSessionBase::IPFilterFile() const
{
    return {};
}

void RemoteSessionBase::setIPFilterFile(const Path &path)
{
}

bool RemoteSessionBase::announceToAllTrackers() const
{
    return false;
}

void RemoteSessionBase::setAnnounceToAllTrackers(bool val)
{
}

bool RemoteSessionBase::announceToAllTiers() const
{
    return false;
}

void RemoteSessionBase::setAnnounceToAllTiers(bool val)
{
}

int RemoteSessionBase::peerTurnover() const
{
    return 0;
}

void RemoteSessionBase::setPeerTurnover(int val)
{
}

int RemoteSessionBase::peerTurnoverCutoff() const
{
    return 0;
}

void RemoteSessionBase::setPeerTurnoverCutoff(int val)
{
}

int RemoteSessionBase::peerTurnoverInterval() const
{
    return 0;
}

void RemoteSessionBase::setPeerTurnoverInterval(int val)
{
}

int RemoteSessionBase::requestQueueSize() const
{
    return 0;
}

void RemoteSessionBase::setRequestQueueSize(int val)
{
}

int RemoteSessionBase::maxOutstandingBlockRequests() const
{
    return 0;
}

void RemoteSessionBase::setMaxOutstandingBlockRequests(int val)
{
}

int RemoteSessionBase::asyncIOThreads() const
{
    return 0;
}

void RemoteSessionBase::setAsyncIOThreads(int num)
{
}

int RemoteSessionBase::hashingThreads() const
{
    return 0;
}

void RemoteSessionBase::setHashingThreads(int num)
{
}

int RemoteSessionBase::filePoolSize() const
{
    return 0;
}

void RemoteSessionBase::setFilePoolSize(int size)
{
}

int RemoteSessionBase::checkingMemUsage() const
{
    return 0;
}

void RemoteSessionBase::setCheckingMemUsage(int size)
{
}

int RemoteSessionBase::diskCacheSize() const
{
    return 0;
}

void RemoteSessionBase::setDiskCacheSize(int size)
{
}

int RemoteSessionBase::diskCacheTTL() const
{
    return 0;
}

void RemoteSessionBase::setDiskCacheTTL(int ttl)
{
}

qint64 RemoteSessionBase::diskQueueSize() const
{
    return 0;
}

void RemoteSessionBase::setDiskQueueSize(qint64 size)
{
}

DiskIOType RemoteSessionBase::diskIOType() const
{
    return {};
}

void RemoteSessionBase::setDiskIOType(DiskIOType type)
{
}

DiskIOReadMode RemoteSessionBase::diskIOReadMode() const
{
    return {};
}

void RemoteSessionBase::setDiskIOReadMode(DiskIOReadMode mode)
{
}

DiskIOWriteMode RemoteSessionBase::diskIOWriteMode() const
{
    return {};
}

void RemoteSessionBase::setDiskIOWriteMode(DiskIOWriteMode mode)
{
}

bool RemoteSessionBase::isCoalesceReadWriteEnabled() const
{
    return false;
}

void RemoteSessionBase::setCoalesceReadWriteEnabled(bool enabled)
{
}

bool RemoteSessionBase::usePieceExtentAffinity() const
{
    return false;
}

void RemoteSessionBase::setPieceExtentAffinity(bool enabled)
{
}

bool RemoteSessionBase::isSuggestModeEnabled() const
{
    return false;
}

void RemoteSessionBase::setSuggestMode(bool mode)
{
}

int RemoteSessionBase::sendBufferWatermark() const
{
    return 0;
}

void RemoteSessionBase::setSendBufferWatermark(int value)
{
}

int RemoteSessionBase::sendBufferLowWatermark() const
{
    return 0;
}

void RemoteSessionBase::setSendBufferLowWatermark(int value)
{
}

int RemoteSessionBase::sendBufferWatermarkFactor() const
{
    return 0;
}

void RemoteSessionBase::setSendBufferWatermarkFactor(int value)
{
}

int RemoteSessionBase::connectionSpeed() const
{
    return 0;
}

void RemoteSessionBase::setConnectionSpeed(int value)
{
}

bool RemoteSessionBase::isSeedingOutgoingConnectionsEnabled() const
{
    return false;
}

void RemoteSessionBase::setSeedingOutgoingConnections(bool enabled)
{
}

int RemoteSessionBase::socketSendBufferSize() const
{
    return 0;
}

void RemoteSessionBase::setSocketSendBufferSize(int value)
{
}

int RemoteSessionBase::socketReceiveBufferSize() const
{
    return 0;
}

void RemoteSessionBase::setSocketReceiveBufferSize(int value)
{
}

int RemoteSessionBase::socketBacklogSize() const
{
    return 0;
}

void RemoteSessionBase::setSocketBacklogSize(int value)
{
}

bool RemoteSessionBase::isAnonymousModeEnabled() const
{
    return false;
}

void RemoteSessionBase::setAnonymousModeEnabled(bool enabled)
{
}

bool RemoteSessionBase::isQueueingSystemEnabled() const
{
    return false;
}

void RemoteSessionBase::setQueueingSystemEnabled(bool enabled)
{
}

bool RemoteSessionBase::ignoreSlowTorrentsForQueueing() const
{
    return false;
}

void RemoteSessionBase::setIgnoreSlowTorrentsForQueueing(bool ignore)
{
}

int RemoteSessionBase::downloadRateForSlowTorrents() const
{
    return 0;
}

void RemoteSessionBase::setDownloadRateForSlowTorrents(int rateInKibiBytes)
{
}

int RemoteSessionBase::uploadRateForSlowTorrents() const
{
    return 0;
}

void RemoteSessionBase::setUploadRateForSlowTorrents(int rateInKibiBytes)
{
}

int RemoteSessionBase::slowTorrentsInactivityTimer() const
{
    return 0;
}

void RemoteSessionBase::setSlowTorrentsInactivityTimer(int timeInSeconds)
{
}

int RemoteSessionBase::outgoingPortsMin() const
{
    return 0;
}

void RemoteSessionBase::setOutgoingPortsMin(int min)
{
}

int RemoteSessionBase::outgoingPortsMax() const
{
    return 0;
}

void RemoteSessionBase::setOutgoingPortsMax(int max)
{
}

int RemoteSessionBase::UPnPLeaseDuration() const
{
    return 0;
}

void RemoteSessionBase::setUPnPLeaseDuration(int duration)
{
}

int RemoteSessionBase::peerDSCP() const
{
    return 0;
}

void RemoteSessionBase::setPeerDSCP(int value)
{
}

bool RemoteSessionBase::ignoreLimitsOnLAN() const
{
    return false;
}

void RemoteSessionBase::setIgnoreLimitsOnLAN(bool ignore)
{
}

bool RemoteSessionBase::includeOverheadInLimits() const
{
    return false;
}

void RemoteSessionBase::setIncludeOverheadInLimits(bool include)
{
}

QString RemoteSessionBase::announceIP() const
{
    return {};
}

void RemoteSessionBase::setAnnounceIP(const QString &ip)
{
}

int RemoteSessionBase::announcePort() const
{
    return 0;
}

void RemoteSessionBase::setAnnouncePort(int port)
{
}

int RemoteSessionBase::maxConcurrentHTTPAnnounces() const
{
    return 0;
}

void RemoteSessionBase::setMaxConcurrentHTTPAnnounces(int value)
{
}

bool RemoteSessionBase::isReannounceWhenAddressChangedEnabled() const
{
    return false;
}

void RemoteSessionBase::setReannounceWhenAddressChangedEnabled(bool enabled)
{
}

void RemoteSessionBase::reannounceToAllTrackers() const
{
}

int RemoteSessionBase::stopTrackerTimeout() const
{
    return 0;
}

void RemoteSessionBase::setStopTrackerTimeout(int value)
{
}

int RemoteSessionBase::maxConnections() const
{
    return 0;
}

void RemoteSessionBase::setMaxConnections(int max)
{
}

int RemoteSessionBase::maxConnectionsPerTorrent() const
{
    return 0;
}

void RemoteSessionBase::setMaxConnectionsPerTorrent(int max)
{
}

int RemoteSessionBase::maxUploads() const
{
    return 0;
}

void RemoteSessionBase::setMaxUploads(int max)
{
}

int RemoteSessionBase::maxUploadsPerTorrent() const
{
    return 0;
}

void RemoteSessionBase::setMaxUploadsPerTorrent(int max)
{
}

int RemoteSessionBase::maxActiveDownloads() const
{
    return 0;
}

void RemoteSessionBase::setMaxActiveDownloads(int max)
{
}

int RemoteSessionBase::maxActiveUploads() const
{
    return 0;
}

void RemoteSessionBase::setMaxActiveUploads(int max)
{
}

int RemoteSessionBase::maxActiveTorrents() const
{
    return 0;
}

void RemoteSessionBase::setMaxActiveTorrents(int max)
{
}

BTProtocol RemoteSessionBase::btProtocol() const
{
    return {};
}

void RemoteSessionBase::setBTProtocol(BTProtocol protocol)
{
}

bool RemoteSessionBase::isUTPRateLimited() const
{
    return false;
}

void RemoteSessionBase::setUTPRateLimited(bool limited)
{
}

MixedModeAlgorithm RemoteSessionBase::utpMixedMode() const
{
    return {};
}

void RemoteSessionBase::setUtpMixedMode(MixedModeAlgorithm mode)
{
}

int RemoteSessionBase::hostnameCacheTTL() const
{
    return 0;
}

void RemoteSessionBase::setHostnameCacheTTL(int value)
{
}

bool RemoteSessionBase::isIDNSupportEnabled() const
{
    return false;
}

void RemoteSessionBase::setIDNSupportEnabled(bool enabled)
{
}

bool RemoteSessionBase::multiConnectionsPerIpEnabled() const
{
    return false;
}

void RemoteSessionBase::setMultiConnectionsPerIpEnabled(bool enabled)
{
}

bool RemoteSessionBase::multiConnectionsPerPeerIDEnabled() const
{
    return false;
}

void RemoteSessionBase::setMultiConnectionsPerPeerIDEnabled(bool enabled)
{
}

bool RemoteSessionBase::validateHTTPSTrackerCertificate() const
{
    return false;
}

void RemoteSessionBase::setValidateHTTPSTrackerCertificate(bool enabled)
{
}

bool RemoteSessionBase::isSSRFMitigationEnabled() const
{
    return false;
}

void RemoteSessionBase::setSSRFMitigationEnabled(bool enabled)
{
}

bool RemoteSessionBase::blockPeersOnPrivilegedPorts() const
{
    return false;
}

void RemoteSessionBase::setBlockPeersOnPrivilegedPorts(bool enabled)
{
}

bool RemoteSessionBase::isTrackerFilteringEnabled() const
{
    return false;
}

void RemoteSessionBase::setTrackerFilteringEnabled(bool enabled)
{
}

bool RemoteSessionBase::isExcludedFileNamesEnabled() const
{
    return false;
}

void RemoteSessionBase::setExcludedFileNamesEnabled(bool enabled)
{
}

QStringList RemoteSessionBase::excludedFileNames() const
{
    return {};
}

void RemoteSessionBase::setExcludedFileNames(const QStringList &newList)
{
}

bool RemoteSessionBase::isExcludeFilesWithoutExtensionEnabled() const
{
    return false;
}

void RemoteSessionBase::setExcludeFilesWithoutExtensionEnabled(bool enabled)
{
}

void RemoteSessionBase::applyFilenameFilter(const PathList &files, QList<BitTorrent::DownloadPriority> &priorities)
{
}

QStringList RemoteSessionBase::bannedIPs() const
{
    return {};
}

void RemoteSessionBase::setBannedIPs(const QStringList &newList)
{
}

ResumeDataStorageType RemoteSessionBase::resumeDataStorageType() const
{
    return {};
}

void RemoteSessionBase::setResumeDataStorageType(ResumeDataStorageType type)
{
}

bool RemoteSessionBase::isMergeTrackersEnabled() const
{
    return false;
}

void RemoteSessionBase::setMergeTrackersEnabled(bool enabled)
{
}

bool RemoteSessionBase::isStartPaused() const
{
    return false;
}

void RemoteSessionBase::setStartPaused(bool value)
{
}

TorrentContentRemoveOption RemoteSessionBase::torrentContentRemoveOption() const
{
    return {};
}

void RemoteSessionBase::setTorrentContentRemoveOption(TorrentContentRemoveOption option)
{
}

bool RemoteSessionBase::isRestored() const
{
    return false;
}

bool RemoteSessionBase::isPaused() const
{
    return false;
}

void RemoteSessionBase::pause()
{
}

void RemoteSessionBase::resume()
{
}

Torrent *RemoteSessionBase::getTorrent(const TorrentID &id) const
{
    return {};
}

Torrent *RemoteSessionBase::findTorrent(const InfoHash &infoHash) const
{
    return {};
}

QList<Torrent *> RemoteSessionBase::torrents() const
{
    return {};
}

qsizetype RemoteSessionBase::torrentsCount() const
{
    return 0;
}

const SessionStatus &RemoteSessionBase::status() const
{
    static const SessionStatus defaultValue {};
    return defaultValue;
}

const CacheStatus &RemoteSessionBase::cacheStatus() const
{
    static const CacheStatus defaultValue {};
    return defaultValue;
}

bool RemoteSessionBase::isListening() const
{
    return false;
}

void RemoteSessionBase::banIP(const QString &ip)
{
}

bool RemoteSessionBase::isKnownTorrent(const InfoHash &infoHash) const
{
    return false;
}

bool RemoteSessionBase::addTorrent(const TorrentDescriptor &torrentDescr, const AddTorrentParams &params)
{
    return false;
}

bool RemoteSessionBase::removeTorrent(const TorrentID &id, TorrentRemoveOption deleteOption)
{
    return false;
}

bool RemoteSessionBase::downloadMetadata(const TorrentDescriptor &torrentDescr)
{
    return false;
}

bool RemoteSessionBase::cancelDownloadMetadata(const TorrentID &id)
{
    return false;
}

void RemoteSessionBase::increaseTorrentsQueuePos(const QList<TorrentID> &ids)
{
}

void RemoteSessionBase::decreaseTorrentsQueuePos(const QList<TorrentID> &ids)
{
}

void RemoteSessionBase::topTorrentsQueuePos(const QList<TorrentID> &ids)
{
}

void RemoteSessionBase::bottomTorrentsQueuePos(const QList<TorrentID> &ids)
{
}

QString RemoteSessionBase::lastExternalIPv4Address() const
{
    return {};
}

QString RemoteSessionBase::lastExternalIPv6Address() const
{
    return {};
}

qint64 RemoteSessionBase::freeDiskSpace() const
{
    return 0;
}

}
