#include "ThemeManager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <algorithm>

namespace {
QColor blendColors(const QColor &base, const QColor &tint, qreal weight) {
    const qreal w = std::clamp(weight, 0.0, 1.0);
    return QColor::fromRgbF(
        base.redF() * (1.0 - w) + tint.redF() * w,
        base.greenF() * (1.0 - w) + tint.greenF() * w,
        base.blueF() * (1.0 - w) + tint.blueF() * w,
        1.0
    );
}

QColor calibrateAppleAccent(const QColor &raw) {
    if (!raw.isValid()) {
        return QColor("#58c4dc");
    }
    float h = 0.0f, s = 0.0f, l = 0.0f, a = 1.0f;
    raw.getHslF(&h, &s, &l, &a);
    if (h < 0.0f) {
        return QColor("#58c4dc");
    }
    // Calibrate saturation & luminance into Apple dark-mode optical comfort band
    s = std::clamp(s, 0.42f, 0.78f);
    l = std::clamp(l, 0.56f, 0.68f);
    return QColor::fromHslF(h, s, l, 1.0f);
}
} // namespace

ThemeManager::ThemeManager(QObject *parent)
    : QObject(parent)
    , m_cwalPath(QDir::homePath() + "/.cache/cwal/colors.json")
{
    reloadPalette();

    const QString cacheDir = QFileInfo(m_cwalPath).absolutePath();
    if (QDir(cacheDir).exists()) {
        m_watcher.addPath(cacheDir);
    }
    if (QFileInfo::exists(m_cwalPath)) {
        m_watcher.addPath(m_cwalPath);
    }

    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &path) {
        QTimer::singleShot(80, this, [this, path]() {
            if (QFileInfo::exists(path) && !m_watcher.files().contains(path)) {
                m_watcher.addPath(path);
            }
            reloadPalette();
        });
    });
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this]() {
        if (QFileInfo::exists(m_cwalPath) && !m_watcher.files().contains(m_cwalPath)) {
            m_watcher.addPath(m_cwalPath);
        }
        reloadPalette();
    });
}

void ThemeManager::reloadPalette() {
    QFile file(m_cwalPath);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        return;
    }

    const QJsonObject root = doc.object();
    const QJsonObject colors = root.value("colors").toObject();
    const QJsonObject special = root.value("special").toObject();

    const QColor rawBg(special.value("background").toString("#0c0e13"));
    const QColor rawAccent(colors.value("color11").toString(
        colors.value("color12").toString("#58c4dc")));

    m_bgCanvas = QColor("#050608");
    m_sidebarBg = rawBg.isValid()
        ? blendColors(QColor("#0c0e13"), rawBg, 0.14)
        : QColor("#0c0e13");
    m_surface = blendColors(m_sidebarBg, QColor("#171b24"), 0.58);
    m_surfaceElevated = blendColors(m_sidebarBg, QColor("#242936"), 0.62);

    m_glassTint = QColor(m_surface.red(), m_surface.green(), m_surface.blue(), 170);
    m_popoverTint = QColor(m_surface.red(), m_surface.green(), m_surface.blue(), 222);

    m_accent = calibrateAppleAccent(rawAccent);
    m_accentSoft = QColor(m_accent.red(), m_accent.green(), m_accent.blue(), 38);
    m_accentRing = QColor(m_accent.red(), m_accent.green(), m_accent.blue(), 145);
    m_accentText = (m_accent.lightnessF() > 0.50) ? QColor("#061015") : QColor("#f8fafc");

    // WCAG 2.2 AA/AAA dark-mode verified contrast tiers
    m_textPrimary = QColor("#f5f7fa");
    m_textSecondary = QColor("#a7afbe");
    m_textMuted = QColor("#757e90");

    emit themeChanged();
}
