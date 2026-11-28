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
#include <QJsonDocument>
#include <QTimer>
#include <QUrlQuery>

#include "base/bittorrent/remote/remoteapiclient.h"
#include "base/global.h"
#include "base/path.h"
#include "base/utils/string.h"

using namespace Qt::Literals::StringLiterals;

namespace BitTorrent
{
    bool RemoteSession::prefBool(const QString &key, const bool defaultValue) const { return m_prefs.value(key).toBool(defaultValue); }
    int RemoteSession::prefInt(const QString &key, const int defaultValue) const { return m_prefs.value(key).toInt(defaultValue); }
    double RemoteSession::prefDouble(const QString &key, const double defaultValue) const { return m_prefs.value(key).toDouble(defaultValue); }
    QString RemoteSession::prefString(const QString &key) const { return m_prefs.value(key).toString(); }

    QStringList RemoteSession::prefStringList(const QString &key) const
    {
        const QJsonValue value = m_prefs.value(key);
        if (value.isArray())
        {
            QStringList result;
            for (const QJsonValue &entry : value.toArray())
                result.append(entry.toString());
            return result;
        }
        const QString text = value.toString();
        return text.isEmpty() ? QStringList() : text.split(u'\n', Qt::SkipEmptyParts);
    }

    void RemoteSession::storePref(const QString &key, const QJsonValue &value)
    {
        m_prefs.insert(key, value);
        if (!m_prefsTimer->isActive())
            m_prefsTimer->start();
    }

    void RemoteSession::loadPreferences()
    {
        m_api->get(u"/api/v2/app/preferences"_s, {}, [this](const bool ok, const QJsonDocument &doc, const QString &error)
        {
            if (ok)
            {
                m_prefs = doc.object();
                m_prefsLoaded = true;
                m_dlRateLimit = prefInt(u"dl_limit"_s);
                m_upRateLimit = prefInt(u"up_limit"_s);
                m_networkInterfaceAddress = prefString(u"current_interface_address"_s);
                m_refreshInterval = prefInt(u"refresh_interval"_s, 1500);
                m_shareLimits.ratioLimit = prefDouble(u"max_ratio"_s, DEFAULT_RATIO_LIMIT);
                m_shareLimits.seedingTimeLimit = prefInt(u"max_seeding_time"_s, DEFAULT_SEEDING_TIME_LIMIT);
                m_shareLimits.inactiveSeedingTimeLimit = prefInt(u"max_inactive_seeding_time"_s, DEFAULT_SEEDING_TIME_LIMIT);
            }
            else
            {
                qWarning("Remote preferences load failed: %s", qUtf8Printable(error));
            }
            poll();
        });
    }

    void RemoteSession::flushPreferences()
    {
        QUrlQuery form;
        form.addQueryItem(u"json"_s, QString::fromUtf8(QJsonDocument(m_prefs).toJson(QJsonDocument::Compact)));
        m_api->post(u"/api/v2/app/setPreferences"_s, form, [](const bool ok, const QString &error)
        {
            if (!ok)
                qWarning("Remote preferences save failed: %s", qUtf8Printable(error));
        });
    }

    Path RemoteSession::savePath() const { return Path(prefString(u"save_path"_s)); }
    void RemoteSession::setSavePath(const Path &path) { storePref(u"save_path"_s, path.data()); }
    Path RemoteSession::downloadPath() const { return Path(prefString(u"temp_path"_s)); }
    void RemoteSession::setDownloadPath(const Path &path) { storePref(u"temp_path"_s, path.data()); }
    bool RemoteSession::isDownloadPathEnabled() const { return prefBool(u"temp_path_enabled"_s); }
    void RemoteSession::setDownloadPathEnabled(const bool enabled) { storePref(u"temp_path_enabled"_s, enabled); }

