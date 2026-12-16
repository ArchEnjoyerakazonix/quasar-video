#include "LibraryManager.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMetaObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QThreadPool>
#include <QUrl>
#include <QtConcurrent/QtConcurrent>
#include <algorithm>
#include <cmath>

namespace {

QString stripExtension(const QString &fileName) {
    const int dot = fileName.lastIndexOf(QLatin1Char('.'));
    if (dot > 0) {
        return fileName.left(dot);
    }
    return fileName;
}

// Locale-independent natural comparator so numeric sorting (2 before 10)
// works identically even under minimal C / POSIX CI locales.
int naturalCompare(const QString &a, const QString &b) {
    qsizetype ia = 0;
    qsizetype ib = 0;
    const qsizetype na = a.size();
    const qsizetype nb = b.size();
    int zeroTie = 0;
    int rawTie = 0;

    while (ia < na && ib < nb) {
        const QChar ca = a.at(ia);
        const QChar cb = b.at(ib);

        if (ca.isDigit() && cb.isDigit()) {
            const qsizetype startA = ia;
            while (ia < na && a.at(ia).isDigit()) ++ia;
            const qsizetype startB = ib;
            while (ib < nb && b.at(ib).isDigit()) ++ib;

            qsizetype sigA = startA;
            while (sigA < ia && a.at(sigA).digitValue() == 0) ++sigA;
            qsizetype sigB = startB;
            while (sigB < ib && b.at(sigB).digitValue() == 0) ++sigB;

            const qsizetype sigLenA = ia - sigA;
            const qsizetype sigLenB = ib - sigB;
            if (sigLenA != sigLenB) {
                return sigLenA < sigLenB ? -1 : 1;
            }
            for (qsizetype k = 0; k < sigLenA; ++k) {
                const int da = a.at(sigA + k).digitValue();
                const int db = b.at(sigB + k).digitValue();
                if (da != db) return da < db ? -1 : 1;
            }
            if (zeroTie == 0 && (ia - startA) != (ib - startB)) {
                zeroTie = (ia - startA) < (ib - startB) ? -1 : 1;
            }
            continue;
        }

        const QChar fa = ca.toCaseFolded();
        const QChar fb = cb.toCaseFolded();
        if (fa != fb) return fa < fb ? -1 : 1;
        if (rawTie == 0 && ca != cb) {
            rawTie = ca < cb ? -1 : 1;
        }
        ++ia;
        ++ib;
    }

    if (ia != na || ib != nb) {
        return ia == na ? -1 : 1;
    }
    if (zeroTie != 0) return zeroTie;
    return rawTie;
}

FolderScanItem scanDirectoryRecursive(
    const QString &dirPath,
    const QString &rootPath,
    int depth,
    bool mp4Only,
    QSet<QString> &visitedCanonical)
{
    FolderScanItem folder;
    const QFileInfo dirInfo(dirPath);
    const QString canon = dirInfo.canonicalFilePath();
    if (canon.isEmpty() || visitedCanonical.contains(canon)) {
        return folder;
    }
    visitedCanonical.insert(canon);

    folder.isFolder = true;
    folder.name = dirInfo.fileName().isEmpty() ? dirPath : dirInfo.fileName();
    folder.displayName = folder.name;
    const auto parsedFolder = LibraryManager::parseBadgeAndTitle(folder.displayName, true);
    folder.badge = parsedFolder.first;
    folder.cleanTitle = parsedFolder.second;
    folder.path = QDir::cleanPath(dirPath);
    folder.relPath = QDir(rootPath).relativeFilePath(folder.path);
    folder.depth = depth;

    QDir dir(dirPath);
    const QFileInfoList entries = dir.entryInfoList(
        QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::Readable,
        QDir::NoSort
    );

    QVector<QFileInfo> subDirs;
    QVector<QFileInfo> videoFiles;

    for (const QFileInfo &fi : entries) {
        if (fi.isDir()) {
            subDirs.append(fi);
        } else if (fi.isFile() && LibraryManager::isSupportedVideoFile(fi.fileName(), mp4Only)) {
            videoFiles.append(fi);
        }
    }

    std::sort(subDirs.begin(), subDirs.end(), [](const QFileInfo &a, const QFileInfo &b) {
        return naturalCompare(a.fileName(), b.fileName()) < 0;
    });
    std::sort(videoFiles.begin(), videoFiles.end(), [](const QFileInfo &a, const QFileInfo &b) {
        return naturalCompare(a.fileName(), b.fileName()) < 0;
    });

    for (const QFileInfo &sub : subDirs) {
        FolderScanItem child = scanDirectoryRecursive(
            sub.absoluteFilePath(), rootPath, depth + 1, mp4Only, visitedCanonical);
        if (child.videoCount > 0) {
            folder.videoCount += child.videoCount;
            folder.children.append(std::move(child));
        }
    }

    for (const QFileInfo &vf : videoFiles) {
        FolderScanItem item;
        item.isFolder = false;
        item.name = vf.fileName();
        item.displayName = stripExtension(vf.fileName());
        const auto parsedVideo = LibraryManager::parseBadgeAndTitle(item.displayName, false);
        item.badge = parsedVideo.first;
        item.cleanTitle = parsedVideo.second;
        item.extension = vf.suffix().toUpper();
        item.path = QDir::cleanPath(vf.absoluteFilePath());
        item.relPath = QDir(rootPath).relativeFilePath(item.path);
        item.depth = depth + 1;
        item.videoCount = 1;
        folder.videoCount += 1;
        folder.children.append(std::move(item));
    }

    return folder;
}

void collectFolders(const FolderScanItem &node, QSet<QString> &out) {
    if (!node.isFolder) return;
    if (node.depth >= 0) {
        out.insert(node.path);
    }
    for (const FolderScanItem &child : node.children) {
        if (child.isFolder) {
            collectFolders(child, out);
        }
    }
}

bool subtreeMatchesFilter(
    const FolderScanItem &node,
    const QString &queryLower,
    bool unwatchedOnly,
    const QHash<QString, VideoMeta> &meta)
{
    if (!node.isFolder) {
        if (unwatchedOnly && meta.value(node.path).watched) {
            return false;
        }
        if (queryLower.isEmpty()) {
            return true;
        }
        return node.displayName.toLower().contains(queryLower)
            || node.cleanTitle.toLower().contains(queryLower)
            || node.relPath.toLower().contains(queryLower);
    }

    if (!queryLower.isEmpty() && node.name.toLower().contains(queryLower)) {
        if (!unwatchedOnly) return node.videoCount > 0;
    }

    for (const FolderScanItem &child : node.children) {
        if (subtreeMatchesFilter(child, queryLower, unwatchedOnly, meta)) {
            return true;
        }
    }
    return false;
}

QPair<int, int> computeFolderCounts(
    const FolderScanItem &node,
    const QHash<QString, VideoMeta> &meta,
    QHash<QString, QPair<int, int>> &out)
{
    int total = 0;
    int watched = 0;
    for (const FolderScanItem &child : node.children) {
        if (child.isFolder) {
            const auto sub = computeFolderCounts(child, meta, out);
            total += sub.first;
            watched += sub.second;
        } else {
            total += 1;
            if (meta.value(child.path).watched) {
                watched += 1;
            }
        }
    }
    if (node.isFolder) {
        out.insert(node.path, {total, watched});
    }
    return {total, watched};
}

} // namespace

