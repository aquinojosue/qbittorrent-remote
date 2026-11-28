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

#include <QHash>
#include <QJsonObject>
#include <QNetworkCookie>
#include <QJsonValue>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QUrlQuery>

#include "base/bittorrent/remote/remoteapiclient.h"
#include "base/bittorrent/remote/remotesessionbase.h"
#include "base/bittorrent/session.h"
#include "base/bittorrent/sessionstatus.h"

class QTimer;
class QUrlQuery;

namespace BitTorrent
{
    class RemoteApiClient;
    class RemoteTorrent;

    // A BitTorrent::Session implementation backed by a remote qBittorrent WebUI API.
    // It mirrors the server's state via sync/maindata and forwards user actions over
    // the API, so the existing native GUI operates the remote instance directly.
    class RemoteSession final : public RemoteSessionBase
    {
        Q_OBJECT
        Q_DISABLE_COPY_MOVE(RemoteSession)

    public:
        RemoteSession(const QUrl &baseUrl, const QString &username, const QString &password,
            bool ignoreTlsErrors, QObject *parent = nullptr);

        void start();
        void postCommand(const QString &path, const QUrlQuery &form = {});
        // Apply cookies/UA captured by the embedded browser after a WAF/proxy login.
        void setWafSession(const QList<QNetworkCookie> &cookies, const QString &userAgent);
        QUrl serverUrl() const;
        bool ignoreTlsErrors() const;
        void getJson(const QString &path, const QUrlQuery &query, const RemoteApiClient::JsonCallback &callback);

        Path savePath() const override;
        void setSavePath(const Path &path) override;
        Path downloadPath() const override;
        bool isDownloadPathEnabled() const override;

        QStringList categories() const override;
        TagSet tags() const override;
        bool hasTag(const Tag &tag) const override;
        bool addCategory(const QString &name, const CategoryOptions &options = {}) override;
        bool removeCategory(const QString &name) override;
        bool addTag(const Tag &tag) override;
        bool removeTag(const Tag &tag) override;

        int globalDownloadSpeedLimit() const override;
        void setGlobalDownloadSpeedLimit(int limit) override;
        int globalUploadSpeedLimit() const override;
        void setGlobalUploadSpeedLimit(int limit) override;
        bool isAltGlobalSpeedLimitEnabled() const override;
        void setAltGlobalSpeedLimitEnabled(bool enabled) override;

        bool isRestored() const override;
        bool isPaused() const override;
        void pause() override;
        void resume() override;
        void banIP(const QString &ip) override;

        Torrent *getTorrent(const TorrentID &id) const override;
        Torrent *findTorrent(const InfoHash &infoHash) const override;
        QList<Torrent *> torrents() const override;
        qsizetype torrentsCount() const override;
        const SessionStatus &status() const override;
        bool isListening() const override;

        bool removeTorrent(const TorrentID &id, TorrentRemoveOption deleteOption = TorrentRemoveOption::KeepContent) override;
        bool addTorrent(const TorrentDescriptor &torrentDescr, const AddTorrentParams &params = {}) override;
        bool isKnownTorrent(const InfoHash &infoHash) const override;
        void reannounceToAllTrackers() const override;
        qlonglong freeDiskSpace() const override;
        QString lastExternalIPv4Address() const override;
        QString lastExternalIPv6Address() const override;

        CategoryOptions categoryOptions(const QString &categoryName) const override;
        bool setCategoryOptions(const QString &categoryName, const CategoryOptions &options) override;
        Path categorySavePath(const QString &categoryName) const override;
        Path categorySavePath(const QString &categoryName, const CategoryOptions &options) const override;
        Path categoryDownloadPath(const QString &categoryName) const override;
        Path categoryDownloadPath(const QString &categoryName, const CategoryOptions &options) const override;
        ShareLimits categoryShareLimits(const QString &categoryName) const override;
        Path suggestedSavePath(const QString &categoryName, std::optional<bool> useAutoTMM) const override;
        Path suggestedDownloadPath(const QString &categoryName, std::optional<bool> useAutoTMM) const override;
        void applyFilenameFilter(const PathList &files, QList<DownloadPriority> &priorities) override;

        QStringList bannedIPs() const override;
        void setBannedIPs(const QStringList &newList) override;
        int downloadSpeedLimit() const override;
        void setDownloadSpeedLimit(int limit) override;
        int uploadSpeedLimit() const override;
        void setUploadSpeedLimit(int limit) override;
        QString networkInterfaceAddress() const override;
        int refreshInterval() const override;
        void setRefreshInterval(int value) override;
        bool cancelDownloadMetadata(const TorrentID &id) override;

