#pragma once

#include <QColor>
#include <QFileSystemWatcher>
#include <QObject>
#include <QString>

class ThemeManager : public QObject {
    Q_OBJECT

    // Typography tokens
    Q_PROPERTY(QString fontUi READ fontUi CONSTANT)
    Q_PROPERTY(QString fontMono READ fontMono CONSTANT)
    Q_PROPERTY(QString fontIcons READ fontIcons CONSTANT)

    // Surface & Liquid Glass tokens
    Q_PROPERTY(QColor bgCanvas READ bgCanvas NOTIFY themeChanged)
    Q_PROPERTY(QColor sidebarBg READ sidebarBg NOTIFY themeChanged)
    Q_PROPERTY(QColor surface READ surface NOTIFY themeChanged)
    Q_PROPERTY(QColor surfaceElevated READ surfaceElevated NOTIFY themeChanged)
    Q_PROPERTY(QColor surfaceWell READ surfaceWell NOTIFY themeChanged)
    Q_PROPERTY(QColor surfaceHover READ surfaceHover NOTIFY themeChanged)
    Q_PROPERTY(QColor surfaceActive READ surfaceActive NOTIFY themeChanged)
    Q_PROPERTY(QColor glassTint READ glassTint NOTIFY themeChanged)
    Q_PROPERTY(QColor popoverTint READ popoverTint NOTIFY themeChanged)
    Q_PROPERTY(QColor rimLight READ rimLight NOTIFY themeChanged)
    Q_PROPERTY(QColor rimSubtle READ rimSubtle NOTIFY themeChanged)
    Q_PROPERTY(QColor surfaceBorder READ surfaceBorder NOTIFY themeChanged)
    Q_PROPERTY(QColor divider READ divider NOTIFY themeChanged)

    // Semantic Accent & Status tokens
    Q_PROPERTY(QColor accent READ accent NOTIFY themeChanged)
    Q_PROPERTY(QColor accentSoft READ accentSoft NOTIFY themeChanged)
    Q_PROPERTY(QColor accentRing READ accentRing NOTIFY themeChanged)
    Q_PROPERTY(QColor accentText READ accentText NOTIFY themeChanged)
    Q_PROPERTY(QColor textPrimary READ textPrimary NOTIFY themeChanged)
    Q_PROPERTY(QColor textSecondary READ textSecondary NOTIFY themeChanged)
    Q_PROPERTY(QColor textMuted READ textMuted NOTIFY themeChanged)
    Q_PROPERTY(QColor success READ success NOTIFY themeChanged)
    Q_PROPERTY(QColor warning READ warning NOTIFY themeChanged)
    Q_PROPERTY(QColor danger READ danger NOTIFY themeChanged)

    // Motion & Geometry tokens
    Q_PROPERTY(int animFast READ animFast CONSTANT)
    Q_PROPERTY(int animEnter READ animEnter CONSTANT)
    Q_PROPERTY(int animExit READ animExit CONSTANT)

public:
    explicit ThemeManager(QObject *parent = nullptr);

    QString fontUi() const { return QStringLiteral("Adwaita Sans, Inter, Cantarell, Noto Sans, DejaVu Sans"); }
    QString fontMono() const { return QStringLiteral("JetBrainsMono Nerd Font, JetBrains Mono, DejaVu Sans Mono, monospace"); }
    QString fontIcons() const { return QStringLiteral("Material Symbols Rounded"); }

    QColor bgCanvas() const { return m_bgCanvas; }
    QColor sidebarBg() const { return m_sidebarBg; }
    QColor surface() const { return m_surface; }
    QColor surfaceElevated() const { return m_surfaceElevated; }
    QColor surfaceWell() const { return m_surfaceWell; }
    QColor surfaceHover() const { return m_surfaceHover; }
    QColor surfaceActive() const { return m_surfaceActive; }
    QColor glassTint() const { return m_glassTint; }
    QColor popoverTint() const { return m_popoverTint; }
    QColor rimLight() const { return m_rimLight; }
    QColor rimSubtle() const { return m_rimSubtle; }
    QColor surfaceBorder() const { return m_rimSubtle; }
    QColor divider() const { return m_divider; }

    QColor accent() const { return m_accent; }
    QColor accentSoft() const { return m_accentSoft; }
    QColor accentRing() const { return m_accentRing; }
    QColor accentText() const { return m_accentText; }
    QColor textPrimary() const { return m_textPrimary; }
    QColor textSecondary() const { return m_textSecondary; }
    QColor textMuted() const { return m_textMuted; }
    QColor success() const { return m_success; }
    QColor warning() const { return m_warning; }
    QColor danger() const { return m_danger; }

    int animFast() const { return 110; }
    int animEnter() const { return 220; }
    int animExit() const { return 135; }

signals:
    void themeChanged();

private slots:
    void reloadPalette();

private:
    QString m_cwalPath;
    QFileSystemWatcher m_watcher;

    QColor m_bgCanvas{"#050608"};
    QColor m_sidebarBg{"#0c0e13"};
    QColor m_surface{"#13161e"};
    QColor m_surfaceElevated{"#1c202b"};
    QColor m_surfaceWell{255, 255, 255, 14};
    QColor m_surfaceHover{255, 255, 255, 22};
    QColor m_surfaceActive{255, 255, 255, 34};
    QColor m_glassTint{15, 17, 23, 168};
    QColor m_popoverTint{18, 21, 29, 218};
    QColor m_rimLight{255, 255, 255, 42};
    QColor m_rimSubtle{255, 255, 255, 20};
    QColor m_divider{255, 255, 255, 15};

    QColor m_accent{"#58c4dc"};
    QColor m_accentSoft{88, 196, 220, 36};
    QColor m_accentRing{88, 196, 220, 145};
    QColor m_accentText{"#061116"};
    QColor m_textPrimary{"#f5f7fa"};
    QColor m_textSecondary{"#a6aebc"};
    QColor m_textMuted{"#747d8e"};
    QColor m_success{"#32d74b"};
    QColor m_warning{"#ff9f0a"};
    QColor m_danger{"#ff453a"};
};