    bool RemoteSession::isDHTEnabled() const { return prefBool(u"dht"_s, true); }
    void RemoteSession::setDHTEnabled(const bool enabled) { storePref(u"dht"_s, enabled); }
    bool RemoteSession::isPeXEnabled() const { return prefBool(u"pex"_s, true); }
    void RemoteSession::setPeXEnabled(const bool enabled) { storePref(u"pex"_s, enabled); }
    bool RemoteSession::isLSDEnabled() const { return prefBool(u"lsd"_s, true); }
    void RemoteSession::setLSDEnabled(const bool enabled) { storePref(u"lsd"_s, enabled); }
    int RemoteSession::encryption() const { return prefInt(u"encryption"_s); }
    void RemoteSession::setEncryption(const int state) { storePref(u"encryption"_s, state); }
    int RemoteSession::port() const { return prefInt(u"listen_port"_s, 6881); }
    void RemoteSession::setPort(const int value) { storePref(u"listen_port"_s, value); }
    int RemoteSession::maxConnections() const { return prefInt(u"max_connec"_s, 500); }
    void RemoteSession::setMaxConnections(const int max) { storePref(u"max_connec"_s, max); }
    int RemoteSession::maxConnectionsPerTorrent() const { return prefInt(u"max_connec_per_torrent"_s, 100); }
    void RemoteSession::setMaxConnectionsPerTorrent(const int max) { storePref(u"max_connec_per_torrent"_s, max); }
    int RemoteSession::maxUploads() const { return prefInt(u"max_uploads"_s, 20); }
    void RemoteSession::setMaxUploads(const int max) { storePref(u"max_uploads"_s, max); }
    int RemoteSession::maxUploadsPerTorrent() const { return prefInt(u"max_uploads_per_torrent"_s, 4); }
    void RemoteSession::setMaxUploadsPerTorrent(const int max) { storePref(u"max_uploads_per_torrent"_s, max); }

    bool RemoteSession::isQueueingSystemEnabled() const { return prefBool(u"queueing_enabled"_s); }
    void RemoteSession::setQueueingSystemEnabled(const bool enabled) { storePref(u"queueing_enabled"_s, enabled); }
    int RemoteSession::maxActiveDownloads() const { return prefInt(u"max_active_downloads"_s, 3); }
    void RemoteSession::setMaxActiveDownloads(const int max) { storePref(u"max_active_downloads"_s, max); }
    int RemoteSession::maxActiveUploads() const { return prefInt(u"max_active_uploads"_s, 3); }
    void RemoteSession::setMaxActiveUploads(const int max) { storePref(u"max_active_uploads"_s, max); }
    int RemoteSession::maxActiveTorrents() const { return prefInt(u"max_active_torrents"_s, 5); }
    void RemoteSession::setMaxActiveTorrents(const int max) { storePref(u"max_active_torrents"_s, max); }
    int RemoteSession::maxActiveCheckingTorrents() const { return prefInt(u"max_active_checking_torrents"_s, 1); }
    void RemoteSession::setMaxActiveCheckingTorrents(const int val) { storePref(u"max_active_checking_torrents"_s, val); }
    bool RemoteSession::ignoreSlowTorrentsForQueueing() const { return prefBool(u"dont_count_slow_torrents"_s); }
    void RemoteSession::setIgnoreSlowTorrentsForQueueing(const bool ignore) { storePref(u"dont_count_slow_torrents"_s, ignore); }
    int RemoteSession::downloadRateForSlowTorrents() const { return prefInt(u"slow_torrent_dl_rate_threshold"_s); }
    void RemoteSession::setDownloadRateForSlowTorrents(const int rateInKibiBytes) { storePref(u"slow_torrent_dl_rate_threshold"_s, rateInKibiBytes); }
    int RemoteSession::uploadRateForSlowTorrents() const { return prefInt(u"slow_torrent_ul_rate_threshold"_s); }
    void RemoteSession::setUploadRateForSlowTorrents(const int rateInKibiBytes) { storePref(u"slow_torrent_ul_rate_threshold"_s, rateInKibiBytes); }
    int RemoteSession::slowTorrentsInactivityTimer() const { return prefInt(u"slow_torrent_inactive_timer"_s); }
    void RemoteSession::setSlowTorrentsInactivityTimer(const int timeInSeconds) { storePref(u"slow_torrent_inactive_timer"_s, timeInSeconds); }

    bool RemoteSession::isAnonymousModeEnabled() const { return prefBool(u"anonymous_mode"_s); }
    void RemoteSession::setAnonymousModeEnabled(const bool enabled) { storePref(u"anonymous_mode"_s, enabled); }
    bool RemoteSession::isUTPRateLimited() const { return prefBool(u"limit_utp_rate"_s); }
    void RemoteSession::setUTPRateLimited(const bool limited) { storePref(u"limit_utp_rate"_s, limited); }
    bool RemoteSession::includeOverheadInLimits() const { return prefBool(u"limit_tcp_overhead"_s); }
    void RemoteSession::setIncludeOverheadInLimits(const bool include) { storePref(u"limit_tcp_overhead"_s, include); }
    bool RemoteSession::ignoreLimitsOnLAN() const { return !prefBool(u"limit_lan_peers"_s, true); }
    void RemoteSession::setIgnoreLimitsOnLAN(const bool ignore) { storePref(u"limit_lan_peers"_s, !ignore); }
    bool RemoteSession::isBandwidthSchedulerEnabled() const { return prefBool(u"scheduler_enabled"_s); }
    void RemoteSession::setBandwidthSchedulerEnabled(const bool enabled) { storePref(u"scheduler_enabled"_s, enabled); }