        bool isI2PEnabled() const override;
        void setI2PEnabled(bool enabled) override;
        QString I2PAddress() const override;
        void setI2PAddress(const QString &address) override;
        int I2PPort() const override;
        void setI2PPort(int port) override;
        bool I2PMixedMode() const override;
        void setI2PMixedMode(bool enabled) override;
        bool isI2PPeXEnabled() const override;
        void setI2PPeXEnabled(bool enabled) override;

        void increaseTorrentsQueuePos(const QList<TorrentID> &ids) override;
        void decreaseTorrentsQueuePos(const QList<TorrentID> &ids) override;
        void topTorrentsQueuePos(const QList<TorrentID> &ids) override;
        void bottomTorrentsQueuePos(const QList<TorrentID> &ids) override;

        bool isDHTEnabled() const override;
        void setDHTEnabled(bool enabled) override;
        bool isPeXEnabled() const override;
        void setPeXEnabled(bool enabled) override;
        bool isLSDEnabled() const override;
        void setLSDEnabled(bool enabled) override;
        int encryption() const override;
        void setEncryption(int state) override;
        int port() const override;
        void setPort(int port) override;
        int maxConnections() const override;
        void setMaxConnections(int max) override;
        int maxConnectionsPerTorrent() const override;
        void setMaxConnectionsPerTorrent(int max) override;
        int maxUploads() const override;
        void setMaxUploads(int max) override;
        int maxUploadsPerTorrent() const override;
        void setMaxUploadsPerTorrent(int max) override;

        bool isQueueingSystemEnabled() const override;
        void setQueueingSystemEnabled(bool enabled) override;
        int maxActiveDownloads() const override;
        void setMaxActiveDownloads(int max) override;
        int maxActiveUploads() const override;
        void setMaxActiveUploads(int max) override;
        int maxActiveTorrents() const override;
        void setMaxActiveTorrents(int max) override;
        int maxActiveCheckingTorrents() const override;
        void setMaxActiveCheckingTorrents(int val) override;
        bool ignoreSlowTorrentsForQueueing() const override;
        void setIgnoreSlowTorrentsForQueueing(bool ignore) override;
        int downloadRateForSlowTorrents() const override;
        void setDownloadRateForSlowTorrents(int rateInKibiBytes) override;
        int uploadRateForSlowTorrents() const override;
        void setUploadRateForSlowTorrents(int rateInKibiBytes) override;
        int slowTorrentsInactivityTimer() const override;
        void setSlowTorrentsInactivityTimer(int timeInSeconds) override;

        bool isAnonymousModeEnabled() const override;
        void setAnonymousModeEnabled(bool enabled) override;
        bool isUTPRateLimited() const override;
        void setUTPRateLimited(bool limited) override;
        bool includeOverheadInLimits() const override;
        void setIncludeOverheadInLimits(bool include) override;
        bool ignoreLimitsOnLAN() const override;
        void setIgnoreLimitsOnLAN(bool ignore) override;
        bool isBandwidthSchedulerEnabled() const override;
        void setBandwidthSchedulerEnabled(bool enabled) override;

        BTProtocol btProtocol() const override;
        void setBTProtocol(BTProtocol protocol) override;
        bool isPreallocationEnabled() const override;
        void setPreallocationEnabled(bool enabled) override;
        bool isAppendExtensionEnabled() const override;
        void setAppendExtensionEnabled(bool enabled) override;
        bool isUnwantedFolderEnabled() const override;
        void setUnwantedFolderEnabled(bool enabled) override;
        bool isMergeTrackersEnabled() const override;
        void setMergeTrackersEnabled(bool enabled) override;
        bool isTrackerFilteringEnabled() const override;
        void setTrackerFilteringEnabled(bool enabled) override;
        Torrent::StopCondition torrentStopCondition() const override;
        void setTorrentStopCondition(Torrent::StopCondition stopCondition) override;
        TorrentContentLayout torrentContentLayout() const override;
        void setTorrentContentLayout(TorrentContentLayout value) override;

        bool isAutoTMMDisabledByDefault() const override;
        void setAutoTMMDisabledByDefault(bool value) override;
        bool isDisableAutoTMMWhenCategoryChanged() const override;
        void setDisableAutoTMMWhenCategoryChanged(bool value) override;
        bool isDisableAutoTMMWhenDefaultSavePathChanged() const override;
        void setDisableAutoTMMWhenDefaultSavePathChanged(bool value) override;
        bool isDisableAutoTMMWhenCategorySavePathChanged() const override;
        void setDisableAutoTMMWhenCategorySavePathChanged(bool value) override;
        bool useCategoryPathsInManualMode() const override;
        void setUseCategoryPathsInManualMode(bool value) override;

