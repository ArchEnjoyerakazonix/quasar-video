#pragma once

#include <QObject>
#include <QString>

class AppHelper : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool hasFfmpeg READ hasFfmpeg CONSTANT)

public:
    explicit AppHelper(QObject *parent = nullptr);

    bool hasFfmpeg() const;

    Q_INVOKABLE QString pickFolder(const QString &startDir = QString()) const;
    Q_INVOKABLE QString pickSubtitleFile(const QString &startDir = QString()) const;
    Q_INVOKABLE QString formatTime(double seconds) const;
    Q_INVOKABLE QString formatRemaining(double position, double duration) const;
    Q_INVOKABLE QString formatHumanDuration(double seconds) const;
    Q_INVOKABLE QString encodePathForThumb(const QString &path) const;
    Q_INVOKABLE void revealInFileManager(const QString &path) const;
};
