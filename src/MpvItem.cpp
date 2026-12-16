#include "MpvItem.h"

#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QQuickOpenGLUtils>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QVariantMap>
#include <QtDebug>
#include <cmath>

namespace {

void *getProcAddress(void *ctx, const char *name) {
    Q_UNUSED(ctx);
    QOpenGLContext *glctx = QOpenGLContext::currentContext();
    if (!glctx) {
        return nullptr;
    }
    return reinterpret_cast<void *>(glctx->getProcAddress(QByteArray(name)));
}

void onMpvWakeup(void *ctx) {
    auto *bridge = static_cast<MpvBridge *>(ctx);
    if (!bridge) {
        return;
    }
    std::lock_guard<std::mutex> lock(bridge->mutex);
    if (bridge->item) {
        QMetaObject::invokeMethod(bridge->item, "onMpvEvents", Qt::QueuedConnection);
    }
}

void onMpvRenderUpdate(void *ctx) {
    auto *bridge = static_cast<MpvBridge *>(ctx);
    if (!bridge) {
        return;
    }
    std::lock_guard<std::mutex> lock(bridge->mutex);
    if (bridge->item) {
        QMetaObject::invokeMethod(bridge->item, "update", Qt::QueuedConnection);
    }
}

double nodeToDouble(const mpv_node &node, double fallback = -1.0) {
    if (node.format == MPV_FORMAT_DOUBLE) {
        return node.u.double_;
    }
    if (node.format == MPV_FORMAT_INT64) {
        return static_cast<double>(node.u.int64);
    }
    return fallback;
}

} // namespace

MpvCore::~MpvCore() {
    if (mpv) {
        mpv_terminate_destroy(mpv);
        mpv = nullptr;
    }
}

class MpvRenderer : public QQuickFramebufferObject::Renderer {
public:
    explicit MpvRenderer(const MpvItem *item)
        : m_core(item->mpvCore())
        , m_bridge(item->bridge())
    {
    }

    ~MpvRenderer() override {
        if (m_mpvGl) {
            mpv_render_context_set_update_callback(m_mpvGl, nullptr, nullptr);
            mpv_render_context_free(m_mpvGl);
            m_mpvGl = nullptr;
        }
    }

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override {
        if (!m_mpvGl && m_core && m_core->mpv) {
            mpv_opengl_init_params glInitParams{
                .get_proc_address = getProcAddress,
                .get_proc_address_ctx = nullptr,
            };

            void *wlDisplay = nullptr;
            if (qGuiApp) {
                if (auto *wlApp = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()) {
                    wlDisplay = wlApp->display();
                }
            }

            mpv_render_param params[4]{};
            int idx = 0;
            params[idx++] = {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)};
            params[idx++] = {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &glInitParams};
            if (wlDisplay) {
                params[idx++] = {MPV_RENDER_PARAM_WL_DISPLAY, wlDisplay};
            }
            params[idx++] = {MPV_RENDER_PARAM_INVALID, nullptr};

            const int err = mpv_render_context_create(&m_mpvGl, m_core->mpv, params);
            if (err < 0) {
                qWarning() << "Failed to create mpv OpenGL render context:" << mpv_error_string(err);
                m_mpvGl = nullptr;
            } else {
                mpv_render_context_set_update_callback(m_mpvGl, onMpvRenderUpdate, m_bridge.get());
            }
        }

        QOpenGLFramebufferObjectFormat format;
        format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
        return new QOpenGLFramebufferObject(size, format);
    }

    void render() override {
        if (!m_mpvGl) {
            QQuickOpenGLUtils::resetOpenGLState();
            return;
        }

        QOpenGLFramebufferObject *fbo = framebufferObject();
        if (!fbo) {
            QQuickOpenGLUtils::resetOpenGLState();
            return;
        }

        mpv_opengl_fbo mpvFbo{
            .fbo = static_cast<int>(fbo->handle()),
            .w = fbo->width(),
            .h = fbo->height(),
            .internal_format = 0,
        };
        int flipY = 0;
        mpv_render_param params[]{
            {MPV_RENDER_PARAM_OPENGL_FBO, &mpvFbo},
            {MPV_RENDER_PARAM_FLIP_Y, &flipY},
            {MPV_RENDER_PARAM_INVALID, nullptr},
        };

        mpv_render_context_render(m_mpvGl, params);
        QQuickOpenGLUtils::resetOpenGLState();
    }

