#include "ThumbnailProvider.h"

#include <QByteArray>
#include <QFileInfo>
#include <QMetaObject>
#include <QProcess>
#include <QRunnable>
#include <QStandardPaths>
#include <mutex>

namespace {

class ThumbImageResponse;

struct ThumbResponseBridge {
    std::mutex mutex;
    ThumbImageResponse *response = nullptr;
    std::atomic<bool> cancelled{false};
};

class ThumbImageResponse : public QQuickImageResponse {
public:
    ThumbImageResponse()
        : m_bridge(std::make_shared<ThumbResponseBridge>())
    {
        m_bridge->response = this;
    }

    ~ThumbImageResponse() override {
        std::lock_guard<std::mutex> lock(m_bridge->mutex);
        m_bridge->response = nullptr;
        m_bridge->cancelled.store(true, std::memory_order_relaxed);
    }

    std::shared_ptr<ThumbResponseBridge> bridge() const { return m_bridge; }

    QQuickTextureFactory *textureFactory() const override {
        return QQuickTextureFactory::textureFactoryForImage(m_image);
    }

    void cancel() override {
        m_bridge->cancelled.store(true, std::memory_order_relaxed);
    }

    void completeWithImage(const QImage &img) {
        m_image = img;
        emit finished();
    }

private:
    std::shared_ptr<ThumbResponseBridge> m_bridge;
    QImage m_image;
};

class ThumbTask : public QRunnable {
public:
    ThumbTask(std::shared_ptr<ThumbSharedCache> cache,
              std::shared_ptr<ThumbResponseBridge> bridge,
              QString cacheKey,
              QString filePath,
              int timestampSec,
              uint64_t gen)
        : m_cache(std::move(cache))
        , m_bridge(std::move(bridge))
        , m_cacheKey(std::move(cacheKey))
        , m_filePath(std::move(filePath))
        , m_timestampSec(timestampSec)
        , m_gen(gen)
    {
        setAutoDelete(true);
    }

    void deliver(const QImage &img) {
        std::lock_guard<std::mutex> lock(m_bridge->mutex);
        if (m_bridge->response && !m_bridge->cancelled.load(std::memory_order_relaxed)) {
            ThumbImageResponse *target = m_bridge->response;
            QMetaObject::invokeMethod(
                target,
                [target, img]() { target->completeWithImage(img); },
                Qt::QueuedConnection
            );
        }
    }

    void run() override {
        if (m_bridge->cancelled.load(std::memory_order_relaxed)) {
            return;
        }

        QImage cached;
        if (m_cache->lookup(m_cacheKey, cached)) {
            deliver(cached);
            return;
        }

        if (m_cache->generation.load(std::memory_order_relaxed) > m_gen + 2) {
            QImage fallback(16, 9, QImage::Format_RGB32);
            fallback.fill(Qt::black);
            deliver(fallback);
            return;
        }

        if (m_filePath.isEmpty() || !QFileInfo::exists(m_filePath)) {
            QImage fallback(16, 9, QImage::Format_RGB32);
            fallback.fill(Qt::black);
            deliver(fallback);
            return;
        }

        static const QString ffmpegBin = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
        if (ffmpegBin.isEmpty()) {
            QImage fallback(16, 9, QImage::Format_RGB32);
            fallback.fill(QColor("#0a0c12"));
            deliver(fallback);
            return;
        }

        QProcess proc;
        proc.start(ffmpegBin, {
            QStringLiteral("-nostdin"),
            QStringLiteral("-loglevel"), QStringLiteral("error"),
            QStringLiteral("-ss"), QString::number(std::max(0, m_timestampSec)),
            QStringLiteral("-i"), m_filePath,
            QStringLiteral("-frames:v"), QStringLiteral("1"),
            QStringLiteral("-vf"), QStringLiteral("scale=256:-2:flags=fast_bilinear"),
            QStringLiteral("-q:v"), QStringLiteral("5"),
            QStringLiteral("-f"), QStringLiteral("image2pipe"),
            QStringLiteral("-vcodec"), QStringLiteral("mjpeg"),
            QStringLiteral("-")
        });

        QImage img;
        if (proc.waitForFinished(1800)) {
            const QByteArray data = proc.readAllStandardOutput();
            if (!data.isEmpty()) {
                img.loadFromData(data, "JPG");
            }
        } else {
            proc.kill();
            proc.waitForFinished(200);
        }

        if (img.isNull()) {
            img = QImage(160, 90, QImage::Format_RGB32);
            img.fill(QColor("#0a0c12"));
        } else {
            m_cache->store(m_cacheKey, img);
        }

        deliver(img);
    }

private:
    std::shared_ptr<ThumbSharedCache> m_cache;
    std::shared_ptr<ThumbResponseBridge> m_bridge;
    QString m_cacheKey;
    QString m_filePath;
    int m_timestampSec;
    uint64_t m_gen;
};

} // namespace

ThumbnailProvider::ThumbnailProvider()
    : m_shared(std::make_shared<ThumbSharedCache>())
{
    m_pool.setMaxThreadCount(2);
}

ThumbnailProvider::~ThumbnailProvider() {
    m_pool.clear();
    m_pool.waitForDone(2000);
}

QQuickImageResponse *ThumbnailProvider::requestImageResponse(const QString &id, const QSize &requestedSize) {
    Q_UNUSED(requestedSize);
    auto *response = new ThumbImageResponse();

    // id format: "<base64url_path>/<bucketSec>"
    const int slash = id.lastIndexOf(QLatin1Char('/'));
    if (slash <= 0) {
        QImage empty(16, 9, QImage::Format_RGB32);
        empty.fill(Qt::black);
        response->completeWithImage(empty);
        return response;
    }

    const QByteArray b64 = id.left(slash).toLatin1();
    const QString filePath = QString::fromUtf8(
        QByteArray::fromBase64(b64, QByteArray::Base64UrlEncoding));
    const int sec = id.mid(slash + 1).toInt();
    const QString cacheKey = filePath + QLatin1Char('@') + QString::number(sec);

    QImage cached;
    if (m_shared->lookup(cacheKey, cached)) {
        response->completeWithImage(cached);
        return response;
    }

    const uint64_t gen = m_shared->generation.fetch_add(1, std::memory_order_relaxed) + 1;
    m_pool.start(new ThumbTask(m_shared, response->bridge(), cacheKey, filePath, sec, gen));
    return response;
}