        bool isTorrentFileBackupEnabled() const override;
        void setTorrentFileBackupEnabled(bool enabled) override;
        Path torrentBackupDirectory() const override;
        void setTorrentBackupDirectory(const Path &path) override;
        bool isFinishedTorrentBackupDirectoryEnabled() const override;
        void setFinishedTorrentBackupDirectoryEnabled(bool enabled) override;
        Path finishedTorrentBackupDirectory() const override;
        void setFinishedTorrentBackupDirectory(const Path &path) override;
        bool removeTorrentFileBackup() const override;
        void setRemoveTorrentFileBackup(bool remove) override;
        bool isExcludedFileNamesEnabled() const override;
        void setExcludedFileNamesEnabled(bool enabled) override;
        QStringList excludedFileNames() const override;
        void setExcludedFileNames(const QStringList &newList) override;
        bool isExcludeFilesWithoutExtensionEnabled() const override;
        void setExcludeFilesWithoutExtensionEnabled(bool enabled) override;

        bool isIPFilteringEnabled() const override;
        void setIPFilteringEnabled(bool enabled) override;
        Path IPFilterFile() const override;
        void setIPFilterFile(const Path &path) override;
        bool isProxyPeerConnectionsEnabled() const override;
        void setProxyPeerConnectionsEnabled(bool enabled) override;

        int altGlobalDownloadSpeedLimit() const override;
        void setAltGlobalDownloadSpeedLimit(int limit) override;
        int altGlobalUploadSpeedLimit() const override;
        void setAltGlobalUploadSpeedLimit(int limit) override;

        bool isAddTrackersEnabled() const override;
        void setAddTrackersEnabled(bool enabled) override;
        QString additionalTrackers() const override;
        void setAdditionalTrackers(const QString &trackers) override;
        bool isAddTrackersFromURLEnabled() const override;
        void setAddTrackersFromURLEnabled(bool enabled) override;
        QString additionalTrackersURL() const override;
        void setAdditionalTrackersURL(const QString &url) override;
        QString additionalTrackersFromURL() const override;
        bool isTrackerEnabled() const override;
        void setTrackerEnabled(bool enabled) override;

        bool isPerformanceWarningEnabled() const override;
        void setPerformanceWarningEnabled(bool enable) override;
        bool isAddTorrentStopped() const override;
        void setAddTorrentStopped(bool value) override;
        bool isAddTorrentToQueueTop() const override;
        void setAddTorrentToQueueTop(bool value) override;

        const ShareLimits &shareLimits() const override;
        void setShareLimits(ShareLimits shareLimits) override;

        void setDownloadPath(const Path &path) override;
        void setDownloadPathEnabled(bool enabled) override;

    signals:
        // The server answered with a login/WAF page instead of the API. The GUI must
        // reopen the embedded browser so the user can authenticate, then call
        // setWafSession() with the captured cookies.
        void wafAuthenticationRequired();

    private:
        void notifyWafRequired();
        bool prefBool(const QString &key, bool defaultValue = false) const;
        int prefInt(const QString &key, int defaultValue = 0) const;
        double prefDouble(const QString &key, double defaultValue = 0) const;
        QString prefString(const QString &key) const;
        QStringList prefStringList(const QString &key) const;
        void storePref(const QString &key, const QJsonValue &value);
        void loadPreferences();
        void flushPreferences();

        void login();
        void poll();
        void handleMainData(const QJsonObject &data);
        void sendQueueCommand(const QString &path, const QList<TorrentID> &ids);
        void requestLog();

        RemoteApiClient *m_api = nullptr;
        QTimer *m_pollTimer = nullptr;
        QTimer *m_prefsTimer = nullptr;
        QTimer *m_logTimer = nullptr;
        int m_logId = -1;
        QJsonObject m_prefs;
        bool m_prefsLoaded = false;
        ShareLimits m_shareLimits;
        QHash<QString, CategoryOptions> m_categoryOptions;
        QStringList m_bannedIPs;
        QString m_networkInterfaceAddress;
        int m_refreshInterval = 1500;
        int m_peerLogId = -1;
        QHash<QString, RemoteTorrent *> m_torrents;
        SessionStatus m_status;
        QStringList m_categories;
        TagSet m_tags;
        QString m_savePath;
        QString m_downloadPath;
        int m_rid = 0;
        bool m_restored = false;
        bool m_paused = false;
        bool m_listening = false;
        bool m_started = false;
        bool m_wafNotified = false;
        bool m_ignoreTlsErrors = false;
        bool m_altSpeed = false;
        int m_dlRateLimit = 0;
        int m_upRateLimit = 0;
        qlonglong m_freeDiskSpace = -1;
        QString m_extIPv4;
        QString m_extIPv6;
    };
}
