#pragma once

#include <QCache>
#include <QImage>
#include <QMutex>
#include <QQuickAsyncImageProvider>
#include <QThreadPool>
#include <atomic>
#include <memory>

struct ThumbSharedCache {
    QMutex cacheMutex;
    QCache<QString, QImage> cache{200};
    std::atomic<uint64_t> generation{0};

    bool lookup(const QString &key, QImage &outImage) {
        QMutexLocker locker(&cacheMutex);
        if (const QImage *found = cache.object(key)) {
            outImage = *found;
            return true;
        }
        return false;
    }

    void store(const QString &key, const QImage &image) {
        QMutexLocker locker(&cacheMutex);
        cache.insert(key, new QImage(image), 1);
    }
};

class ThumbnailProvider : public QQuickAsyncImageProvider {
public:
    ThumbnailProvider();
    ~ThumbnailProvider() override;

    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requestedSize) override;

private:
    std::shared_ptr<ThumbSharedCache> m_shared;
    QThreadPool m_pool;
};