private:
    std::shared_ptr<MpvCore> m_core;
    std::shared_ptr<MpvBridge> m_bridge;
    mpv_render_context *m_mpvGl = nullptr;
};

MpvItem::MpvItem(QQuickItem *parent)
    : QQuickFramebufferObject(parent)
    , m_core(std::make_shared<MpvCore>())
    , m_bridge(std::make_shared<MpvBridge>())
{
    setTextureFollowsItemSize(true);
    {
        std::lock_guard<std::mutex> lock(m_bridge->mutex);
        m_bridge->item = this;
    }
    initMpv();
}

MpvItem::~MpvItem() {
    {
        std::lock_guard<std::mutex> lock(m_bridge->mutex);
        m_bridge->item = nullptr;
    }
    if (m_core && m_core->mpv) {
        mpv_set_wakeup_callback(m_core->mpv, nullptr, nullptr);
    }
}

QQuickFramebufferObject::Renderer *MpvItem::createRenderer() const {
    if (window()) {
        window()->setPersistentSceneGraph(true);
    }
    return new MpvRenderer(this);
}

void MpvItem::initMpv() {
    m_core->mpv = mpv_create();
    if (!m_core->mpv) {
        qWarning() << "mpv_create() returned nullptr (check LC_NUMERIC=C)";
        return;
    }

    mpv_handle *mpv = m_core->mpv;
    mpv_set_option_string(mpv, "vo", "libmpv");
    mpv_set_option_string(mpv, "hwdec", "auto-safe");
    mpv_set_option_string(mpv, "keep-open", "yes");
    mpv_set_option_string(mpv, "audio-pitch-correction", "yes");
    mpv_set_option_string(mpv, "sub-auto", "fuzzy");
    mpv_set_option_string(mpv, "volume-max", "200");
    mpv_set_option_string(mpv, "osc", "no");
    mpv_set_option_string(mpv, "osd-level", "0");
    mpv_set_option_string(mpv, "ytdl", "no");
    mpv_set_option_string(mpv, "hr-seek", "yes");
    mpv_set_option_string(mpv, "hr-seek-framedrop", "yes");

    const QString shotsDir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) + "/Screenshots";
    QDir().mkpath(shotsDir);
    mpv_set_option_string(mpv, "screenshot-format", "png");
    mpv_set_option_string(mpv, "screenshot-directory", shotsDir.toUtf8().constData());

    mpv_request_log_messages(mpv, "warn");

    if (mpv_initialize(mpv) < 0) {
        qWarning() << "mpv_initialize() failed";
        mpv_terminate_destroy(mpv);
        m_core->mpv = nullptr;
        return;
    }

    mpv_set_wakeup_callback(mpv, onMpvWakeup, m_bridge.get());

    mpv_observe_property(mpv, 0, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(mpv, 0, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv, 0, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv, 0, "speed", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv, 0, "volume", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv, 0, "mute", MPV_FORMAT_FLAG);
    mpv_observe_property(mpv, 0, "audio-pitch-correction", MPV_FORMAT_FLAG);
    mpv_observe_property(mpv, 0, "eof-reached", MPV_FORMAT_FLAG);
    mpv_observe_property(mpv, 0, "track-list", MPV_FORMAT_NODE);
    mpv_observe_property(mpv, 0, "chapter-list", MPV_FORMAT_NODE);
    mpv_observe_property(mpv, 0, "aid", MPV_FORMAT_INT64);
    mpv_observe_property(mpv, 0, "sid", MPV_FORMAT_INT64);
    mpv_observe_property(mpv, 0, "sub-visibility", MPV_FORMAT_FLAG);
    mpv_observe_property(mpv, 0, "sub-scale", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv, 0, "sub-delay", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv, 0, "audio-delay", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv, 0, "brightness", MPV_FORMAT_INT64);
    mpv_observe_property(mpv, 0, "contrast", MPV_FORMAT_INT64);
    mpv_observe_property(mpv, 0, "saturation", MPV_FORMAT_INT64);
    mpv_observe_property(mpv, 0, "gamma", MPV_FORMAT_INT64);
    mpv_observe_property(mpv, 0, "deband", MPV_FORMAT_FLAG);
    mpv_observe_property(mpv, 0, "video-aspect-override", MPV_FORMAT_STRING);
    mpv_observe_property(mpv, 0, "video-zoom", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv, 0, "video-rotate", MPV_FORMAT_INT64);
    mpv_observe_property(mpv, 0, "ab-loop-a", MPV_FORMAT_NODE);
    mpv_observe_property(mpv, 0, "ab-loop-b", MPV_FORMAT_NODE);
    mpv_observe_property(mpv, 0, "loop-file", MPV_FORMAT_STRING);
    mpv_observe_property(mpv, 0, "hwdec-current", MPV_FORMAT_STRING);
    mpv_observe_property(mpv, 0, "video-params/w", MPV_FORMAT_INT64);
    mpv_observe_property(mpv, 0, "video-params/h", MPV_FORMAT_INT64);
    mpv_observe_property(mpv, 0, "video-codec", MPV_FORMAT_STRING);
    mpv_observe_property(mpv, 0, "audio-codec-name", MPV_FORMAT_STRING);
    mpv_observe_property(mpv, 0, "estimated-vf-fps", MPV_FORMAT_DOUBLE);
}

