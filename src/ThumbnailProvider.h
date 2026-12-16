#pragma once

#include <QCache>
#include <QImage>
#include <QMutex>
#include <QQuickAsyncImageProvider>
#include <QThreadPool>
#include <atomic>

class ThumbnailProvider : public QQuickAsyncImageProvider {
public:
    ThumbnailProvider();
    ~ThumbnailProvider() override;

    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requestedSize) override;

    bool lookupCache(const QString &key, QImage &outImage);
    void storeCache(const QString &key, const QImage &image);
    uint64_t currentGeneration() const { return m_generation.load(std::memory_order_relaxed); }

private:
    QMutex m_cacheMutex;
    QCache<QString, QImage> m_cache;
    QThreadPool m_pool;
    std::atomic<uint64_t> m_generation{0};
};
