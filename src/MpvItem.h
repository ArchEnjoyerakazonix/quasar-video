#pragma once

#include <QMetaObject>
#include <QMutex>
#include <QQuickFramebufferObject>
#include <QString>
#include <QVariantList>
#include <atomic>
#include <memory>
#include <mutex>

#include <mpv/client.h>
#include <mpv/render_gl.h>

class MpvItem;

struct MpvCore {
    mpv_handle *mpv = nullptr;
    ~MpvCore();
};

struct MpvBridge {
    std::mutex mutex;
    MpvItem *item = nullptr;
};

class MpvItem : public QQuickFramebufferObject {
    Q_OBJECT

    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool hasVideo READ hasVideo NOTIFY hasVideoChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playbackStateChanged)
    Q_PROPERTY(QString currentPath READ currentPath NOTIFY currentPathChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(double speed READ speed NOTIFY speedChanged)
    Q_PROPERTY(double volume READ volume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted NOTIFY mutedChanged)
    Q_PROPERTY(bool pitchCorrection READ pitchCorrection NOTIFY pitchCorrectionChanged)

    Q_PROPERTY(QVariantList audioTracks READ audioTracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList subtitleTracks READ subtitleTracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList chapters READ chapters NOTIFY chaptersChanged)
    Q_PROPERTY(int currentAudioId READ currentAudioId NOTIFY tracksChanged)
    Q_PROPERTY(int currentSubId READ currentSubId NOTIFY tracksChanged)
    Q_PROPERTY(bool subVisible READ subVisible NOTIFY subVisibleChanged)
    Q_PROPERTY(double subScale READ subScale NOTIFY subScaleChanged)
    Q_PROPERTY(double subDelay READ subDelay NOTIFY subDelayChanged)
    Q_PROPERTY(double audioDelay READ audioDelay NOTIFY audioDelayChanged)

    Q_PROPERTY(QString qualityProfile READ qualityProfile NOTIFY qualityProfileChanged)
    Q_PROPERTY(QString hwdecMode READ hwdecMode NOTIFY hwdecModeChanged)
    Q_PROPERTY(bool deband READ deband NOTIFY debandChanged)

    Q_PROPERTY(int brightness READ brightness NOTIFY videoEqChanged)
    Q_PROPERTY(int contrast READ contrast NOTIFY videoEqChanged)
    Q_PROPERTY(int saturation READ saturation NOTIFY videoEqChanged)
    Q_PROPERTY(int gamma READ gamma NOTIFY videoEqChanged)
    Q_PROPERTY(QString aspectOverride READ aspectOverride NOTIFY videoGeometryChanged)
    Q_PROPERTY(double videoZoom READ videoZoom NOTIFY videoGeometryChanged)
    Q_PROPERTY(int videoRotate READ videoRotate NOTIFY videoGeometryChanged)

    Q_PROPERTY(double abLoopA READ abLoopA NOTIFY abLoopChanged)
    Q_PROPERTY(double abLoopB READ abLoopB NOTIFY abLoopChanged)
    Q_PROPERTY(bool loopFile READ loopFile NOTIFY loopFileChanged)

    Q_PROPERTY(QString hwdecCurrent READ hwdecCurrent NOTIFY mediaInfoChanged)
    Q_PROPERTY(int videoWidth READ videoWidth NOTIFY mediaInfoChanged)
    Q_PROPERTY(int videoHeight READ videoHeight NOTIFY mediaInfoChanged)
    Q_PROPERTY(QString videoCodec READ videoCodec NOTIFY mediaInfoChanged)
    Q_PROPERTY(QString audioCodec READ audioCodec NOTIFY mediaInfoChanged)
    Q_PROPERTY(double estimatedFps READ estimatedFps NOTIFY mediaInfoChanged)

public:
    explicit MpvItem(QQuickItem *parent = nullptr);
    ~MpvItem() override;

    Renderer *createRenderer() const override;

    std::shared_ptr<MpvCore> mpvCore() const { return m_core; }
    std::shared_ptr<MpvBridge> bridge() const { return m_bridge; }

    bool paused() const { return m_paused; }
    bool loading() const { return m_loading; }
    bool hasVideo() const { return m_hasVideo; }
    bool playing() const { return m_hasVideo && !m_paused; }
    QString currentPath() const { return m_currentPath; }
    double position() const { return m_position; }
    double duration() const { return m_duration; }
    double speed() const { return m_speed; }
    double volume() const { return m_volume; }
    bool muted() const { return m_muted; }
    bool pitchCorrection() const { return m_pitchCorrection; }

    QVariantList audioTracks() const { return m_audioTracks; }
    QVariantList subtitleTracks() const { return m_subtitleTracks; }
    QVariantList chapters() const { return m_chapters; }
    int currentAudioId() const { return m_currentAudioId; }
    int currentSubId() const { return m_currentSubId; }
    bool subVisible() const { return m_subVisible; }
    double subScale() const { return m_subScale; }
    double subDelay() const { return m_subDelay; }
    double audioDelay() const { return m_audioDelay; }

    QString qualityProfile() const { return m_qualityProfile; }
    QString hwdecMode() const { return m_hwdecMode; }
    bool deband() const { return m_deband; }

    int brightness() const { return m_brightness; }
    int contrast() const { return m_contrast; }
    int saturation() const { return m_saturation; }
    int gamma() const { return m_gamma; }
    QString aspectOverride() const { return m_aspectOverride; }
    double videoZoom() const { return m_videoZoom; }
    int videoRotate() const { return m_videoRotate; }

    double abLoopA() const { return m_abLoopA; }
    double abLoopB() const { return m_abLoopB; }
    bool loopFile() const { return m_loopFile; }

    QString hwdecCurrent() const { return m_hwdecCurrent; }
    int videoWidth() const { return m_videoWidth; }
    int videoHeight() const { return m_videoHeight; }
    QString videoCodec() const { return m_videoCodec; }
    QString audioCodec() const { return m_audioCodec; }
    double estimatedFps() const { return m_estimatedFps; }

    Q_INVOKABLE void loadFile(const QString &path, double startPosition = 0.0, bool autoPlay = true);
    Q_INVOKABLE void togglePlay();
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stop();

    Q_INVOKABLE void seekAbsolute(double seconds);
    Q_INVOKABLE void seekRelative(double seconds);
    Q_INVOKABLE void frameStep();
    Q_INVOKABLE void frameBackStep();

    Q_INVOKABLE void setSpeed(double speed);
    Q_INVOKABLE void setVolume(double volume);
    Q_INVOKABLE void toggleMute();
    Q_INVOKABLE void setPitchCorrection(bool enabled);

    Q_INVOKABLE void setAudioTrack(int id);
    Q_INVOKABLE void setSubtitleTrack(int id);
    Q_INVOKABLE void toggleSubtitles();
    Q_INVOKABLE void addExternalSubtitle(const QString &path);

    Q_INVOKABLE void setQualityProfile(const QString &profile);
    Q_INVOKABLE void setHwdecMode(const QString &mode);
    Q_INVOKABLE void setDeband(bool enabled);

    Q_INVOKABLE void setBrightness(int val);
    Q_INVOKABLE void setContrast(int val);
    Q_INVOKABLE void setSaturation(int val);
    Q_INVOKABLE void setGamma(int val);
    Q_INVOKABLE void resetVideoEq();

    Q_INVOKABLE void setAspectOverride(const QString &aspect);
    Q_INVOKABLE void setVideoZoom(double zoom);
    Q_INVOKABLE void setVideoRotate(int degrees);
    Q_INVOKABLE void rotate90();

    Q_INVOKABLE void setSubScale(double scale);
    Q_INVOKABLE void setSubDelay(double delaySec);
    Q_INVOKABLE void setAudioDelay(double delaySec);

    Q_INVOKABLE void toggleAbLoop();
    Q_INVOKABLE void setAbLoopA();
    Q_INVOKABLE void setAbLoopB();
    Q_INVOKABLE void clearAbLoop();
    Q_INVOKABLE void setLoopFile(bool enabled);

    Q_INVOKABLE void takeScreenshot();

signals:
    void pausedChanged();
    void loadingChanged();
    void hasVideoChanged();
    void playbackStateChanged();
    void currentPathChanged();
    void positionChanged();
    void durationChanged();
    void speedChanged();
    void volumeChanged();
    void mutedChanged();
    void pitchCorrectionChanged();
    void tracksChanged();
    void chaptersChanged();
    void subVisibleChanged();
    void subScaleChanged();
    void subDelayChanged();
    void audioDelayChanged();
    void qualityProfileChanged();
    void hwdecModeChanged();
    void debandChanged();
    void videoEqChanged();
    void videoGeometryChanged();
    void abLoopChanged();
    void loopFileChanged();
    void mediaInfoChanged();
    void fileFinished();
    void toastMessage(const QString &icon, const QString &text);

private slots:
    void onMpvEvents();

private:
    void initMpv();
    void handleMpvEvent(mpv_event *event);
    void handlePropertyChange(mpv_event_property *prop);
    void parseTrackList(const mpv_node &node);
    void parseChapterList(const mpv_node &node);

    void setPropertyString(const char *name, const QString &value);
    void setPropertyDouble(const char *name, double value);
    void setPropertyInt(const char *name, qint64 value);
    void setPropertyBool(const char *name, bool value);

    std::shared_ptr<MpvCore> m_core;
    std::shared_ptr<MpvBridge> m_bridge;

    bool m_paused = true;
    bool m_loading = false;
    bool m_hasVideo = false;
    bool m_eofReached = false;
    QString m_currentPath;
    double m_position = 0.0;
    double m_duration = 0.0;
    double m_speed = 1.0;
    double m_volume = 100.0;
    bool m_muted = false;
    bool m_pitchCorrection = true;

    QVariantList m_audioTracks;
    QVariantList m_subtitleTracks;
    QVariantList m_chapters;
    int m_currentAudioId = 1;
    int m_currentSubId = 0;
    bool m_subVisible = true;
    double m_subScale = 1.0;
    double m_subDelay = 0.0;
    double m_audioDelay = 0.0;

    QString m_qualityProfile = QStringLiteral("standard");
    QString m_hwdecMode = QStringLiteral("auto-safe");
    bool m_deband = false;

    int m_brightness = 0;
    int m_contrast = 0;
    int m_saturation = 0;
    int m_gamma = 0;
    QString m_aspectOverride = QStringLiteral("-1");
    double m_videoZoom = 0.0;
    int m_videoRotate = 0;

    double m_abLoopA = -1.0;
    double m_abLoopB = -1.0;
    bool m_loopFile = false;

    QString m_hwdecCurrent;
    int m_videoWidth = 0;
    int m_videoHeight = 0;
    QString m_videoCodec;
    QString m_audioCodec;
    double m_estimatedFps = 0.0;

    double m_pendingStartPos = 0.0;
    bool m_pendingAutoPlay = true;
};