void MpvItem::onMpvEvents() {
    if (!m_core || !m_core->mpv) {
        return;
    }
    while (true) {
        mpv_event *event = mpv_wait_event(m_core->mpv, 0);
        if (!event || event->event_id == MPV_EVENT_NONE) {
            break;
        }
        handleMpvEvent(event);
    }
}

void MpvItem::handleMpvEvent(mpv_event *event) {
    switch (event->event_id) {
    case MPV_EVENT_START_FILE: {
        m_eofReached = false;
        break;
    }
    case MPV_EVENT_FILE_LOADED: {
        setPropertyString("start", QStringLiteral("none"));
        if (m_loading) {
            m_loading = false;
            emit loadingChanged();
        }
        if (!m_hasVideo) {
            m_hasVideo = true;
            emit hasVideoChanged();
            emit playbackStateChanged();
        }
        if (m_pendingStartPos > 1.5 && (m_duration <= 0.0 || m_pendingStartPos < m_duration - 3.0)) {
            seekAbsolute(m_pendingStartPos);
        }
        m_pendingStartPos = 0.0;
        setPropertyBool("pause", !m_pendingAutoPlay);
        break;
    }
    case MPV_EVENT_END_FILE: {
        auto *endFile = static_cast<mpv_event_end_file *>(event->data);
        if (endFile && endFile->reason == MPV_END_FILE_REASON_ERROR) {
            emit toastMessage(QStringLiteral("error"),
                              QStringLiteral("Playback error: %1")
                                  .arg(QString::fromUtf8(mpv_error_string(endFile->error))));
        }
        break;
    }
    case MPV_EVENT_PROPERTY_CHANGE: {
        handlePropertyChange(static_cast<mpv_event_property *>(event->data));
        break;
    }
    case MPV_EVENT_LOG_MESSAGE: {
        auto *msg = static_cast<mpv_event_log_message *>(event->data);
        if (msg && msg->log_level <= MPV_LOG_LEVEL_WARN) {
            qDebug().noquote() << QStringLiteral("[mpv/%1] %2").arg(msg->prefix, QString::fromUtf8(msg->text).trimmed());
        }
        break;
    }
    default:
        break;
    }
}