// ============================================================================
// LibraryListModel
// ============================================================================

LibraryListModel::LibraryListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int LibraryListModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) return 0;
    return m_items.size();
}

QVariant LibraryListModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) {
        return {};
    }
    const LibraryNode &item = m_items.at(index.row());
    switch (role) {
    case IsFolderRole:     return item.isFolder;
    case NameRole:         return item.name;
    case DisplayNameRole:  return item.displayName;
    case CleanTitleRole:   return item.cleanTitle;
    case BadgeRole:        return item.badge;
    case ExtensionRole:    return item.extension;
    case PathRole:         return item.path;
    case RelPathRole:      return item.relPath;
    case DepthRole:        return item.depth;
    case ExpandedRole:     return item.expanded;
    case VideoCountRole:   return item.videoCount;
    case WatchedCountRole: return item.watchedCount;
    case DurationRole:     return item.duration;
    case PositionRole:     return item.position;
    case ProgressRole:     return (item.duration > 0.0) ? std::clamp(item.position / item.duration, 0.0, 1.0) : 0.0;
    case WatchedRole:      return item.watched;
    case IsCurrentRole:    return !item.isFolder && (item.path == m_currentPath);
    case FlatIndexRole:    return item.flatIndex;
    default:               return {};
    }
}

QHash<int, QByteArray> LibraryListModel::roleNames() const {
    return {
        {IsFolderRole, "isFolder"},
        {NameRole, "name"},
        {DisplayNameRole, "displayName"},
        {CleanTitleRole, "cleanTitle"},
        {BadgeRole, "badge"},
        {ExtensionRole, "extension"},
        {PathRole, "path"},
        {RelPathRole, "relPath"},
        {DepthRole, "depth"},
        {ExpandedRole, "expanded"},
        {VideoCountRole, "videoCount"},
        {WatchedCountRole, "watchedCount"},
        {DurationRole, "duration"},
        {PositionRole, "position"},
        {ProgressRole, "progress"},
        {WatchedRole, "watched"},
        {IsCurrentRole, "isCurrent"},
        {FlatIndexRole, "flatIndex"},
    };
}

int LibraryListModel::rowForFlatIndex(int flatIndex) const {
    if (flatIndex < 0) return -1;
    for (int i = 0; i < m_items.size(); ++i) {
        if (!m_items[i].isFolder && m_items[i].flatIndex == flatIndex) {
            return i;
        }
    }
    return -1;
}

void LibraryListModel::setItems(const QVector<LibraryNode> &items, const QString &currentPath) {
    beginResetModel();
    m_items = items;
    m_currentPath = currentPath;
    endResetModel();
}

void LibraryListModel::setCurrentPath(const QString &currentPath) {
    if (m_currentPath == currentPath) return;
    const QString prev = m_currentPath;
    m_currentPath = currentPath;

    for (int i = 0; i < m_items.size(); ++i) {
        if (!m_items[i].isFolder && (m_items[i].path == prev || m_items[i].path == m_currentPath)) {
            const QModelIndex idx = index(i);
            emit dataChanged(idx, idx, {IsCurrentRole});
        }
    }
}

void LibraryListModel::updateVideoMeta(const QString &path, const VideoMeta &meta) {
    for (int i = 0; i < m_items.size(); ++i) {
        if (!m_items[i].isFolder && m_items[i].path == path) {
            m_items[i].position = meta.position;
            m_items[i].duration = meta.duration;
            m_items[i].watched = meta.watched;
            const QModelIndex idx = index(i);
            emit dataChanged(idx, idx, {DurationRole, PositionRole, ProgressRole, WatchedRole});
        }
    }
}

void LibraryListModel::updateFolderStats(const QHash<QString, QPair<int, int>> &folderCounts) {
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items[i].isFolder) {
            const auto it = folderCounts.constFind(m_items[i].path);
            if (it != folderCounts.constEnd()) {
                m_items[i].videoCount = it.value().first;
                m_items[i].watchedCount = it.value().second;
                const QModelIndex idx = index(i);
                emit dataChanged(idx, idx, {VideoCountRole, WatchedCountRole});
            }
        }
    }
}