    BTProtocol RemoteSession::btProtocol() const { return static_cast<BTProtocol>(prefInt(u"bittorrent_protocol"_s)); }
    void RemoteSession::setBTProtocol(const BTProtocol protocol) { storePref(u"bittorrent_protocol"_s, static_cast<int>(protocol)); }
    bool RemoteSession::isPreallocationEnabled() const { return prefBool(u"preallocate_all"_s); }
    void RemoteSession::setPreallocationEnabled(const bool enabled) { storePref(u"preallocate_all"_s, enabled); }
    bool RemoteSession::isAppendExtensionEnabled() const { return prefBool(u"incomplete_files_ext"_s); }
    void RemoteSession::setAppendExtensionEnabled(const bool enabled) { storePref(u"incomplete_files_ext"_s, enabled); }
    bool RemoteSession::isUnwantedFolderEnabled() const { return prefBool(u"use_unwanted_folder"_s); }
    void RemoteSession::setUnwantedFolderEnabled(const bool enabled) { storePref(u"use_unwanted_folder"_s, enabled); }
    bool RemoteSession::isMergeTrackersEnabled() const { return prefBool(u"merge_trackers"_s); }
    void RemoteSession::setMergeTrackersEnabled(const bool enabled) { storePref(u"merge_trackers"_s, enabled); }
    bool RemoteSession::isTrackerFilteringEnabled() const { return prefBool(u"ip_filter_trackers"_s); }
    void RemoteSession::setTrackerFilteringEnabled(const bool enabled) { storePref(u"ip_filter_trackers"_s, enabled); }

    Torrent::StopCondition RemoteSession::torrentStopCondition() const
    {
        return Utils::String::toEnum(prefString(u"torrent_stop_condition"_s), Torrent::StopCondition::None);
    }

    void RemoteSession::setTorrentStopCondition(const Torrent::StopCondition stopCondition)
    {
        storePref(u"torrent_stop_condition"_s, Utils::String::fromEnum(stopCondition));
    }

    TorrentContentLayout RemoteSession::torrentContentLayout() const
    {
        return Utils::String::toEnum(prefString(u"torrent_content_layout"_s), TorrentContentLayout::Original);
    }

    void RemoteSession::setTorrentContentLayout(const TorrentContentLayout value)
    {
        storePref(u"torrent_content_layout"_s, Utils::String::fromEnum(value));
    }

    bool RemoteSession::isAutoTMMDisabledByDefault() const { return !prefBool(u"auto_tmm_enabled"_s, true); }
    void RemoteSession::setAutoTMMDisabledByDefault(const bool value) { storePref(u"auto_tmm_enabled"_s, !value); }
    bool RemoteSession::isDisableAutoTMMWhenCategoryChanged() const { return !prefBool(u"torrent_changed_tmm_enabled"_s, true); }
    void RemoteSession::setDisableAutoTMMWhenCategoryChanged(const bool value) { storePref(u"torrent_changed_tmm_enabled"_s, !value); }
    bool RemoteSession::isDisableAutoTMMWhenDefaultSavePathChanged() const { return !prefBool(u"save_path_changed_tmm_enabled"_s, true); }
    void RemoteSession::setDisableAutoTMMWhenDefaultSavePathChanged(const bool value) { storePref(u"save_path_changed_tmm_enabled"_s, !value); }
    bool RemoteSession::isDisableAutoTMMWhenCategorySavePathChanged() const { return !prefBool(u"category_changed_tmm_enabled"_s, true); }
    void RemoteSession::setDisableAutoTMMWhenCategorySavePathChanged(const bool value) { storePref(u"category_changed_tmm_enabled"_s, !value); }
    bool RemoteSession::useCategoryPathsInManualMode() const { return prefBool(u"use_category_paths_in_manual_mode"_s); }
    void RemoteSession::setUseCategoryPathsInManualMode(const bool value) { storePref(u"use_category_paths_in_manual_mode"_s, value); }