void MpvItem::handlePropertyChange(mpv_event_property *prop) {
    if (!prop || !prop->name) {
        return;
    }
    const QByteArray name(prop->name);

    if (name == "pause" && prop->format == MPV_FORMAT_FLAG) {
        const bool val = *static_cast<int *>(prop->data) != 0;
        if (m_paused != val) {
            m_paused = val;
            emit pausedChanged();
            emit playbackStateChanged();
        }
    } else if (name == "time-pos") {
        if (m_loading) return;
        const double val = (prop->format == MPV_FORMAT_DOUBLE) ? *static_cast<double *>(prop->data) : 0.0;
        if (std::abs(m_position - val) >= 0.02 || val == 0.0) {
            m_position = val;
            emit positionChanged();
        }
    } else if (name == "duration") {
        if (m_loading) return;
        const double val = (prop->format == MPV_FORMAT_DOUBLE) ? *static_cast<double *>(prop->data) : 0.0;
        if (std::abs(m_duration - val) >= 0.01) {
            m_duration = val;
            emit durationChanged();
        }
    } else if (name == "speed" && prop->format == MPV_FORMAT_DOUBLE) {
        const double val = *static_cast<double *>(prop->data);
        if (std::abs(m_speed - val) >= 0.005) {
            m_speed = val;
            emit speedChanged();
        }
    } else if (name == "volume" && prop->format == MPV_FORMAT_DOUBLE) {
        const double val = *static_cast<double *>(prop->data);
        if (std::abs(m_volume - val) >= 0.1) {
            m_volume = val;
            emit volumeChanged();
        }
    } else if (name == "mute" && prop->format == MPV_FORMAT_FLAG) {
        const bool val = *static_cast<int *>(prop->data) != 0;
        if (m_muted != val) {
            m_muted = val;
            emit mutedChanged();
        }
    } else if (name == "audio-pitch-correction" && prop->format == MPV_FORMAT_FLAG) {
        const bool val = *static_cast<int *>(prop->data) != 0;
        if (m_pitchCorrection != val) {
            m_pitchCorrection = val;
            emit pitchCorrectionChanged();
        }
    } else if (name == "eof-reached" && prop->format == MPV_FORMAT_FLAG) {
        if (m_loading) return;
        const bool val = *static_cast<int *>(prop->data) != 0;
        if (val && !m_eofReached) {
            m_eofReached = true;
            emit fileFinished();
        } else if (!val) {
            m_eofReached = false;
        }
    } else if (name == "track-list" && prop->format == MPV_FORMAT_NODE) {
        parseTrackList(*static_cast<mpv_node *>(prop->data));
    } else if (name == "chapter-list" && prop->format == MPV_FORMAT_NODE) {
        parseChapterList(*static_cast<mpv_node *>(prop->data));
    } else if (name == "aid") {
        const int id = (prop->format == MPV_FORMAT_INT64) ? static_cast<int>(*static_cast<int64_t *>(prop->data)) : 0;
        if (m_currentAudioId != id) {
            m_currentAudioId = id;
            emit tracksChanged();
        }
    } else if (name == "sid") {
        const int id = (prop->format == MPV_FORMAT_INT64) ? static_cast<int>(*static_cast<int64_t *>(prop->data)) : 0;
        if (m_currentSubId != id) {
            m_currentSubId = id;
            emit tracksChanged();
        }
    } else if (name == "sub-visibility" && prop->format == MPV_FORMAT_FLAG) {
        const bool val = *static_cast<int *>(prop->data) != 0;
        if (m_subVisible != val) {
            m_subVisible = val;
            emit subVisibleChanged();
        }
    } else if (name == "sub-scale" && prop->format == MPV_FORMAT_DOUBLE) {
        const double val = *static_cast<double *>(prop->data);
        if (std::abs(m_subScale - val) >= 0.01) {
            m_subScale = val;
            emit subScaleChanged();
        }
    } else if (name == "sub-delay" && prop->format == MPV_FORMAT_DOUBLE) {
        const double val = *static_cast<double *>(prop->data);
        if (std::abs(m_subDelay - val) >= 0.01) {
            m_subDelay = val;
            emit subDelayChanged();
        }
    } else if (name == "audio-delay" && prop->format == MPV_FORMAT_DOUBLE) {
        const double val = *static_cast<double *>(prop->data);
        if (std::abs(m_audioDelay - val) >= 0.01) {
            m_audioDelay = val;
            emit audioDelayChanged();
        }
    } else if (name == "brightness" && prop->format == MPV_FORMAT_INT64) {
        m_brightness = static_cast<int>(*static_cast<int64_t *>(prop->data));
        emit videoEqChanged();
    } else if (name == "contrast" && prop->format == MPV_FORMAT_INT64) {
        m_contrast = static_cast<int>(*static_cast<int64_t *>(prop->data));
        emit videoEqChanged();
    } else if (name == "saturation" && prop->format == MPV_FORMAT_INT64) {
        m_saturation = static_cast<int>(*static_cast<int64_t *>(prop->data));
        emit videoEqChanged();
    } else if (name == "gamma" && prop->format == MPV_FORMAT_INT64) {
        m_gamma = static_cast<int>(*static_cast<int64_t *>(prop->data));
        emit videoEqChanged();
    } else if (name == "deband" && prop->format == MPV_FORMAT_FLAG) {
        const bool val = *static_cast<int *>(prop->data) != 0;
        if (m_deband != val) {
            m_deband = val;
            emit debandChanged();
        }
    } else if (name == "video-aspect-override" && prop->format == MPV_FORMAT_STRING) {
        const QString val = QString::fromUtf8(*static_cast<char **>(prop->data));
        if (m_aspectOverride != val) {
            m_aspectOverride = val;
            emit videoGeometryChanged();
        }
    } else if (name == "video-zoom" && prop->format == MPV_FORMAT_DOUBLE) {
        m_videoZoom = *static_cast<double *>(prop->data);
        emit videoGeometryChanged();
    } else if (name == "video-rotate" && prop->format == MPV_FORMAT_INT64) {
        m_videoRotate = static_cast<int>(*static_cast<int64_t *>(prop->data));
        emit videoGeometryChanged();
    } else if (name == "ab-loop-a" && prop->format == MPV_FORMAT_NODE) {
        m_abLoopA = nodeToDouble(*static_cast<mpv_node *>(prop->data), -1.0);
        emit abLoopChanged();
    } else if (name == "ab-loop-b" && prop->format == MPV_FORMAT_NODE) {
        m_abLoopB = nodeToDouble(*static_cast<mpv_node *>(prop->data), -1.0);
        emit abLoopChanged();
    } else if (name == "loop-file" && prop->format == MPV_FORMAT_STRING) {
        const QString val = QString::fromUtf8(*static_cast<char **>(prop->data));
        const bool looping = (val == QLatin1String("inf") || val == QLatin1String("yes"));
        if (m_loopFile != looping) {
            m_loopFile = looping;
            emit loopFileChanged();
        }
    } else if (name == "hwdec-current" && prop->format == MPV_FORMAT_STRING) {
        m_hwdecCurrent = QString::fromUtf8(*static_cast<char **>(prop->data));
        emit mediaInfoChanged();
    } else if (name == "video-params/w" && prop->format == MPV_FORMAT_INT64) {
        m_videoWidth = static_cast<int>(*static_cast<int64_t *>(prop->data));
        emit mediaInfoChanged();
    } else if (name == "video-params/h" && prop->format == MPV_FORMAT_INT64) {
        m_videoHeight = static_cast<int>(*static_cast<int64_t *>(prop->data));
        emit mediaInfoChanged();
    } else if (name == "video-codec" && prop->format == MPV_FORMAT_STRING) {
        m_videoCodec = QString::fromUtf8(*static_cast<char **>(prop->data));
        emit mediaInfoChanged();
    } else if (name == "audio-codec-name" && prop->format == MPV_FORMAT_STRING) {
        m_audioCodec = QString::fromUtf8(*static_cast<char **>(prop->data));
        emit mediaInfoChanged();
    } else if (name == "estimated-vf-fps" && prop->format == MPV_FORMAT_DOUBLE) {
        m_estimatedFps = *static_cast<double *>(prop->data);
        emit mediaInfoChanged();
    }
}

