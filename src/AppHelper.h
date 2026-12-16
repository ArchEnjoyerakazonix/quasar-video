#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <functional>

class QFileDialog;

class AppHelper : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool hasFfmpeg READ hasFfmpeg CONSTANT)

public:
    explicit AppHelper(QObject *parent = nullptr);

    bool hasFfmpeg() const;

    Q_INVOKABLE void pickFolder(const QString &startDir = QString());
    Q_INVOKABLE void pickSubtitleFile(const QString &startDir = QString());
    Q_INVOKABLE QString formatTime(double seconds) const;
    Q_INVOKABLE QString formatRemaining(double position, double duration) const;
    Q_INVOKABLE QString formatHumanDuration(double seconds) const;
    Q_INVOKABLE QString encodePathForThumb(const QString &path) const;
    Q_INVOKABLE void revealInFileManager(const QString &path) const;

signals:
    void folderPicked(const QString &path);
    void subtitlePicked(const QString &path);

private:
    void presentDialog(int fileMode,
                       const QString &title,
                       const QString &startDir,
                       const QString &filter,
                       bool dirsOnly,
                       const std::function<void(const QString &)> &onSelected);

    QPointer<QFileDialog> m_activeDialog;
};
