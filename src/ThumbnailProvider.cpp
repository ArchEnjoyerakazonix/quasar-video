#include "ThumbnailProvider.h"

#include <QByteArray>
#include <QFileInfo>
#include <QProcess>
#include <QRunnable>
#include <QStandardPaths>

namespace {

class ThumbImageResponse : public QQuickImageResponse {
public:
    QImage m_image;

    QQuickTextureFactory *textureFactory() const override {
        return QQuickTextureFactory::textureFactoryForImage(m_image);
    }

    void finishWithImage(const QImage &img) {
        m_image = img;
        emit finished();
    }
};

class ThumbTask : public QRunnable {
public:
    ThumbTask(ThumbnailProvider *provider,
              ThumbImageResponse *response,
              QString cacheKey,
              QString filePath,
              int timestampSec,
              uint64_t gen)
        : m_provider(provider)
        , m_response(response)
        , m_cacheKey(std::move(cacheKey))
        , m_filePath(std::move(filePath))
        , m_timestampSec(timestampSec)
        , m_gen(gen)
    {
        setAutoDelete(true);
    }

    void run() override {
        QImage cached;
        if (m_provider->lookupCache(m_cacheKey, cached)) {
            m_response->finishWithImage(cached);
            return;
        }

        // Skip stale hover requests if user scrubbed rapidly across timeline
        if (m_provider->currentGeneration() > m_gen + 2) {
            QImage fallback(16, 9, QImage::Format_RGB32);
            fallback.fill(Qt::black);
            m_response->finishWithImage(fallback);
            return;
        }

        if (m_filePath.isEmpty() || !QFileInfo::exists(m_filePath)) {
            QImage fallback(16, 9, QImage::Format_RGB32);
            fallback.fill(Qt::black);
            m_response->finishWithImage(fallback);
            return;
        }

        static const QString ffmpegBin = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
        if (ffmpegBin.isEmpty()) {
            QImage fallback(16, 9, QImage::Format_RGB32);
            fallback.fill(QColor("#0a0c12"));
            m_response->finishWithImage(fallback);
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
            m_provider->storeCache(m_cacheKey, img);
        }

        m_response->finishWithImage(img);
    }

private:
    ThumbnailProvider *m_provider;
    ThumbImageResponse *m_response;
    QString m_cacheKey;
    QString m_filePath;
    int m_timestampSec;
    uint64_t m_gen;
};

} // namespace

ThumbnailProvider::ThumbnailProvider()
    : m_cache(200)
{
    m_pool.setMaxThreadCount(2);
}

ThumbnailProvider::~ThumbnailProvider() {
    m_pool.clear();
    m_pool.waitForDone(1500);
}

bool ThumbnailProvider::lookupCache(const QString &key, QImage &outImage) {
    QMutexLocker locker(&m_cacheMutex);
    if (const QImage *found = m_cache.object(key)) {
        outImage = *found;
        return true;
    }
    return false;
}

void ThumbnailProvider::storeCache(const QString &key, const QImage &image) {
    QMutexLocker locker(&m_cacheMutex);
    m_cache.insert(key, new QImage(image), 1);
}

QQuickImageResponse *ThumbnailProvider::requestImageResponse(const QString &id, const QSize &requestedSize) {
    Q_UNUSED(requestedSize);
    auto *response = new ThumbImageResponse();

    // id format: "<base64url_path>/<bucketSec>"
    const int slash = id.lastIndexOf(QLatin1Char('/'));
    if (slash <= 0) {
        QImage empty(16, 9, QImage::Format_RGB32);
        empty.fill(Qt::black);
        response->finishWithImage(empty);
        return response;
    }

    const QByteArray b64 = id.left(slash).toLatin1();
    const QString filePath = QString::fromUtf8(
        QByteArray::fromBase64(b64, QByteArray::Base64UrlEncoding));
    const int sec = id.mid(slash + 1).toInt();
    const QString cacheKey = filePath + QLatin1Char('@') + QString::number(sec);

    QImage cached;
    if (lookupCache(cacheKey, cached)) {
        response->finishWithImage(cached);
        return response;
    }

    const uint64_t gen = m_generation.fetch_add(1, std::memory_order_relaxed) + 1;
    m_pool.start(new ThumbTask(this, response, cacheKey, filePath, sec, gen));
    return response;
}
