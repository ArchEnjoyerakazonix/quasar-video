#pragma once

#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QThreadPool>
#include <QTimer>
#include <QVariantList>
#include <QVector>
#include <atomic>
#include <memory>

struct LibraryNode {
    bool isFolder = false;
    QString name;
    QString displayName;
    QString cleanTitle;
    QString badge;
    QString extension;
    QString path;
    QString relPath;
    int depth = 0;
    bool expanded = true;
    int videoCount = 0;
    int watchedCount = 0;
    double duration = 0.0;
    double position = 0.0;
    bool watched = false;
    int flatIndex = -1;
};

struct FolderScanItem {
    bool isFolder = false;
    QString name;
    QString displayName;
    QString cleanTitle;
    QString badge;
    QString extension;
    QString path;
    QString relPath;
    int depth = 0;
    int videoCount = 0;
    QVector<FolderScanItem> children;
};

struct VideoMeta {
    double position = 0.0;
    double duration = 0.0;
    bool watched = false;
    qint64 lastPlayed = 0;
};

struct RecentFolder {
    QString name;
    QString path;
    int videoCount = 0;
    qint64 lastOpened = 0;
};

class LibraryListModel : public QAbstractListModel {
    Q_OBJECT

public:
    enum Roles {
        IsFolderRole = Qt::UserRole + 1,
        NameRole,
        DisplayNameRole,
        CleanTitleRole,
        BadgeRole,
        ExtensionRole,
        PathRole,
        RelPathRole,
        DepthRole,
        ExpandedRole,
        VideoCountRole,
        WatchedCountRole,
        DurationRole,
        PositionRole,
        ProgressRole,
        WatchedRole,
        IsCurrentRole,
        FlatIndexRole
    };

    explicit LibraryListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE int rowForFlatIndex(int flatIndex) const;

    void setItems(const QVector<LibraryNode> &items, const QString &currentPath);
    void setCurrentPath(const QString &currentPath);
    void updateVideoMeta(const QString &path, const VideoMeta &meta);
    void updateFolderStats(const QHash<QString, QPair<int, int>> &folderCounts);

private:
    QVector<LibraryNode> m_items;
    QString m_currentPath;
};

class LibraryManager : public QObject {
    Q_OBJECT