void MpvItem::parseTrackList(const mpv_node &node) {
    QVariantList audio;
    QVariantList subs;
    int selectedAid = m_currentAudioId;
    int selectedSid = m_currentSubId;

    if (node.format == MPV_FORMAT_NODE_ARRAY && node.u.list) {
        for (int i = 0; i < node.u.list->num; ++i) {
            const mpv_node &item = node.u.list->values[i];
            if (item.format != MPV_FORMAT_NODE_MAP || !item.u.list) {
                continue;
            }
            QString type;
            int id = 0;
            QString title;
            QString lang;
            QString codec;
            bool selected = false;

            for (int j = 0; j < item.u.list->num; ++j) {
                const char *key = item.u.list->keys[j];
                const mpv_node &val = item.u.list->values[j];
                if (!key) continue;
                if (qstrcmp(key, "type") == 0 && val.format == MPV_FORMAT_STRING) {
                    type = QString::fromUtf8(val.u.string);
                } else if (qstrcmp(key, "id") == 0 && val.format == MPV_FORMAT_INT64) {
                    id = static_cast<int>(val.u.int64);
                } else if (qstrcmp(key, "title") == 0 && val.format == MPV_FORMAT_STRING) {
                    title = QString::fromUtf8(val.u.string);
                } else if (qstrcmp(key, "lang") == 0 && val.format == MPV_FORMAT_STRING) {
                    lang = QString::fromUtf8(val.u.string);
                } else if (qstrcmp(key, "codec") == 0 && val.format == MPV_FORMAT_STRING) {
                    codec = QString::fromUtf8(val.u.string);
                } else if (qstrcmp(key, "selected") == 0 && val.format == MPV_FORMAT_FLAG) {
                    selected = val.u.flag != 0;
                }
            }

            if (type != QLatin1String("audio") && type != QLatin1String("sub")) {
                continue;
            }

            QString label = title;
            if (label.isEmpty() && !lang.isEmpty()) {
                label = lang.toUpper();
            } else if (!label.isEmpty() && !lang.isEmpty()) {
                label = QStringLiteral("%1 (%2)").arg(label, lang.toUpper());
            }
            if (label.isEmpty()) {
                label = QStringLiteral("Track #%1").arg(id);
            }
            if (!codec.isEmpty()) {
                label += QStringLiteral(" · %1").arg(codec);
            }

            QVariantMap entry;
            entry.insert(QStringLiteral("id"), id);
            entry.insert(QStringLiteral("label"), label);
            entry.insert(QStringLiteral("selected"), selected);

            if (type == QLatin1String("audio")) {
                audio.append(entry);
                if (selected) selectedAid = id;
            } else {
                subs.append(entry);
                if (selected) selectedSid = id;
            }
        }
    }

    m_audioTracks = audio;
    m_subtitleTracks = subs;
    m_currentAudioId = selectedAid;
    m_currentSubId = selectedSid;
    emit tracksChanged();
}