// ============================================================================
// LibraryManager
// ============================================================================

LibraryManager::LibraryManager(QObject *parent)
    : QObject(parent)
{
    m_probePool.setMaxThreadCount(1);
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataDir);
    m_stateFilePath = dataDir + QStringLiteral("/state.json");

    m_saveDebounceTimer.setSingleShot(true);
    m_saveDebounceTimer.setInterval(450);
    connect(&m_saveDebounceTimer, &QTimer::timeout, this, &LibraryManager::saveState);

    m_progressSaveTimer.start();
    m_metaFlushTimer.start();

    connect(&m_scanWatcher, &QFutureWatcher<FolderScanItem>::finished, this, [this]() {
        m_scanning = false;
        emit scanningChanged();

        m_rootTree = m_scanWatcher.result();
        m_flatVideos.clear();

        std::function<void(const FolderScanItem &)> walkVideos = [&](const FolderScanItem &node) {
            for (const FolderScanItem &child : node.children) {
                if (child.isFolder) {
                    walkVideos(child);
                } else {
                    m_flatVideos.append(child.path);
                }
            }
        };
        walkVideos(m_rootTree);

        if (m_expandedFolders.isEmpty()) {
            for (const FolderScanItem &child : m_rootTree.children) {
                if (child.isFolder) {
                    m_expandedFolders.insert(child.path);
                }
            }
        }

        touchRecentFolder(m_rootFolder, m_flatVideos.size());

        QString targetVideo = m_pendingPreferredVideo;
        m_pendingPreferredVideo.clear();

        if (targetVideo.isEmpty() && !m_lastVideoPath.isEmpty() && m_flatVideos.contains(m_lastVideoPath)) {
            targetVideo = m_lastVideoPath;
        }
        if (targetVideo.isEmpty() && !m_flatVideos.isEmpty()) {
            targetVideo = m_flatVideos.first();
        }

        if (!targetVideo.isEmpty()) {
            expandAncestorsOf(targetVideo);
        }

        recomputeStats();
        rebuildVisibleList();
        emit libraryChanged();

        if (!targetVideo.isEmpty() && m_flatVideos.contains(targetVideo)) {
            selectVideo(targetVideo, true);
        } else {
            m_currentVideoPath.clear();
            m_currentIndex = -1;
            emit currentVideoChanged();
        }

        startDurationProbing();
        saveState();
    });

    loadState();
}

LibraryManager::~LibraryManager() {
    cancelDurationProbing();
    m_probePool.clear();
    m_probePool.waitForDone(3000);
    saveState();
}