    Q_PROPERTY(LibraryListModel *model READ model CONSTANT)
    Q_PROPERTY(QString rootFolder READ rootFolder NOTIFY libraryChanged)
    Q_PROPERTY(QString rootFolderName READ rootFolderName NOTIFY libraryChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(bool mp4Only READ mp4Only WRITE setMp4Only NOTIFY filterChanged)
    Q_PROPERTY(bool unwatchedOnly READ unwatchedOnly WRITE setUnwatchedOnly NOTIFY filterChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY filterChanged)

    Q_PROPERTY(int totalVideos READ totalVideos NOTIFY statsChanged)
    Q_PROPERTY(int watchedVideos READ watchedVideos NOTIFY statsChanged)
    Q_PROPERTY(double totalDuration READ totalDuration NOTIFY statsChanged)
    Q_PROPERTY(double remainingDuration READ remainingDuration NOTIFY statsChanged)

    Q_PROPERTY(QString currentVideoPath READ currentVideoPath NOTIFY currentVideoChanged)
    Q_PROPERTY(QString currentVideoTitle READ currentVideoTitle NOTIFY currentVideoChanged)
    Q_PROPERTY(QString currentVideoCleanTitle READ currentVideoCleanTitle NOTIFY currentVideoChanged)
    Q_PROPERTY(QString currentVideoBadge READ currentVideoBadge NOTIFY currentVideoChanged)
    Q_PROPERTY(QString currentVideoFolder READ currentVideoFolder NOTIFY currentVideoChanged)
    Q_PROPERTY(int currentVideoIndex READ currentVideoIndex NOTIFY currentVideoChanged)
    Q_PROPERTY(bool hasNext READ hasNext NOTIFY currentVideoChanged)
    Q_PROPERTY(bool hasPrev READ hasPrev NOTIFY currentVideoChanged)

    Q_PROPERTY(bool autoNext READ autoNext WRITE setAutoNext NOTIFY settingsChanged)
    Q_PROPERTY(bool sidebarOpen READ sidebarOpen WRITE setSidebarOpen NOTIFY settingsChanged)
    Q_PROPERTY(int sidebarWidth READ sidebarWidth WRITE setSidebarWidth NOTIFY settingsChanged)
    Q_PROPERTY(double savedVolume READ savedVolume WRITE setSavedVolume NOTIFY settingsChanged)
    Q_PROPERTY(double savedSpeed READ savedSpeed WRITE setSavedSpeed NOTIFY settingsChanged)
    Q_PROPERTY(QString savedQualityProfile READ savedQualityProfile WRITE setSavedQualityProfile NOTIFY settingsChanged)
    Q_PROPERTY(QString savedHwdecMode READ savedHwdecMode WRITE setSavedHwdecMode NOTIFY settingsChanged)
    Q_PROPERTY(bool savedPitchCorrection READ savedPitchCorrection WRITE setSavedPitchCorrection NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList recentFolders READ recentFolders NOTIFY recentFoldersChanged)

public:
    explicit LibraryManager(QObject *parent = nullptr);
    ~LibraryManager() override;

    LibraryListModel *model() { return &m_model; }
    QString rootFolder() const { return m_rootFolder; }
    QString rootFolderName() const;
    bool scanning() const { return m_scanning; }
    bool mp4Only() const { return m_mp4Only; }
    bool unwatchedOnly() const { return m_unwatchedOnly; }
    QString searchQuery() const { return m_searchQuery; }

    int totalVideos() const { return m_flatVideos.size(); }
    int watchedVideos() const { return m_watchedCount; }
    double totalDuration() const { return m_totalDuration; }
    double remainingDuration() const { return m_remainingDuration; }

    QString currentVideoPath() const { return m_currentVideoPath; }
    QString currentVideoTitle() const;
    QString currentVideoCleanTitle() const;
    QString currentVideoBadge() const;
    QString currentVideoFolder() const;
    int currentVideoIndex() const { return m_currentIndex; }
    bool hasNext() const { return m_currentIndex >= 0 && m_currentIndex + 1 < m_flatVideos.size(); }
    bool hasPrev() const { return m_currentIndex > 0 && m_currentIndex < m_flatVideos.size(); }

    bool autoNext() const { return m_autoNext; }
    bool sidebarOpen() const { return m_sidebarOpen; }
    int sidebarWidth() const { return m_sidebarWidth; }
    double savedVolume() const { return m_savedVolume; }
    double savedSpeed() const { return m_savedSpeed; }
    QString savedQualityProfile() const { return m_savedQualityProfile; }
    QString savedHwdecMode() const { return m_savedHwdecMode; }
    bool savedPitchCorrection() const { return m_savedPitchCorrection; }
    QVariantList recentFolders() const;

    void setMp4Only(bool mp4Only);
    void setUnwatchedOnly(bool unwatchedOnly);
    void setSearchQuery(const QString &query);

    void setAutoNext(bool autoNext);
    void setSidebarOpen(bool open);
    void setSidebarWidth(int width);
    void setSavedVolume(double vol);
    void setSavedSpeed(double spd);
    void setSavedQualityProfile(const QString &profile);
    void setSavedHwdecMode(const QString &mode);
    void setSavedPitchCorrection(bool enabled);

    Q_INVOKABLE void openPath(const QString &rawPath);
    Q_INVOKABLE void openFolder(const QString &folderPath, const QString &preferredVideo = QString());
    Q_INVOKABLE void rescan();
    Q_INVOKABLE void selectVideo(const QString &videoPath, bool autoPlay = true);
    Q_INVOKABLE void nextVideo();
    Q_INVOKABLE void prevVideo();
    Q_INVOKABLE void jumpToNextUnwatched();
    Q_INVOKABLE void toggleFolderExpanded(const QString &folderPath);
    Q_INVOKABLE void expandAll();
    Q_INVOKABLE void collapseAll();
    Q_INVOKABLE void toggleWatched(const QString &videoPath);
    Q_INVOKABLE void resetProgress(const QString &videoPath);
    Q_INVOKABLE void markFolderWatched(const QString &folderPath, bool watched);
    Q_INVOKABLE void updateProgress(const QString &videoPath, double position, double duration);
    Q_INVOKABLE void saveState();
    Q_INVOKABLE void restoreLastSession();

    static bool isSupportedVideoFile(const QString &fileName, bool mp4Only);
    static QPair<QString, QString> parseBadgeAndTitle(const QString &rawName, bool isFolder);

signals:
    void libraryChanged();
    void scanningChanged();
    void filterChanged();
    void statsChanged();
    void currentVideoChanged();
    void settingsChanged();
    void recentFoldersChanged();
    void openVideoRequested(const QString &path, double startPos, bool autoPlay);
    void toastMessage(const QString &icon, const QString &text);

private:
    void loadState();
    void startScan(const QString &folderPath);
    void rebuildVisibleList();
    void expandAncestorsOf(const QString &videoPath);
    void recomputeStats();
    void startDurationProbing();
    void cancelDurationProbing();
    void touchRecentFolder(const QString &folderPath, int videoCount);

    QString m_stateFilePath;
    QString m_rootFolder;
    QString m_pendingPreferredVideo;
    bool m_scanning = false;
    bool m_mp4Only = true;
    bool m_unwatchedOnly = false;
    QString m_searchQuery;

    FolderScanItem m_rootTree;
    QVector<QString> m_flatVideos;
    QSet<QString> m_expandedFolders;
    QHash<QString, VideoMeta> m_videoMeta;
    QVector<RecentFolder> m_recentFolders;

    QString m_lastVideoPath;
    QString m_currentVideoPath;
    int m_currentIndex = -1;
    int m_watchedCount = 0;
    double m_totalDuration = 0.0;
    double m_remainingDuration = 0.0;

    bool m_autoNext = true;
    bool m_sidebarOpen = true;
    int m_sidebarWidth = 308;
    double m_savedVolume = 100.0;
    double m_savedSpeed = 1.0;
    QString m_savedQualityProfile = QStringLiteral("standard");
    QString m_savedHwdecMode = QStringLiteral("auto-safe");
    bool m_savedPitchCorrection = true;

    LibraryListModel m_model;
    QFutureWatcher<FolderScanItem> m_scanWatcher;
    QThreadPool m_probePool;
    std::shared_ptr<std::atomic<bool>> m_probeCancel;
    QTimer m_saveDebounceTimer;
    QElapsedTimer m_progressSaveTimer;
    QElapsedTimer m_metaFlushTimer;
};