void MpvItem::parseChapterList(const mpv_node &node) {
    QVariantList list;
    if (node.format == MPV_FORMAT_NODE_ARRAY && node.u.list) {
        for (int i = 0; i < node.u.list->num; ++i) {
            const mpv_node &item = node.u.list->values[i];
            if (item.format != MPV_FORMAT_NODE_MAP || !item.u.list) {
                continue;
            }
            QString title;
            double time = 0.0;
            for (int j = 0; j < item.u.list->num; ++j) {
                const char *key = item.u.list->keys[j];
                const mpv_node &val = item.u.list->values[j];
                if (!key) continue;
                if (qstrcmp(key, "title") == 0 && val.format == MPV_FORMAT_STRING) {
                    title = QString::fromUtf8(val.u.string);
                } else if (qstrcmp(key, "time") == 0) {
                    time = nodeToDouble(val, 0.0);
                }
            }
            if (title.isEmpty()) {
                title = QStringLiteral("Chapter %1").arg(i + 1);
            }
            QVariantMap map;
            map.insert(QStringLiteral("title"), title);
            map.insert(QStringLiteral("time"), time);
            list.append(map);
        }
    }
    m_chapters = list;
    emit chaptersChanged();
}

void MpvItem::loadFile(const QString &path, double startPosition, bool autoPlay) {
    if (!m_core || !m_core->mpv || path.isEmpty()) {
        return;
    }

    m_loading = true;
    emit loadingChanged();

    m_currentPath = path;
    m_pendingStartPos = startPosition;
    m_pendingAutoPlay = autoPlay;
    m_eofReached = false;
    m_position = 0.0;
    m_duration = 0.0;
    m_abLoopA = -1.0;
    m_abLoopB = -1.0;
    emit currentPathChanged();
    emit positionChanged();
    emit durationChanged();
    emit abLoopChanged();

    setPropertyString("ab-loop-a", QStringLiteral("no"));
    setPropertyString("ab-loop-b", QStringLiteral("no"));

    if (startPosition > 1.5) {
        setPropertyString("start", QString::number(startPosition, 'f', 2));
    } else {
        setPropertyString("start", QStringLiteral("none"));
    }

    const QByteArray utf8Path = path.toUtf8();
    const char *cmd[] = {"loadfile", utf8Path.constData(), "replace", nullptr};
    mpv_command_async(m_core->mpv, 0, cmd);
}

void MpvItem::togglePlay() {
    if (!m_core || !m_core->mpv || !m_hasVideo) {
        return;
    }
    if (m_eofReached && m_paused) {
        seekAbsolute(0.0);
        setPropertyBool("pause", false);
        return;
    }
    setPropertyBool("pause", !m_paused);
}

void MpvItem::play() {
    if (!m_hasVideo) return;
    if (m_eofReached) {
        seekAbsolute(0.0);
    }
    setPropertyBool("pause", false);
}

void MpvItem::pause() {
    setPropertyBool("pause", true);
}

void MpvItem::stop() {
    if (!m_core || !m_core->mpv) return;
    const char *cmd[] = {"stop", nullptr};
    mpv_command_async(m_core->mpv, 0, cmd);
    m_hasVideo = false;
    m_currentPath.clear();
    m_position = 0.0;
    m_duration = 0.0;
    emit hasVideoChanged();
    emit currentPathChanged();
    emit positionChanged();
    emit durationChanged();
    emit playbackStateChanged();
}