    bool RemoteSession::isTorrentFileBackupEnabled() const { return prefBool(u"torrent_files_backup_enabled"_s); }
    void RemoteSession::setTorrentFileBackupEnabled(const bool enabled) { storePref(u"torrent_files_backup_enabled"_s, enabled); }
    Path RemoteSession::torrentBackupDirectory() const { return Path(prefString(u"torrent_files_backup_dir"_s)); }
    void RemoteSession::setTorrentBackupDirectory(const Path &path) { storePref(u"torrent_files_backup_dir"_s, path.data()); }
    bool RemoteSession::isFinishedTorrentBackupDirectoryEnabled() const { return prefBool(u"torrent_files_finished_backup_dir_enabled"_s); }
    void RemoteSession::setFinishedTorrentBackupDirectoryEnabled(const bool enabled) { storePref(u"torrent_files_finished_backup_dir_enabled"_s, enabled); }
    Path RemoteSession::finishedTorrentBackupDirectory() const { return Path(prefString(u"torrent_files_finished_backup_dir"_s)); }
    void RemoteSession::setFinishedTorrentBackupDirectory(const Path &path) { storePref(u"torrent_files_finished_backup_dir"_s, path.data()); }
    bool RemoteSession::removeTorrentFileBackup() const { return prefBool(u"remove_torrent_file_backup"_s); }
    void RemoteSession::setRemoveTorrentFileBackup(const bool remove) { storePref(u"remove_torrent_file_backup"_s, remove); }
    bool RemoteSession::isExcludedFileNamesEnabled() const { return prefBool(u"excluded_file_names_enabled"_s); }
    void RemoteSession::setExcludedFileNamesEnabled(const bool enabled) { storePref(u"excluded_file_names_enabled"_s, enabled); }
    QStringList RemoteSession::excludedFileNames() const { return prefStringList(u"excluded_file_names"_s); }
    void RemoteSession::setExcludedFileNames(const QStringList &newList) { storePref(u"excluded_file_names"_s, newList.join(u'\n')); }
    bool RemoteSession::isExcludeFilesWithoutExtensionEnabled() const { return prefBool(u"exclude_files_without_extension"_s); }
    void RemoteSession::setExcludeFilesWithoutExtensionEnabled(const bool enabled) { storePref(u"exclude_files_without_extension"_s, enabled); }

    bool RemoteSession::isIPFilteringEnabled() const { return prefBool(u"ip_filter_enabled"_s); }
    void RemoteSession::setIPFilteringEnabled(const bool enabled) { storePref(u"ip_filter_enabled"_s, enabled); }
    Path RemoteSession::IPFilterFile() const { return Path(prefString(u"ip_filter_path"_s)); }
    void RemoteSession::setIPFilterFile(const Path &path) { storePref(u"ip_filter_path"_s, path.data()); }
    bool RemoteSession::isProxyPeerConnectionsEnabled() const { return prefBool(u"proxy_peer_connections"_s); }
    void RemoteSession::setProxyPeerConnectionsEnabled(const bool enabled) { storePref(u"proxy_peer_connections"_s, enabled); }

    int RemoteSession::altGlobalDownloadSpeedLimit() const { return prefInt(u"alt_dl_limit"_s); }
    void RemoteSession::setAltGlobalDownloadSpeedLimit(const int limit) { storePref(u"alt_dl_limit"_s, limit); }
    int RemoteSession::altGlobalUploadSpeedLimit() const { return prefInt(u"alt_up_limit"_s); }
    void RemoteSession::setAltGlobalUploadSpeedLimit(const int limit) { storePref(u"alt_up_limit"_s, limit); }

    int RemoteSession::globalDownloadSpeedLimit() const { return m_dlRateLimit; }
    int RemoteSession::globalUploadSpeedLimit() const { return m_upRateLimit; }
    bool RemoteSession::isAltGlobalSpeedLimitEnabled() const { return m_altSpeed; }

    void RemoteSession::setGlobalDownloadSpeedLimit(const int limit)
    {
        QUrlQuery form;
        form.addQueryItem(u"limit"_s, QString::number(limit));
        postCommand(u"/api/v2/transfer/setDownloadLimit"_s, form);
        m_dlRateLimit = limit;
    }

    void RemoteSession::setGlobalUploadSpeedLimit(const int limit)
    {
        QUrlQuery form;
        form.addQueryItem(u"limit"_s, QString::number(limit));
        postCommand(u"/api/v2/transfer/setUploadLimit"_s, form);
        m_upRateLimit = limit;
    }

    void RemoteSession::setAltGlobalSpeedLimitEnabled(const bool enabled)
    {
        if (m_altSpeed == enabled)
            return;
        m_altSpeed = enabled;
        postCommand(u"/api/v2/transfer/toggleSpeedLimitsMode"_s);
    }

