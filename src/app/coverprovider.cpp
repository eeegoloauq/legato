#include "coverprovider.h"

#include "coverstore.h"

#include <QBuffer>
#include <QImageReader>
#include <QMutex>
#include <QPointer>

#include <algorithm>
#include <atomic>
#include <memory>
#include <vector>

namespace legato {

namespace {

constexpr int MaxBlurSize = 128;

// One separable box-blur pass using a sliding window (O(w * h) regardless of radius).
void boxBlurPass(const QRgb *src, QRgb *dst, int w, int h, int radius, bool horizontal)
{
    const int lines = horizontal ? h : w;
    const int len = horizontal ? w : h;
    const int stride = horizontal ? 1 : w;
    const int lineStep = horizontal ? w : 1;
    const int diam = radius * 2 + 1;

    for (int l = 0; l < lines; ++l) {
        const QRgb *in = src + l * lineStep;
        QRgb *out = dst + l * lineStep;

        int sr = 0, sg = 0, sb = 0;
        for (int i = -radius; i <= radius; ++i) {
            const QRgb p = in[std::clamp(i, 0, len - 1) * stride];
            sr += qRed(p);
            sg += qGreen(p);
            sb += qBlue(p);
        }
        for (int i = 0; i < len; ++i) {
            out[i * stride] = qRgb(sr / diam, sg / diam, sb / diam);
            const QRgb add = in[std::clamp(i + radius + 1, 0, len - 1) * stride];
            const QRgb sub = in[std::clamp(i - radius, 0, len - 1) * stride];
            sr += qRed(add) - qRed(sub);
            sg += qGreen(add) - qGreen(sub);
            sb += qBlue(add) - qBlue(sub);
        }
    }
}

// Shared between the response and the work it started, which may finish after the engine has
// cancelled the response.
struct State {
    std::atomic_bool done = false;
    CoverStore::Cancelled cancelled = std::make_shared<std::atomic_bool>(false);
    QMutex mutex;
    QImage image;
    QString error;
};

class CoverResponse : public QQuickImageResponse
{
public:
    CoverResponse(CoverStore *store, const QString &id, const QSize &requested)
        : m_store(store)
    {
        // "?blur" serves a small pre-blurred cover for the full-screen backdrop, reusing the 300px
        // disk cache bucket so it never triggers an extra download.
        const bool blurred = id.endsWith(QStringLiteral("?blur"));
        m_coverId = blurred ? id.chopped(5) : id;
        const QSize target = blurred
            ? QSize(std::clamp(requested.width() > 0 ? requested.width() : MaxBlurSize, 16, MaxBlurSize),
                    std::clamp(requested.height() > 0 ? requested.height() : MaxBlurSize, 16, MaxBlurSize))
            : requested;
        // Covers are shown at up to three sizes; asking the server for buckets keeps the cache small.
        const int pixels = std::max(target.width(), target.height());
        m_bucket = CoverStore::bucketFor(pixels > 0 ? pixels : 600);
        store->load(m_coverId, m_bucket, m_state->cancelled, [this, state = m_state, target, blurred](const QByteArray &bytes, const QString &error) {
            if (state->done)
                return;
            QImage image = error.isEmpty() ? CoverProvider::decode(bytes, target) : QImage();
            if (blurred && !image.isNull())
                image = CoverProvider::blur(image);
            {
                QMutexLocker lock(&state->mutex);
                state->image = std::move(image);
                state->error = !error.isEmpty() ? error : state->image.isNull() ? QStringLiteral("cannot decode cover") : QString();
            }
            // The engine deletes the response only after finished(), so `this` is alive here.
            if (!state->done.exchange(true))
                emit finished();
        });
    }

    QQuickTextureFactory *textureFactory() const override
    {
        QMutexLocker lock(&m_state->mutex);
        return QQuickTextureFactory::textureFactoryForImage(m_state->image);
    }

    QString errorString() const override
    {
        QMutexLocker lock(&m_state->mutex);
        return m_state->error;
    }

    void cancel() override
    {
        *m_state->cancelled = true;
        if (m_store)
            m_store->cancel(m_coverId, m_bucket);
        // A cancelled response must still emit finished() so the engine can delete it.
        if (!m_state->done.exchange(true))
            emit finished();
    }

private:
    QPointer<CoverStore> m_store;
    QString m_coverId;
    int m_bucket = 600;
    std::shared_ptr<State> m_state = std::make_shared<State>();
};

} // namespace

CoverProvider::CoverProvider(CoverStore *store)
    : m_store(store)
{
}

QQuickImageResponse *CoverProvider::requestImageResponse(const QString &id, const QSize &requestedSize)
{
    return new CoverResponse(m_store, id, requestedSize);
}

QImage CoverProvider::decode(const QByteArray &bytes, const QSize &size)
{
    QBuffer buffer;
    buffer.setData(bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    const QSize full = reader.size();
    if (size.isValid() && full.isValid()) {
        // Scale while decoding (JPEG decodes at a fraction of the cost), then crop the center.
        reader.setScaledSize(full.scaled(size, Qt::KeepAspectRatioByExpanding));
        QImage image = reader.read();
        if (image.isNull() || image.size() == size)
            return image;
        const QRect crop((image.width() - size.width()) / 2, (image.height() - size.height()) / 2,
                         size.width(), size.height());
        return image.copy(crop);
    }
    return reader.read();
}

QImage CoverProvider::blur(const QImage &image, int radius)
{
    if (image.isNull())
        return image;
    if (radius <= 0)
        return image;

    QImage work = image.convertToFormat(QImage::Format_RGB32);
    const int w = work.width();
    const int h = work.height();
    const int safeRadius = std::min(radius, std::max(0, std::min(w, h) - 1));
    if (safeRadius <= 0)
        return work;

    // Pack tightly so row strides match w across all passes.
    std::vector<QRgb> bufA(size_t(w) * size_t(h));
    std::vector<QRgb> bufB(size_t(w) * size_t(h));
    for (int y = 0; y < h; ++y)
        std::copy_n(reinterpret_cast<const QRgb *>(work.constScanLine(y)), w, bufA.data() + size_t(y) * size_t(w));

    // Three horizontal + vertical box passes closely approximate a Gaussian filter.
    for (int pass = 0; pass < 3; ++pass) {
        boxBlurPass(bufA.data(), bufB.data(), w, h, safeRadius, true);
        boxBlurPass(bufB.data(), bufA.data(), w, h, safeRadius, false);
    }

    for (int y = 0; y < h; ++y)
        std::copy_n(bufA.data() + size_t(y) * size_t(w), w, reinterpret_cast<QRgb *>(work.scanLine(y)));
    return work;
}

} // namespace legato
