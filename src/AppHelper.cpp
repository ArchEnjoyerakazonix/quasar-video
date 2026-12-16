#include "AppHelper.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QUrl>
#include <QWindow>
#include <cmath>

namespace {

QWindow *findMainQuickWindow() {
    if (QWindow *focus = QGuiApplication::focusWindow()) {
        if (qobject_cast<QQuickWindow *>(focus)) {
            return focus;
        }
    }
    const auto windows = QGuiApplication::topLevelWindows();
    for (QWindow *w : windows) {
        if (w && w->isVisible() && qobject_cast<QQuickWindow *>(w)) {
            return w;
        }
    }
    return nullptr;
}

void attachTransientParent(QFileDialog *dialog) {
    if (!dialog) return;
    dialog->setAttribute(Qt::WA_DeleteOnClose, true);
    // Keep non-modal so an open or off-workspace picker never locks player controls
    dialog->setWindowModality(Qt::NonModal);
    dialog->createWinId();
    if (QWindow *handle = dialog->windowHandle()) {
        if (QWindow *parentWin = findMainQuickWindow()) {
            handle->setTransientParent(parentWin);
        }
    }
}

} // namespace

AppHelper::AppHelper(QObject *parent)
    : QObject(parent)
{
}

bool AppHelper::hasFfmpeg() const {
    static const bool found = !QStandardPaths::findExecutable(QStringLiteral("ffmpeg")).isEmpty();
    return found;
}

void AppHelper::presentDialog(int fileMode,
                              const QString &title,
                              const QString &startDir,
                              const QString &filter,
                              bool dirsOnly,
                              const std::function<void(const QString &)> &onSelected)
{
    if (m_activeDialog) {
        m_activeDialog->show();
        m_activeDialog->raise();
        m_activeDialog->activateWindow();
        return;
    }

    QString initial = QDir::homePath();
    if (!startDir.isEmpty() && QFileInfo::exists(startDir)) {
        const QFileInfo fi(startDir);
        initial = fi.isDir() ? fi.absoluteFilePath() : fi.absolutePath();
    }

    auto *dialog = new QFileDialog(nullptr, title, initial, filter);
    dialog->setFileMode(static_cast<QFileDialog::FileMode>(fileMode));
    if (dirsOnly) {
        dialog->setOption(QFileDialog::ShowDirsOnly, true);
        dialog->setOption(QFileDialog::DontResolveSymlinks, true);
    }
    attachTransientParent(dialog);

    m_activeDialog = dialog;
    connect(dialog, &QFileDialog::fileSelected, this, [onSelected](const QString &path) {
        if (!path.isEmpty() && onSelected) {
            onSelected(path);
        }
    });
    dialog->open();
}

void AppHelper::pickFolder(const QString &startDir) {
    presentDialog(
        QFileDialog::Directory,
        QStringLiteral("Choose Video Folder"),
        startDir,
        QString(),
        true,
        [this](const QString &path) { emit folderPicked(path); }
    );
}

void AppHelper::pickSubtitleFile(const QString &startDir) {
    presentDialog(
        QFileDialog::ExistingFile,
        QStringLiteral("Choose Subtitle File"),
        startDir,
        QStringLiteral("Subtitles (*.srt *.ass *.ssa *.vtt *.sub *.lrc);;All files (*)"),
        false,
        [this](const QString &path) { emit subtitlePicked(path); }
    );
}

QString AppHelper::formatTime(double seconds) const {
    if (!std::isfinite(seconds) || seconds < 0.0) {
        return QStringLiteral("0:00");
    }
    const qint64 total = static_cast<qint64>(std::floor(seconds + 0.0001));
    const qint64 hrs = total / 3600;
    const qint64 mins = (total % 3600) / 60;
    const qint64 secs = total % 60;
    if (hrs > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hrs)
            .arg(mins, 2, 10, QLatin1Char('0'))
            .arg(secs, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(mins)
        .arg(secs, 2, 10, QLatin1Char('0'));
}

QString AppHelper::formatRemaining(double position, double duration) const {
    if (!std::isfinite(duration) || duration <= 0.0) {
        return QStringLiteral("−0:00");
    }
    const double rem = std::max(0.0, duration - std::max(0.0, position));
    return QStringLiteral("−") + formatTime(rem);
}

QString AppHelper::formatHumanDuration(double seconds) const {
    if (!std::isfinite(seconds) || seconds <= 0.0) {
        return {};
    }
    const qint64 totalMin = static_cast<qint64>(std::round(seconds / 60.0));
    const qint64 hrs = totalMin / 60;
    const qint64 mins = totalMin % 60;
    if (hrs > 0 && mins > 0) {
        return QStringLiteral("%1h %2m").arg(hrs).arg(mins);
    }
    if (hrs > 0) {
        return QStringLiteral("%1h").arg(hrs);
    }
    return QStringLiteral("%1m").arg(std::max<qint64>(1, mins));
}

QString AppHelper::encodePathForThumb(const QString &path) const {
    if (path.isEmpty()) return {};
    return QString::fromLatin1(
        path.toUtf8().toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}

void AppHelper::revealInFileManager(const QString &path) const {
    if (path.isEmpty()) return;
    const QFileInfo fi(path);
    if (!fi.exists()) return;
    const QString dirPath = fi.isDir() ? fi.absoluteFilePath() : fi.absolutePath();
    QDesktopServices::openUrl(QUrl::fromLocalFile(dirPath));
}
