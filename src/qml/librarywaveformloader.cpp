#include "qml/librarywaveformloader.h"

#include <QCache>
#include <QHash>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStringList>
#include <algorithm>
#include <memory>
#include <mutex>
#include <utility>

#include "library/dao/analysisdao.h"
#include "library/library.h"
#include "moc_librarywaveformloader.cpp"
#include "qml/qmllibraryproxy.h"
#include "track/trackid.h"
#include "util/db/dbconnectionpooled.h"
#include "util/db/dbconnectionpooler.h"
#include "waveform/renderers/vividcolor.h"
#include "waveform/waveformfactory.h"

namespace {

const QString kWaveformPrefix = QStringLiteral("waveform/");
constexpr QSize kDefaultSize(260, 60);
constexpr int kMaxWidth = 1024;
constexpr int kMaxHeight = 256;

// The waveforms shown recently, so scrolling back doesn't load them again
std::mutex s_imageCacheMutex;
QCache<QString, QImage> s_imageCache(16 * 1024); // KiB

// Only the tracks analyzed since the start, by location
QHash<QString, int> s_revisions;

/// Reads the waveform summary of a track in the library, null if it isn't in
/// the library or not analyzed yet
std::unique_ptr<const Waveform> loadWaveformSummary(
        const UserSettingsPointer& pConfig, const QString& trackLocation) {
    Library* pLibrary = mixxx::qml::QmlLibraryProxy::get();
    if (!pLibrary || !pConfig) {
        return nullptr;
    }
    const mixxx::DbConnectionPooler dbConnectionPooler(pLibrary->dbConnectionPool());
    QSqlDatabase database = mixxx::DbConnectionPooled(pLibrary->dbConnectionPool());
    if (!database.isOpen()) {
        return nullptr;
    }
    TrackId trackId;
    {
        QSqlQuery query(database);
        query.prepare(QStringLiteral(
                "SELECT library.id FROM library INNER JOIN track_locations"
                " ON library.location = track_locations.id"
                " WHERE track_locations.location = :location"));
        query.bindValue(QStringLiteral(":location"), trackLocation);
        if (!query.exec() || !query.next()) {
            return nullptr;
        }
        trackId = TrackId(query.value(0));
    }
    if (!trackId.isValid()) {
        return nullptr;
    }
    AnalysisDao analysisDao(pConfig);
    analysisDao.initialize(database);
    const QList<AnalysisDao::AnalysisInfo> analyses =
            analysisDao.getAnalysesForTrackByType(
                    trackId, AnalysisDao::TYPE_WAVESUMMARY);
    for (const auto& analysis : analyses) {
        if (WaveformFactory::waveformSummaryVersionToVersionClass(analysis.version) ==
                WaveformFactory::VC_USE) {
            return std::unique_ptr<const Waveform>(
                    WaveformFactory::loadWaveformFromAnalysis(analysis));
        }
    }
    return nullptr;
}

mixxx::qml::LibraryWaveformColors parseColors(const QString& text) {
    const QStringList names = text.split(QChar('-'));
    if (names.size() == 3) {
        const mixxx::qml::LibraryWaveformColors colors{
                QColor(QString(QChar('#') + names[0])),
                QColor(QString(QChar('#') + names[1])),
                QColor(QString(QChar('#') + names[2]))};
        if (colors.low.isValid() && colors.mid.isValid() && colors.high.isValid()) {
            return colors;
        }
    }
    return {QColor(255, 46, 46), QColor(34, 230, 104), QColor(43, 146, 255)};
}

} // namespace