QPair<QString, QString> LibraryManager::parseBadgeAndTitle(const QString &rawName, bool isFolder) {
    QString cleaned = rawName.trimmed();
    if (cleaned.contains(QLatin1Char('_')) && !cleaned.contains(QLatin1Char(' '))) {
        cleaned.replace(QLatin1Char('_'), QLatin1Char(' '));
    }

    // Strip common course export suffixes
    static const QRegularExpression trailingPlatformRe(
        QStringLiteral("\\s+(?:\\[?(?:Stepik|Udemy|Coursera)\\]?)$"),
        QRegularExpression::CaseInsensitiveOption);
    cleaned.remove(trailingPlatformRe);

    if (isFolder) {
        static const QRegularExpression folderNumRe(
            QStringLiteral("^(\\d+(?:\\.\\d+)*)\\.?\\s+(.+)$"));
        const QRegularExpressionMatch m = folderNumRe.match(cleaned);
        if (m.hasMatch()) {
            return {m.captured(1), m.captured(2).trimmed()};
        }
        return {{}, cleaned};
    }

    auto padBadge = [](const QString &digits) -> QString {
        bool ok = false;
        const int num = digits.toInt(&ok);
        return (ok && num > 0 && num < 10) ? QStringLiteral("0%1").arg(num) : digits;
    };

    // 1) CJK ordinal markers: 第3课 / 第12章 / 第5讲 / 第2回 / 제3강 — keyword wraps the number
    static const QRegularExpression cjkRe(
        QStringLiteral("^(?:第|제)\\s*(\\d+)\\s*(?:課|课|章|节|節|讲|講|回|话|話|集|话|강|장|과|편)\\s*[–—\\-:：.、]?\\s*(.+)$"),
        QRegularExpression::UseUnicodePropertiesOption);
    const QRegularExpressionMatch cm = cjkRe.match(cleaned);
    if (cm.hasMatch()) {
        return {padBadge(cm.captured(1)), cm.captured(2).trimmed()};
    }

    // 2) Known "unit" keywords in many languages, followed by a number: "Шаг 2 – …", "Lección 4: …"
    static const QRegularExpression keywordRe(
        QStringLiteral(
            "^(?:"
            // Russian / Ukrainian / Bulgarian / Serbian
            "Шаг|Урок|Глава|Часть|Модуль|Лекция|Занятие|Тема|Раздел|Серия|Крок|Розділ|Лекція|Частина|Глава|Урок|"
            // English
            "Lesson|Step|Part|Chapter|Lecture|Module|Episode|Section|Unit|Session|Day|Video|Class|"
            // Spanish / Portuguese / Italian
            "Lecci[oó]n|Cap[ií]tulo|Parte|M[oó]dulo|Clase|Aula|Lezione|Capitolo|Episodio|Episódio|Sesi[oó]n|"
            // French
            "Le[cç]on|Chapitre|Partie|Cours|[ÉE]pisode|S[ée]ance|"
            // German / Dutch / Scandinavian
            "Lektion|Kapitel|Teil|Folge|Einheit|Les|Hoofdstuk|Deel|Afleveri?ng|Lekce|Kapitola|Lekcja|Rozdzia[łl]|"
            // Turkish / Polish / Czech / Romanian / Hungarian
            "Ders|B[öo]l[üu]m|Kısım|Lec[țt]ia|Capitolul|Lecke|Fejezet|"
            // Arabic / Hebrew / Hindi / Thai / Vietnamese / Indonesian
            "درس|الدرس|الفصل|الحلقة|שיעור|פרק|पाठ|अध्याय|บทที่|ตอนที่|Bài|Chương|Pelajaran|Bab|"
            // Japanese / Chinese / Korean (as prefix with number after)
            "レッスン|第|講義|ステップ|课程|章节"
            ")\\.?\\s*[#№]?\\s*(\\d+)(?:\\s*[–—\\-:：.)、]\\s*|\\s+)(.+)$"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    const QRegularExpressionMatch km = keywordRe.match(cleaned);
    if (km.hasMatch()) {
        return {padBadge(km.captured(1)), km.captured(2).trimmed()};
    }

    // 3) Universal fallback for ANY other language: "<Word> <number> <explicit separator> <title>"
    //    e.g. "Leçon 3 - …", "Dars 7: …", "Урок№5 — …". Requires a real separator so
    //    names like "Windows 10 Setup" are left untouched.
    static const QRegularExpression genericRe(
        QStringLiteral("^\\p{L}[\\p{L}\\p{M}'’]{1,24}\\.?\\s*[#№]?\\s*(\\d{1,4})\\s*[–—\\-:：)、]\\s*(.+)$"),
        QRegularExpression::UseUnicodePropertiesOption);
    const QRegularExpressionMatch gm = genericRe.match(cleaned);
    if (gm.hasMatch()) {
        return {padBadge(gm.captured(1)), gm.captured(2).trimmed()};
    }

    // Numeric prefix pattern: "01. Intro" / "1.2 - Setup"
    static const QRegularExpression numRe(
        QStringLiteral("^(\\d+(?:\\.\\d+)*)(?:\\s*[–—\\-:\\.]\\s*|\\s+)(.+)$"));
    const QRegularExpressionMatch nm = numRe.match(cleaned);
    if (nm.hasMatch()) {
        QString b = nm.captured(1);
        if (b.length() == 1) b.prepend(QLatin1Char('0'));
        return {b, nm.captured(2).trimmed()};
    }

    return {{}, cleaned};
}

bool LibraryManager::isSupportedVideoFile(const QString &fileName, bool mp4Only) {
    const int dot = fileName.lastIndexOf(QLatin1Char('.'));
    if (dot < 0) return false;
    const QString ext = fileName.mid(dot + 1).toLower();
    if (mp4Only) {
        return ext == QLatin1String("mp4");
    }
    static const QSet<QString> exts = {
        QStringLiteral("mp4"), QStringLiteral("mkv"), QStringLiteral("webm"),
        QStringLiteral("mov"), QStringLiteral("avi"), QStringLiteral("m4v"),
        QStringLiteral("ts"),  QStringLiteral("flv"), QStringLiteral("ogv"),
        QStringLiteral("wmv")
    };
    return exts.contains(ext);
}

QString LibraryManager::rootFolderName() const {
    if (m_rootFolder.isEmpty()) return QStringLiteral("Library");
    const QFileInfo fi(m_rootFolder);
    return fi.fileName().isEmpty() ? m_rootFolder : fi.fileName();
}

QString LibraryManager::currentVideoTitle() const {
    if (m_currentVideoPath.isEmpty()) return {};
    return stripExtension(QFileInfo(m_currentVideoPath).fileName());
}

QString LibraryManager::currentVideoCleanTitle() const {
    if (m_currentVideoPath.isEmpty()) return {};
    return parseBadgeAndTitle(currentVideoTitle(), false).second;
}

QString LibraryManager::currentVideoBadge() const {
    if (m_currentVideoPath.isEmpty()) return {};
    return parseBadgeAndTitle(currentVideoTitle(), false).first;
}

QString LibraryManager::currentVideoFolder() const {
    if (m_currentVideoPath.isEmpty() || m_rootFolder.isEmpty()) return {};
    QString relDir = QDir(m_rootFolder).relativeFilePath(QFileInfo(m_currentVideoPath).absolutePath());
    if (relDir == QLatin1String(".")) {
        return rootFolderName();
    }
    relDir.replace(QLatin1Char('/'), QStringLiteral("  ›  "));
    return relDir;
}

QVariantList LibraryManager::recentFolders() const {
    QVariantList list;
    for (const RecentFolder &rf : m_recentFolders) {
        QVariantMap m;
        m.insert(QStringLiteral("name"), rf.name);
        m.insert(QStringLiteral("path"), rf.path);
        m.insert(QStringLiteral("videoCount"), rf.videoCount);
        list.append(m);
    }
    return list;
}

void LibraryManager::setMp4Only(bool mp4Only) {
    if (m_mp4Only == mp4Only) return;
    m_mp4Only = mp4Only;
    emit filterChanged();
    m_saveDebounceTimer.start();
    if (!m_rootFolder.isEmpty()) {
        m_pendingPreferredVideo = m_currentVideoPath;
        startScan(m_rootFolder);
    }
}

void LibraryManager::setUnwatchedOnly(bool unwatchedOnly) {
    if (m_unwatchedOnly == unwatchedOnly) return;
    m_unwatchedOnly = unwatchedOnly;
    emit filterChanged();
    rebuildVisibleList();
}

void LibraryManager::setSearchQuery(const QString &query) {
    if (m_searchQuery == query) return;
    m_searchQuery = query;
    emit filterChanged();
    rebuildVisibleList();
}

void LibraryManager::setAutoNext(bool autoNext) {
    if (m_autoNext == autoNext) return;
    m_autoNext = autoNext;
    emit settingsChanged();
    m_saveDebounceTimer.start();
}

void LibraryManager::setSidebarOpen(bool open) {
    if (m_sidebarOpen == open) return;
    m_sidebarOpen = open;
    emit settingsChanged();
    m_saveDebounceTimer.start();
}

void LibraryManager::setSidebarWidth(int width) {
    const int clamped = std::clamp(width, 248, 480);
    if (m_sidebarWidth == clamped) return;
    m_sidebarWidth = clamped;
    emit settingsChanged();
    m_saveDebounceTimer.start();
}

void LibraryManager::setSavedVolume(double vol) {
    const double clamped = std::clamp(vol, 0.0, 200.0);
    if (std::abs(m_savedVolume - clamped) < 0.2) return;
    m_savedVolume = clamped;
    emit settingsChanged();
    m_saveDebounceTimer.start();
}

void LibraryManager::setSavedSpeed(double spd) {
    const double clamped = std::clamp(spd, 0.25, 4.0);
    if (std::abs(m_savedSpeed - clamped) < 0.005) return;
    m_savedSpeed = clamped;
    emit settingsChanged();
    m_saveDebounceTimer.start();
}

void LibraryManager::setSavedQualityProfile(const QString &profile) {
    if (m_savedQualityProfile == profile) return;
    m_savedQualityProfile = profile;
    emit settingsChanged();
    m_saveDebounceTimer.start();
}

void LibraryManager::setSavedHwdecMode(const QString &mode) {
    if (m_savedHwdecMode == mode) return;
    m_savedHwdecMode = mode;
    emit settingsChanged();
    m_saveDebounceTimer.start();
}

void LibraryManager::setSavedPitchCorrection(bool enabled) {
    if (m_savedPitchCorrection == enabled) return;
    m_savedPitchCorrection = enabled;
    emit settingsChanged();
    m_saveDebounceTimer.start();
}

void LibraryManager::openPath(const QString &rawPath) {
    if (rawPath.trimmed().isEmpty()) {
        restoreLastSession();
        return;
    }

    QString localPath = rawPath.trimmed();
    if (localPath.startsWith(QLatin1String("file://"))) {
        localPath = QUrl(localPath).toLocalFile();
    }

    const QFileInfo fi(localPath);
    if (!fi.exists()) {
        emit toastMessage(QStringLiteral("error"), QStringLiteral("Path not found"));
        restoreLastSession();
        return;
    }

    if (fi.isDir()) {
        openFolder(fi.absoluteFilePath());
    } else if (fi.isFile()) {
        if (!isSupportedVideoFile(fi.fileName(), false)) {
            emit toastMessage(QStringLiteral("warning"), QStringLiteral("Unsupported media format"));
            return;
        }
        if (fi.suffix().compare(QLatin1String("mp4"), Qt::CaseInsensitive) != 0 && m_mp4Only) {
            m_mp4Only = false;
            emit filterChanged();
        }
        openFolder(fi.absolutePath(), fi.absoluteFilePath());
    }
}

void LibraryManager::openFolder(const QString &folderPath, const QString &preferredVideo) {
    const QString clean = QDir::cleanPath(folderPath);
    if (clean.isEmpty() || !QDir(clean).exists()) {
        return;
    }

    if (clean != m_rootFolder) {
        m_expandedFolders.clear();
        m_currentVideoPath.clear();
        m_currentIndex = -1;
        emit currentVideoChanged();
    }

    m_rootFolder = clean;
    m_pendingPreferredVideo = preferredVideo.isEmpty() ? QString() : QDir::cleanPath(preferredVideo);
    emit libraryChanged();
    startScan(clean);
}

void LibraryManager::rescan() {
    if (m_rootFolder.isEmpty()) return;
    m_pendingPreferredVideo = m_currentVideoPath;
    startScan(m_rootFolder);
}

void LibraryManager::restoreLastSession() {
    if (!m_rootFolder.isEmpty() && QDir(m_rootFolder).exists()) {
        openFolder(m_rootFolder, m_lastVideoPath);
    }
}

void LibraryManager::startScan(const QString &folderPath) {
    cancelDurationProbing();

    m_scanning = true;
    emit scanningChanged();

    const bool mp4Only = m_mp4Only;
    auto future = QtConcurrent::run([folderPath, mp4Only]() -> FolderScanItem {
        QSet<QString> visited;
        return scanDirectoryRecursive(folderPath, folderPath, -1, mp4Only, visited);
    });
    m_scanWatcher.setFuture(future);
}

void LibraryManager::selectVideo(const QString &videoPath, bool autoPlay) {
    const QString clean = QDir::cleanPath(videoPath);
    if (clean.isEmpty()) return;

    const bool neededExpand = [this, &clean]() {
        if (m_rootFolder.isEmpty() || !clean.startsWith(m_rootFolder)) return false;
        QDir dir = QFileInfo(clean).absoluteDir();
        while (true) {
            const QString cur = QDir::cleanPath(dir.absolutePath());
            if (cur == m_rootFolder || cur.length() < m_rootFolder.length()) break;
            if (!m_expandedFolders.contains(cur)) return true;
            if (!dir.cdUp()) break;
        }
        return false;
    }();

    m_currentVideoPath = clean;
    m_lastVideoPath = clean;
    m_currentIndex = m_flatVideos.indexOf(clean);
    expandAncestorsOf(clean);
    if (neededExpand) {
        rebuildVisibleList();
    } else {
        m_model.setCurrentPath(clean);
    }
    emit currentVideoChanged();

    VideoMeta meta = m_videoMeta.value(clean);
    double startPos = meta.position;
    if (meta.duration > 0.0 && startPos >= meta.duration - 4.0) {
        startPos = 0.0;
    }
    meta.lastPlayed = QDateTime::currentSecsSinceEpoch();
    m_videoMeta.insert(clean, meta);

    emit openVideoRequested(clean, startPos, autoPlay);
    m_saveDebounceTimer.start();
}

void LibraryManager::nextVideo() {
    if (!hasNext()) return;
    selectVideo(m_flatVideos.at(m_currentIndex + 1), true);
}

void LibraryManager::prevVideo() {
    if (!hasPrev()) return;
    selectVideo(m_flatVideos.at(m_currentIndex - 1), true);
}

void LibraryManager::jumpToNextUnwatched() {
    if (m_flatVideos.isEmpty()) return;
    const int startIdx = std::max(0, m_currentIndex);
    for (int offset = 0; offset < m_flatVideos.size(); ++offset) {
        const int idx = (startIdx + offset) % m_flatVideos.size();
        const QString &candidate = m_flatVideos.at(idx);
        if (!m_videoMeta.value(candidate).watched) {
            selectVideo(candidate, true);
            return;
        }
    }
    selectVideo(m_flatVideos.first(), true);
}

void LibraryManager::toggleFolderExpanded(const QString &folderPath) {
    if (m_expandedFolders.contains(folderPath)) {
        m_expandedFolders.remove(folderPath);
    } else {
        m_expandedFolders.insert(folderPath);
    }
    rebuildVisibleList();
}

void LibraryManager::expandAll() {
    collectFolders(m_rootTree, m_expandedFolders);
    rebuildVisibleList();
}

void LibraryManager::collapseAll() {
    m_expandedFolders.clear();
    rebuildVisibleList();
}

void LibraryManager::toggleWatched(const QString &videoPath) {
    const QString clean = QDir::cleanPath(videoPath);
    VideoMeta meta = m_videoMeta.value(clean);
    meta.watched = !meta.watched;
    if (meta.watched && meta.duration > 0.0) {
        meta.position = meta.duration;
    } else if (!meta.watched && meta.duration > 0.0 && meta.position >= meta.duration - 4.0) {
        meta.position = 0.0;
    }
    m_videoMeta.insert(clean, meta);
    m_model.updateVideoMeta(clean, meta);
    recomputeStats();
    if (m_unwatchedOnly) {
        rebuildVisibleList();
    }
    m_saveDebounceTimer.start();
}

void LibraryManager::resetProgress(const QString &videoPath) {
    const QString clean = QDir::cleanPath(videoPath);
    VideoMeta meta = m_videoMeta.value(clean);
    meta.watched = false;
    meta.position = 0.0;
    m_videoMeta.insert(clean, meta);
    m_model.updateVideoMeta(clean, meta);
    recomputeStats();
    m_saveDebounceTimer.start();
}

void LibraryManager::markFolderWatched(const QString &folderPath, bool watched) {
    const QString cleanFolder = QDir::cleanPath(folderPath);
    std::function<void(const FolderScanItem &)> markNode = [&](const FolderScanItem &node) {
        if (!node.isFolder) {
            VideoMeta meta = m_videoMeta.value(node.path);
            meta.watched = watched;
            if (!watched) meta.position = 0.0;
            m_videoMeta.insert(node.path, meta);
            m_model.updateVideoMeta(node.path, meta);
            return;
        }
        for (const FolderScanItem &child : node.children) {
            markNode(child);
        }
    };

    std::function<bool(const FolderScanItem &)> findAndMark = [&](const FolderScanItem &node) -> bool {
        if (node.isFolder && node.path == cleanFolder) {
            markNode(node);
            return true;
        }
        for (const FolderScanItem &child : node.children) {
            if (child.isFolder && findAndMark(child)) return true;
        }
        return false;
    };

    findAndMark(m_rootTree);
    recomputeStats();
    if (m_unwatchedOnly) {
        rebuildVisibleList();
    }
    m_saveDebounceTimer.start();
}

void LibraryManager::updateProgress(const QString &videoPath, double position, double duration) {
    if (videoPath.isEmpty() || !std::isfinite(position)) return;
    const QString clean = QDir::cleanPath(videoPath);

    VideoMeta meta = m_videoMeta.value(clean);
    const bool hadDuration = meta.duration > 0.0;
    meta.position = std::max(0.0, position);
    if (duration > 0.0 && std::isfinite(duration)) {
        meta.duration = duration;
    }

    const bool justWatched = !meta.watched && meta.duration > 1.0
        && (meta.position / meta.duration >= 0.92 || (meta.duration - meta.position) <= 10.0);
    if (justWatched) {
        meta.watched = true;
    }

    m_videoMeta.insert(clean, meta);

    if (justWatched || m_metaFlushTimer.elapsed() >= 900) {
        m_model.updateVideoMeta(clean, meta);
        m_metaFlushTimer.restart();
    }

    if (justWatched || (!hadDuration && meta.duration > 0.0)) {
        recomputeStats();
    }

    if (justWatched || m_progressSaveTimer.elapsed() >= 3000) {
        saveState();
        m_progressSaveTimer.restart();
    }
}

void LibraryManager::expandAncestorsOf(const QString &videoPath) {
    if (m_rootFolder.isEmpty() || !videoPath.startsWith(m_rootFolder)) return;
    QDir dir = QFileInfo(videoPath).absoluteDir();
    while (true) {
        const QString cur = QDir::cleanPath(dir.absolutePath());
        if (cur == m_rootFolder || cur.length() < m_rootFolder.length()) {
            break;
        }
        m_expandedFolders.insert(cur);
        if (!dir.cdUp()) break;
    }
}

void LibraryManager::recomputeStats() {
    QHash<QString, QPair<int, int>> folderCounts;
    const auto totals = computeFolderCounts(m_rootTree, m_videoMeta, folderCounts);
    m_watchedCount = totals.second;

    double totalSec = 0.0;
    double remSec = 0.0;
    for (const QString &p : m_flatVideos) {
        const VideoMeta m = m_videoMeta.value(p);
        if (m.duration > 0.0) {
            totalSec += m.duration;
            if (!m.watched) {
                remSec += std::max(0.0, m.duration - std::clamp(m.position, 0.0, m.duration));
            }
        }
    }
    m_totalDuration = totalSec;
    m_remainingDuration = remSec;

    m_model.updateFolderStats(folderCounts);
    emit statsChanged();
}

void LibraryManager::rebuildVisibleList() {
    QVector<LibraryNode> rows;
    const QString queryLower = m_searchQuery.trimmed().toLower();
    const bool filtering = !queryLower.isEmpty() || m_unwatchedOnly;

    QHash<QString, QPair<int, int>> folderCounts;
    computeFolderCounts(m_rootTree, m_videoMeta, folderCounts);

    QHash<QString, int> flatIndexLookup;
    flatIndexLookup.reserve(m_flatVideos.size());
    for (int i = 0; i < m_flatVideos.size(); ++i) {
        flatIndexLookup.insert(m_flatVideos.at(i), i);
    }

    std::function<void(const FolderScanItem &, bool)> appendChildren =
        [&](const FolderScanItem &parent, bool forceMatchAll) {
        for (const FolderScanItem &child : parent.children) {
            if (child.isFolder) {
                const bool selfMatches = !queryLower.isEmpty() && child.name.toLower().contains(queryLower);
                if (filtering && !selfMatches && !subtreeMatchesFilter(child, queryLower, m_unwatchedOnly, m_videoMeta)) {
                    continue;
                }
                const bool expanded = filtering ? true : m_expandedFolders.contains(child.path);
                const auto counts = folderCounts.value(child.path, {child.videoCount, 0});

                LibraryNode fn;
                fn.isFolder = true;
                fn.name = child.name;
                fn.displayName = child.displayName;
                fn.cleanTitle = child.cleanTitle;
                fn.badge = child.badge;
                fn.path = child.path;
                fn.relPath = child.relPath;
                fn.depth = child.depth;
                fn.expanded = expanded;
                fn.videoCount = counts.first;
                fn.watchedCount = counts.second;
                rows.append(std::move(fn));

                if (expanded) {
                    appendChildren(child, selfMatches && !m_unwatchedOnly);
                }
            } else {
                const VideoMeta meta = m_videoMeta.value(child.path);
                if (m_unwatchedOnly && meta.watched) {
                    continue;
                }
                if (!forceMatchAll && !queryLower.isEmpty()) {
                    const bool match = child.displayName.toLower().contains(queryLower)
                        || child.cleanTitle.toLower().contains(queryLower)
                        || child.relPath.toLower().contains(queryLower);
                    if (!match) continue;
                }

                LibraryNode vn;
                vn.isFolder = false;
                vn.name = child.name;
                vn.displayName = child.displayName;
                vn.cleanTitle = child.cleanTitle;
                vn.badge = child.badge;
                vn.extension = child.extension;
                vn.path = child.path;
                vn.relPath = child.relPath;
                vn.depth = child.depth;
                vn.duration = meta.duration;
                vn.position = meta.position;
                vn.watched = meta.watched;
                vn.flatIndex = flatIndexLookup.value(child.path, -1);
                rows.append(std::move(vn));
            }
        }
    };

    appendChildren(m_rootTree, false);
    m_model.setItems(rows, m_currentVideoPath);
}

void LibraryManager::cancelDurationProbing() {
    if (m_probeCancel) {
        m_probeCancel->store(true);
        m_probeCancel.reset();
    }
}

void LibraryManager::startDurationProbing() {
    cancelDurationProbing();
    if (m_flatVideos.isEmpty()) return;

    const QString ffprobeBin = QStandardPaths::findExecutable(QStringLiteral("ffprobe"));
    if (ffprobeBin.isEmpty()) return;

    QVector<QString> toProbe;
    for (const QString &p : m_flatVideos) {
        if (m_videoMeta.value(p).duration <= 0.0) {
            toProbe.append(p);
        }
    }
    if (toProbe.isEmpty()) return;

    auto cancelToken = std::make_shared<std::atomic<bool>>(false);
    m_probeCancel = cancelToken;

    m_probePool.start([this, ffprobeBin, toProbe, cancelToken]() {
        for (const QString &path : toProbe) {
            if (cancelToken->load()) return;

            QProcess proc;
            proc.start(ffprobeBin, {
                QStringLiteral("-v"), QStringLiteral("error"),
                QStringLiteral("-show_entries"), QStringLiteral("format=duration"),
                QStringLiteral("-of"), QStringLiteral("default=noprint_wrappers=1:nokey=1"),
                path
            });
            if (!proc.waitForFinished(2500)) {
                proc.kill();
                proc.waitForFinished(300);
                continue;
            }
            if (cancelToken->load()) return;

            const QString out = QString::fromUtf8(proc.readAllStandardOutput()).trimmed();
            bool ok = false;
            const double dur = out.toDouble(&ok);
            if (ok && std::isfinite(dur) && dur > 0.0) {
                QMetaObject::invokeMethod(this, [this, path, dur, cancelToken]() {
                    if (cancelToken->load()) return;
                    VideoMeta meta = m_videoMeta.value(path);
                    if (meta.duration <= 0.0) {
                        meta.duration = dur;
                        m_videoMeta.insert(path, meta);
                        m_model.updateVideoMeta(path, meta);
                        recomputeStats();
                        m_saveDebounceTimer.start();
                    }
                }, Qt::QueuedConnection);
            }
        }
    });
}

void LibraryManager::touchRecentFolder(const QString &folderPath, int videoCount) {
    if (folderPath.isEmpty()) return;
    const QString clean = QDir::cleanPath(folderPath);
    for (int i = m_recentFolders.size() - 1; i >= 0; --i) {
        if (m_recentFolders[i].path == clean) {
            m_recentFolders.removeAt(i);
        }
    }
    RecentFolder rf;
    rf.path = clean;
    rf.name = QFileInfo(clean).fileName().isEmpty() ? clean : QFileInfo(clean).fileName();
    rf.videoCount = videoCount;
    rf.lastOpened = QDateTime::currentSecsSinceEpoch();
    m_recentFolders.prepend(rf);
    while (m_recentFolders.size() > 10) {
        m_recentFolders.removeLast();
    }
    emit recentFoldersChanged();
}

void LibraryManager::loadState() {
    QFile file(m_stateFilePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) return;

    const QJsonObject root = doc.object();
    m_rootFolder = root.value("rootFolder").toString();
    m_lastVideoPath = root.value("lastVideoPath").toString();
    m_mp4Only = root.value("mp4Only").toBool(true);
    m_autoNext = root.value("autoNext").toBool(true);
    m_sidebarOpen = root.value("sidebarOpen").toBool(true);
    m_sidebarWidth = std::clamp(root.value("sidebarWidth").toInt(308), 248, 480);
    m_savedVolume = std::clamp(root.value("volume").toDouble(100.0), 0.0, 200.0);
    m_savedSpeed = std::clamp(root.value("speed").toDouble(1.0), 0.25, 4.0);
    m_savedQualityProfile = root.value("qualityProfile").toString(QStringLiteral("standard"));
    m_savedHwdecMode = root.value("hwdecMode").toString(QStringLiteral("auto-safe"));
    m_savedPitchCorrection = root.value("pitchCorrection").toBool(true);

    const QJsonArray recentArr = root.value("recentFolders").toArray();
    for (const QJsonValue &val : recentArr) {
        const QJsonObject obj = val.toObject();
        const QString p = obj.value("path").toString();
        if (!p.isEmpty() && QDir(p).exists()) {
            RecentFolder rf;
            rf.path = p;
            rf.name = obj.value("name").toString(QFileInfo(p).fileName());
            rf.videoCount = obj.value("videoCount").toInt(0);
            rf.lastOpened = static_cast<qint64>(obj.value("lastOpened").toDouble(0));
            m_recentFolders.append(rf);
        }
    }

    const QJsonObject videosObj = root.value("videos").toObject();
    for (auto it = videosObj.constBegin(); it != videosObj.constEnd(); ++it) {
        const QJsonObject vo = it.value().toObject();
        VideoMeta meta;
        meta.position = vo.value("pos").toDouble(0.0);
        meta.duration = vo.value("duration").toDouble(0.0);
        meta.watched = vo.value("watched").toBool(false);
        meta.lastPlayed = static_cast<qint64>(vo.value("lastPlayed").toDouble(0));
        m_videoMeta.insert(it.key(), meta);
    }

    emit settingsChanged();
    emit filterChanged();
    emit recentFoldersChanged();
}

void LibraryManager::saveState() {
    QJsonObject root;
    root.insert(QStringLiteral("rootFolder"), m_rootFolder);
    root.insert(QStringLiteral("lastVideoPath"), m_currentVideoPath.isEmpty() ? m_lastVideoPath : m_currentVideoPath);
    root.insert(QStringLiteral("mp4Only"), m_mp4Only);
    root.insert(QStringLiteral("autoNext"), m_autoNext);
    root.insert(QStringLiteral("sidebarOpen"), m_sidebarOpen);
    root.insert(QStringLiteral("sidebarWidth"), m_sidebarWidth);
    root.insert(QStringLiteral("volume"), m_savedVolume);
    root.insert(QStringLiteral("speed"), m_savedSpeed);
    root.insert(QStringLiteral("qualityProfile"), m_savedQualityProfile);
    root.insert(QStringLiteral("hwdecMode"), m_savedHwdecMode);
    root.insert(QStringLiteral("pitchCorrection"), m_savedPitchCorrection);

    QJsonArray recentArr;
    for (const RecentFolder &rf : m_recentFolders) {
        QJsonObject obj;
        obj.insert(QStringLiteral("name"), rf.name);
        obj.insert(QStringLiteral("path"), rf.path);
        obj.insert(QStringLiteral("videoCount"), rf.videoCount);
        obj.insert(QStringLiteral("lastOpened"), static_cast<double>(rf.lastOpened));
        recentArr.append(obj);
    }
    root.insert(QStringLiteral("recentFolders"), recentArr);

    QJsonObject videosObj;
    for (auto it = m_videoMeta.constBegin(); it != m_videoMeta.constEnd(); ++it) {
        const VideoMeta &m = it.value();
        if (m.position <= 0.0 && m.duration <= 0.0 && !m.watched) {
            continue;
        }
        QJsonObject vo;
        vo.insert(QStringLiteral("pos"), m.position);
        vo.insert(QStringLiteral("duration"), m.duration);
        vo.insert(QStringLiteral("watched"), m.watched);
        vo.insert(QStringLiteral("lastPlayed"), static_cast<double>(m.lastPlayed));
        videosObj.insert(it.key(), vo);
    }
    root.insert(QStringLiteral("videos"), videosObj);

    const QString tmpPath = m_stateFilePath + QStringLiteral(".tmp");
    QFile file(tmpPath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
        file.close();
        QFile::remove(m_stateFilePath);
        QFile::rename(tmpPath, m_stateFilePath);
    }
}
