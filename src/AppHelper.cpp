#include "AppHelper.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QStandardPaths>
#include <QUrl>
#include <cmath>

AppHelper::AppHelper(QObject *parent)
    : QObject(parent)
{
}

bool AppHelper::hasFfmpeg() const {
    static const bool found = !QStandardPaths::findExecutable(QStringLiteral("ffmpeg")).isEmpty();
    return found;
}

QString AppHelper::pickFolder(const QString &startDir) const {
    const QString initial = (!startDir.isEmpty() && QDir(startDir).exists())
        ? startDir
        : QDir::homePath();
    return QFileDialog::getExistingDirectory(
        nullptr,
        QStringLiteral("Choose Video Folder"),
        initial,
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks
    );
}

QString AppHelper::pickSubtitleFile(const QString &startDir) const {
    const QString initial = (!startDir.isEmpty() && QFileInfo::exists(startDir))
        ? (QFileInfo(startDir).isDir() ? startDir : QFileInfo(startDir).absolutePath())
        : QDir::homePath();
    return QFileDialog::getOpenFileName(
        nullptr,
        QStringLiteral("Choose Subtitle File"),
        initial,
        QStringLiteral("Subtitles (*.srt *.ass *.ssa *.vtt *.sub *.lrc);;All files (*)")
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