void MpvItem::seekAbsolute(double seconds) {
    if (!m_core || !m_core->mpv || !m_hasVideo) return;
    const double clamped = std::max(0.0, (m_duration > 0.0) ? std::min(seconds, m_duration) : seconds);
    const QByteArray sec = QByteArray::number(clamped, 'f', 3);
    const char *cmd[] = {"seek", sec.constData(), "absolute", nullptr};
    mpv_command_async(m_core->mpv, 0, cmd);
}

void MpvItem::seekRelative(double seconds) {
    if (!m_core || !m_core->mpv || !m_hasVideo) return;
    const QByteArray sec = QByteArray::number(seconds, 'f', 3);
    const char *cmd[] = {"seek", sec.constData(), "relative+exact", nullptr};
    mpv_command_async(m_core->mpv, 0, cmd);
}

void MpvItem::frameStep() {
    if (!m_core || !m_core->mpv || !m_hasVideo) return;
    const char *cmd[] = {"frame-step", nullptr};
    mpv_command_async(m_core->mpv, 0, cmd);
}

void MpvItem::frameBackStep() {
    if (!m_core || !m_core->mpv || !m_hasVideo) return;
    const char *cmd[] = {"frame-back-step", nullptr};
    mpv_command_async(m_core->mpv, 0, cmd);
}

void MpvItem::setSpeed(double speed) {
    const double clamped = std::clamp(speed, 0.25, 4.0);
    setPropertyDouble("speed", clamped);
}

void MpvItem::setVolume(double volume) {
    const double clamped = std::clamp(volume, 0.0, 200.0);
    setPropertyDouble("volume", clamped);
}

void MpvItem::toggleMute() {
    setPropertyBool("mute", !m_muted);
}

void MpvItem::setPitchCorrection(bool enabled) {
    setPropertyBool("audio-pitch-correction", enabled);
}

void MpvItem::setAudioTrack(int id) {
    setPropertyInt("aid", id);
}

void MpvItem::setSubtitleTrack(int id) {
    if (id <= 0) {
        setPropertyString("sid", QStringLiteral("no"));
    } else {
        setPropertyInt("sid", id);
        setPropertyBool("sub-visibility", true);
    }
}

void MpvItem::toggleSubtitles() {
    setPropertyBool("sub-visibility", !m_subVisible);
    emit toastMessage(m_subVisible ? QStringLiteral("closed_caption_disabled") : QStringLiteral("closed_caption"),
                      m_subVisible ? QStringLiteral("Subtitles Off") : QStringLiteral("Subtitles On"));
}

void MpvItem::addExternalSubtitle(const QString &path) {
    if (!m_core || !m_core->mpv || path.isEmpty()) return;
    const QByteArray utf8Path = path.toUtf8();
    const char *cmd[] = {"sub-add", utf8Path.constData(), "select", nullptr};
    mpv_command_async(m_core->mpv, 0, cmd);
    emit toastMessage(QStringLiteral("subtitles"), QStringLiteral("Subtitles Loaded"));
}

void MpvItem::setQualityProfile(const QString &profile) {
    m_qualityProfile = profile;
    if (profile == QLatin1String("eco")) {
        setPropertyString("scale", QStringLiteral("bilinear"));
        setPropertyString("cscale", QStringLiteral("bilinear"));
        setPropertyString("dscale", QStringLiteral("bilinear"));
        setPropertyBool("sigmoid-upscaling", false);
        setPropertyBool("deband", false);
    } else if (profile == QLatin1String("high")) {
        setPropertyString("scale", QStringLiteral("ewa_lanczossharp"));
        setPropertyString("cscale", QStringLiteral("mitchell"));
        setPropertyString("dscale", QStringLiteral("mitchell"));
        setPropertyBool("sigmoid-upscaling", true);
        setPropertyBool("deband", true);
    } else {
        m_qualityProfile = QStringLiteral("standard");
        setPropertyString("scale", QStringLiteral("spline36"));
        setPropertyString("cscale", QStringLiteral("spline36"));
        setPropertyString("dscale", QStringLiteral("mitchell"));
        setPropertyBool("sigmoid-upscaling", false);
        setPropertyBool("deband", false);
    }
    emit qualityProfileChanged();
}

void MpvItem::setHwdecMode(const QString &mode) {
    m_hwdecMode = (mode == QLatin1String("no")) ? QStringLiteral("no") : QStringLiteral("auto-safe");
    setPropertyString("hwdec", m_hwdecMode);
    emit hwdecModeChanged();
}