namespace mixxx {
namespace qml {

QImage renderLibraryWaveform(const Waveform& waveform,
        const QSize& size,
        const LibraryWaveformColors& colors) {
    // The channels alternate
    const int numFrames = waveform.getDataSize() / 2;
    if (numFrames <= 0 || size.isEmpty()) {
        return {};
    }
    const int width = size.width();
    const int height = size.height();

    int peak = 1;
    for (int i = 0; i < numFrames * 2; i += 2) {
        peak = std::max(peak, waveform.getAll(i) + waveform.getAll(i + 1));
    }

    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull()) {
        return {};
    }
    image.fill(Qt::transparent);
    for (int x = 0; x < width; ++x) {
        const int begin = static_cast<int>(static_cast<qint64>(x) * numFrames / width);
        const int end = std::max(begin + 1,
                static_cast<int>(static_cast<qint64>(x + 1) * numFrames / width));
        int all = 0;
        double low = 0;
        double mid = 0;
        double high = 0;
        for (int frame = begin; frame < end; ++frame) {
            const int i = frame * 2;
            all = std::max(all, waveform.getAll(i) + waveform.getAll(i + 1));
            low += waveform.getLow(i) + waveform.getLow(i + 1);
            mid += waveform.getMid(i) + waveform.getMid(i + 1);
            high += waveform.getHigh(i) + waveform.getHigh(i + 1);
        }
        // The same mix of the colors as in the overview of the decks
        const double red = low * colors.low.redF() + mid * colors.mid.redF() +
                high * colors.high.redF();
        const double green = low * colors.low.greenF() + mid * colors.mid.greenF() +
                high * colors.high.greenF();
        const double blue = low * colors.low.blueF() + mid * colors.mid.blueF() +
                high * colors.high.blueF();
        const double max = std::max({red, green, blue});
        const int columnHeight = all * height / peak;
        if (max <= 0.0 || columnHeight <= 0) {
            continue;
        }
        const QRgb color = qRgb(static_cast<int>(mixxx::vividComponent(red / max) * 255),
                static_cast<int>(mixxx::vividComponent(green / max) * 255),
                static_cast<int>(mixxx::vividComponent(blue / max) * 255));
        for (int y = height - columnHeight; y < height; ++y) {
            reinterpret_cast<QRgb*>(image.scanLine(y))[x] = color;
        }
    }
    return image;
}

bool isLibraryWaveformId(const QString& id) {
    return id.startsWith(kWaveformPrefix);
}

QUrl trackLocationToWaveformUrl(const QString& providerName, const QString& trackLocation) {
    return QUrl(QStringLiteral("image://") + providerName + QChar('/') + kWaveformPrefix +
            QString::number(s_revisions.value(trackLocation)) + QChar('/') +
            QString::fromLatin1(trackLocation.toUtf8().toBase64(
                    QByteArray::Base64UrlEncoding)));
}

void invalidateLibraryWaveform(const QString& trackLocation) {
    if (!trackLocation.isEmpty()) {
        ++s_revisions[trackLocation];
    }
}

LibraryWaveformResponse::LibraryWaveformResponse(
        QString id, const QSize& requestedSize, UserSettingsPointer pConfig)
        : m_id(std::move(id)),
          m_requestedSize(requestedSize.isEmpty()
                          ? kDefaultSize
                          : requestedSize.boundedTo(QSize(kMaxWidth, kMaxHeight))),
          m_pConfig(std::move(pConfig)),
          m_cancelled(false) {
    setAutoDelete(false);
}

QQuickTextureFactory* LibraryWaveformResponse::textureFactory() const {
    return QQuickTextureFactory::textureFactoryForImage(m_image);
}

void LibraryWaveformResponse::cancel() {
    m_cancelled = true;
}

void LibraryWaveformResponse::run() {
    // Tracks without a waveform get a transparent image, a null image would
    // be reported as an error
    m_image = QImage(1, 1, QImage::Format_ARGB32_Premultiplied);
    m_image.fill(Qt::transparent);
    if (m_cancelled) {
        emit finished();
        return;
    }

    const QString cacheKey = m_id + QChar('@') + QString::number(m_requestedSize.width()) +
            QChar('x') + QString::number(m_requestedSize.height());
    {
        std::lock_guard lock(s_imageCacheMutex);
        if (const QImage* pCachedImage = s_imageCache.object(cacheKey)) {
            m_image = *pCachedImage;
            emit finished();
            return;
        }
    }

    // waveform/<revision>/<location>/<colors>
    const QStringList parts = m_id.split(QChar('/'));
    if (parts.size() >= 3) {
        const QString trackLocation = QString::fromUtf8(QByteArray::fromBase64(
                parts[2].toLatin1(), QByteArray::Base64UrlEncoding));
        const auto pWaveform = loadWaveformSummary(m_pConfig, trackLocation);
        if (pWaveform) {
            const QImage image = renderLibraryWaveform(
                    *pWaveform, m_requestedSize, parseColors(parts.value(3)));
            if (!image.isNull()) {
                m_image = image;
                std::lock_guard lock(s_imageCacheMutex);
                s_imageCache.insert(cacheKey,
                        new QImage(image),
                        std::max<qsizetype>(1, image.sizeInBytes() / 1024));
            }
        }
    }
    emit finished();
}

} // namespace qml
} // namespace mixxx