    bool RemoteSession::isAddTrackersEnabled() const { return prefBool(u"add_trackers_enabled"_s); }
    void RemoteSession::setAddTrackersEnabled(const bool enabled) { storePref(u"add_trackers_enabled"_s, enabled); }
    QString RemoteSession::additionalTrackers() const { return prefString(u"add_trackers"_s); }
    void RemoteSession::setAdditionalTrackers(const QString &trackers) { storePref(u"add_trackers"_s, trackers); }
    bool RemoteSession::isAddTrackersFromURLEnabled() const { return prefBool(u"add_trackers_from_url_enabled"_s); }
    void RemoteSession::setAddTrackersFromURLEnabled(const bool enabled) { storePref(u"add_trackers_from_url_enabled"_s, enabled); }
    QString RemoteSession::additionalTrackersURL() const { return prefString(u"add_trackers_url"_s); }
    void RemoteSession::setAdditionalTrackersURL(const QString &url) { storePref(u"add_trackers_url"_s, url); }
    QString RemoteSession::additionalTrackersFromURL() const { return prefString(u"add_trackers_url_list"_s); }
    bool RemoteSession::isTrackerEnabled() const { return prefBool(u"enable_embedded_tracker"_s); }
    void RemoteSession::setTrackerEnabled(const bool enabled) { storePref(u"enable_embedded_tracker"_s, enabled); }

    bool RemoteSession::isPerformanceWarningEnabled() const { return prefBool(u"performance_warning"_s, true); }
    void RemoteSession::setPerformanceWarningEnabled(const bool enable) { storePref(u"performance_warning"_s, enable); }
    bool RemoteSession::isAddTorrentStopped() const { return prefBool(u"add_stopped_enabled"_s); }
    void RemoteSession::setAddTorrentStopped(const bool value) { storePref(u"add_stopped_enabled"_s, value); }
    bool RemoteSession::isAddTorrentToQueueTop() const { return prefBool(u"add_to_top_of_queue"_s); }
    void RemoteSession::setAddTorrentToQueueTop(const bool value) { storePref(u"add_to_top_of_queue"_s, value); }

    const ShareLimits &RemoteSession::shareLimits() const { return m_shareLimits; }

    void RemoteSession::setShareLimits(ShareLimits shareLimits)
    {
        m_shareLimits = shareLimits;
        storePref(u"max_ratio"_s, shareLimits.ratioLimit);
        storePref(u"max_seeding_time"_s, shareLimits.seedingTimeLimit);
        storePref(u"max_inactive_seeding_time"_s, shareLimits.inactiveSeedingTimeLimit);
        storePref(u"max_ratio_act"_s, static_cast<int>(shareLimits.action));
        storePref(u"share_limits_mode"_s, Utils::String::fromEnum(shareLimits.mode));
    }

    QStringList RemoteSession::bannedIPs() const { return prefStringList(u"banned_IPs"_s); }
    void RemoteSession::setBannedIPs(const QStringList &newList) { storePref(u"banned_IPs"_s, newList.join(u'\n')); }

    int RemoteSession::downloadSpeedLimit() const { return m_dlRateLimit; }
    void RemoteSession::setDownloadSpeedLimit(const int limit) { setGlobalDownloadSpeedLimit(limit); }
    int RemoteSession::uploadSpeedLimit() const { return m_upRateLimit; }
    void RemoteSession::setUploadSpeedLimit(const int limit) { setGlobalUploadSpeedLimit(limit); }

    QString RemoteSession::networkInterfaceAddress() const { return m_networkInterfaceAddress; }
    int RemoteSession::refreshInterval() const { return m_refreshInterval; }
    void RemoteSession::setRefreshInterval(const int value) { storePref(u"refresh_interval"_s, value); m_refreshInterval = value; }

    bool RemoteSession::isI2PEnabled() const { return prefBool(u"i2p_enabled"_s); }
    void RemoteSession::setI2PEnabled(const bool enabled) { storePref(u"i2p_enabled"_s, enabled); }
    QString RemoteSession::I2PAddress() const { return prefString(u"i2p_address"_s); }
    void RemoteSession::setI2PAddress(const QString &address) { storePref(u"i2p_address"_s, address); }
    int RemoteSession::I2PPort() const { return prefInt(u"i2p_port"_s); }
    void RemoteSession::setI2PPort(const int port) { storePref(u"i2p_port"_s, port); }
    bool RemoteSession::I2PMixedMode() const { return prefBool(u"i2p_mixed_mode"_s); }
    void RemoteSession::setI2PMixedMode(const bool enabled) { storePref(u"i2p_mixed_mode"_s, enabled); }
    bool RemoteSession::isI2PPeXEnabled() const { return prefBool(u"i2p_pex_enabled"_s); }
    void RemoteSession::setI2PPeXEnabled(const bool enabled) { storePref(u"i2p_pex_enabled"_s, enabled); }
}