void MpvItem::setDeband(bool enabled) {
    setPropertyBool("deband", enabled);
}

void MpvItem::setBrightness(int val) {
    setPropertyInt("brightness", std::clamp(val, -100, 100));
}

void MpvItem::setContrast(int val) {
    setPropertyInt("contrast", std::clamp(val, -100, 100));
}

void MpvItem::setSaturation(int val) {
    setPropertyInt("saturation", std::clamp(val, -100, 100));
}

void MpvItem::setGamma(int val) {
    setPropertyInt("gamma", std::clamp(val, -100, 100));
}

void MpvItem::resetVideoEq() {
    setPropertyInt("brightness", 0);
    setPropertyInt("contrast", 0);
    setPropertyInt("saturation", 0);
    setPropertyInt("gamma", 0);
}

void MpvItem::setAspectOverride(const QString &aspect) {
    setPropertyString("video-aspect-override", aspect.isEmpty() ? QStringLiteral("-1") : aspect);
}

void MpvItem::setVideoZoom(double zoom) {
    setPropertyDouble("video-zoom", std::clamp(zoom, -0.5, 2.0));
}

void MpvItem::setVideoRotate(int degrees) {
    const int normalized = ((degrees % 360) + 360) % 360;
    setPropertyInt("video-rotate", normalized);
}

void MpvItem::rotate90() {
    setVideoRotate(m_videoRotate + 90);
}

void MpvItem::setSubScale(double scale) {
    setPropertyDouble("sub-scale", std::clamp(scale, 0.4, 2.5));
}

void MpvItem::setSubDelay(double delaySec) {
    setPropertyDouble("sub-delay", std::clamp(delaySec, -30.0, 30.0));
}

void MpvItem::setAudioDelay(double delaySec) {
    setPropertyDouble("audio-delay", std::clamp(delaySec, -10.0, 10.0));
}

void MpvItem::toggleAbLoop() {
    if (!m_hasVideo) return;
    if (m_abLoopA < 0.0) {
        setAbLoopA();
    } else if (m_abLoopB < 0.0) {
        setAbLoopB();
    } else {
        clearAbLoop();
    }
}

void MpvItem::setAbLoopA() {
    if (!m_hasVideo) return;
    setPropertyDouble("ab-loop-a", m_position);
    emit toastMessage(QStringLiteral("repeat"), QStringLiteral("Loop Point A Set"));
}

void MpvItem::setAbLoopB() {
    if (!m_hasVideo) return;
    setPropertyDouble("ab-loop-b", m_position);
    emit toastMessage(QStringLiteral("repeat"), QStringLiteral("A–B Loop Active"));
}

void MpvItem::clearAbLoop() {
    setPropertyString("ab-loop-a", QStringLiteral("no"));
    setPropertyString("ab-loop-b", QStringLiteral("no"));
    emit toastMessage(QStringLiteral("repeat"), QStringLiteral("A–B Loop Cleared"));
}

void MpvItem::setLoopFile(bool enabled) {
    setPropertyString("loop-file", enabled ? QStringLiteral("inf") : QStringLiteral("no"));
}

void MpvItem::takeScreenshot() {
    if (!m_core || !m_core->mpv || !m_hasVideo) return;
    const char *cmd[] = {"screenshot", "subtitles", nullptr};
    mpv_command_async(m_core->mpv, 0, cmd);
    emit toastMessage(QStringLiteral("photo_camera"), QStringLiteral("Saved to Pictures/Screenshots"));
}

void MpvItem::setPropertyString(const char *name, const QString &value) {
    if (!m_core || !m_core->mpv) return;
    const QByteArray utf8 = value.toUtf8();
    mpv_set_property_string(m_core->mpv, name, utf8.constData());
}

void MpvItem::setPropertyDouble(const char *name, double value) {
    if (!m_core || !m_core->mpv) return;
    mpv_set_property_async(m_core->mpv, 0, name, MPV_FORMAT_DOUBLE, &value);
}

void MpvItem::setPropertyInt(const char *name, qint64 value) {
    if (!m_core || !m_core->mpv) return;
    int64_t v = value;
    mpv_set_property_async(m_core->mpv, 0, name, MPV_FORMAT_INT64, &v);
}

void MpvItem::setPropertyBool(const char *name, bool value) {
    if (!m_core || !m_core->mpv) return;
    int v = value ? 1 : 0;
    mpv_set_property_async(m_core->mpv, 0, name, MPV_FORMAT_FLAG, &v);
}
