#include "qml/librarywaveformloader.h"

#include <QCache>
#include <QFont>
#include <QHash>
#include <QPainter>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStringList>
#include <algorithm>
#include <memory>
#include <mutex>
#include <utility>

#include "analyzer/analyzertracksense.h"
#include "engine/engine.h"
#include "library/dao/analysisdao.h"
#include "library/library.h"
#include "moc_librarywaveformloader.cpp"
#include "qml/qmllibraryproxy.h"
#include "track/cue.h"
#include "track/track.h"
#include "track/trackid.h"
#include "util/color/rgbcolor.h"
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

constexpr int kNumCues = 8;
// The height of the image in dp, the unit of the sizes of the cues
constexpr double kCueImageHeight = 30.0;
constexpr double kCueSize = 4.0;
constexpr double kCueFontSize = 4.3;
constexpr double kCueStripHeight = 5.0;

// The hot cues of the loaded tracks that aren't in the database yet
std::mutex s_unsavedCuesMutex;
QHash<TrackId, QList<mixxx::qml::LibraryWaveformCue>> s_unsavedCues;

mixxx::qml::LibraryWaveformCue makeCue(int hotCue,
        double positionFrames,
        mixxx::RgbColor color,
        const QString& label) {
    // The database keeps the colors of older versions until the track is loaded
    return {hotCue,
            positionFrames,
            mixxx::vividColor(mixxx::RgbColor::toQColor(
                    mixxx::AnalyzerTrackSense::currentAiMagicCueColor(color, label)))};
}

QList<mixxx::qml::LibraryWaveformCue> loadCues(
        const QSqlDatabase& database, TrackId trackId) {
    {
        std::lock_guard lock(s_unsavedCuesMutex);
        const auto it = s_unsavedCues.constFind(trackId);
        if (it != s_unsavedCues.constEnd()) {
            return it.value();
        }
    }
    QList<mixxx::qml::LibraryWaveformCue> cues;
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
            "SELECT hotcue, position, color, label FROM cues"
            " WHERE track_id = :id AND hotcue >= 0 AND hotcue < :count"
            " ORDER BY hotcue"));
    query.bindValue(QStringLiteral(":id"), trackId.toVariant());
    query.bindValue(QStringLiteral(":count"), kNumCues);
    if (!query.exec()) {
        return cues;
    }
    while (query.next()) {
        const double position = query.value(1).toDouble();
        const auto color = mixxx::RgbColor::fromQVariant(query.value(2));
        if (position < 0 || !color) {
            continue;
        }
        cues.append(makeCue(query.value(0).toInt(),
                position / mixxx::kEngineChannelOutputCount,
                *color,
                query.value(3).toString()));
    }
    return cues;
}

struct LibraryWaveformData {
    std::unique_ptr<const Waveform> pWaveform;
    QList<mixxx::qml::LibraryWaveformCue> cues;
    double trackFrames = 0;
};

/// Reads the waveform summary of a track in the library and its hot cues,
/// without a waveform if it isn't in the library or not analyzed yet
LibraryWaveformData loadWaveformSummary(const UserSettingsPointer& pConfig,
        const QString& trackLocation,
        bool withCues) {
    Library* pLibrary = mixxx::qml::QmlLibraryProxy::get();
    if (!pLibrary || !pConfig) {
        return {};
    }
    const mixxx::DbConnectionPooler dbConnectionPooler(pLibrary->dbConnectionPool());
    QSqlDatabase database = mixxx::DbConnectionPooled(pLibrary->dbConnectionPool());
    if (!database.isOpen()) {
        return {};
    }
    LibraryWaveformData data;
    TrackId trackId;
    {
        QSqlQuery query(database);
        query.prepare(QStringLiteral(
                "SELECT library.id, library.samplerate, library.duration"
                " FROM library INNER JOIN track_locations"
                " ON library.location = track_locations.id"
                " WHERE track_locations.location = :location"));
        query.bindValue(QStringLiteral(":location"), trackLocation);
        if (!query.exec() || !query.next()) {
            return {};
        }
        trackId = TrackId(query.value(0));
        data.trackFrames = query.value(1).toDouble() * query.value(2).toDouble();
    }
    if (!trackId.isValid()) {
        return {};
    }
    AnalysisDao analysisDao(pConfig);
    analysisDao.initialize(database);
    const QList<AnalysisDao::AnalysisInfo> analyses =
            analysisDao.getAnalysesForTrackByType(
                    trackId, AnalysisDao::TYPE_WAVESUMMARY);
    for (const auto& analysis : analyses) {
        if (WaveformFactory::waveformSummaryVersionToVersionClass(analysis.version) ==
                WaveformFactory::VC_USE) {
            data.pWaveform.reset(WaveformFactory::loadWaveformFromAnalysis(analysis));
            break;
        }
    }
    if (withCues && data.pWaveform) {
        data.cues = loadCues(database, trackId);
    }
    return data;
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
    return {QColor(153, 12, 27), QColor(12, 144, 48), QColor(45, 90, 255)};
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

QImage renderLibraryWaveformWithCues(const Waveform& waveform,
        const QSize& size,
        const LibraryWaveformColors& colors,
        const QList<LibraryWaveformCue>& cues,
        double trackFrames) {
    const double scale = size.height() / kCueImageHeight;
    const int stripHeight = qRound(kCueStripHeight * scale);
    const QImage waveformImage = renderLibraryWaveform(
            waveform, QSize(size.width(), size.height() - stripHeight), colors);
    if (waveformImage.isNull()) {
        return {};
    }
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull()) {
        return {};
    }
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.drawImage(0, stripHeight, waveformImage);
    if (trackFrames <= 0) {
        painter.end();
        return image;
    }
    QFont font(QStringLiteral("Open Sans"));
    font.setBold(true);
    font.setPixelSize(std::max(1, qRound(kCueFontSize * scale)));
    painter.setFont(font);
    painter.setPen(Qt::black);
    const int cueSize = qRound(kCueSize * scale);
    for (const auto& cue : cues) {
        if (cue.hotCue < 0 || cue.hotCue >= kNumCues || cue.positionFrames < 0) {
            continue;
        }
        const int center = qRound(size.width() * cue.positionFrames / trackFrames);
        const QRect rect(std::clamp(center - cueSize / 2,
                                 0,
                                 std::max(0, size.width() - cueSize)),
                0,
                cueSize,
                cueSize);
        painter.fillRect(rect, cue.color);
        painter.drawText(rect, Qt::AlignCenter, QString(QChar('A' + cue.hotCue)));
    }
    painter.end();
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

void setUnsavedLibraryWaveformCues(const Track& track) {
    const TrackId trackId = track.getId();
    if (!trackId.isValid()) {
        return;
    }
    QList<LibraryWaveformCue> cues;
    const QList<CuePointer> trackCues = track.getCuePoints();
    for (const CuePointer& pCue : trackCues) {
        if (pCue && pCue->getHotCue() >= 0 && pCue->getHotCue() < kNumCues &&
                pCue->getPosition().isValid()) {
            cues.append(makeCue(pCue->getHotCue(),
                    pCue->getPosition().value(),
                    pCue->getColor(),
                    pCue->getLabel()));
        }
    }
    {
        std::lock_guard lock(s_unsavedCuesMutex);
        const auto it = s_unsavedCues.constFind(trackId);
        if (it != s_unsavedCues.constEnd() && it.value() == cues) {
            return;
        }
        s_unsavedCues.insert(trackId, cues);
    }
    invalidateLibraryWaveform(track.getLocation());
    emit LibraryWaveformNotifier::instance()->waveformChanged(trackId);
}

void clearUnsavedLibraryWaveformCues(TrackId trackId) {
    std::lock_guard lock(s_unsavedCuesMutex);
    s_unsavedCues.remove(trackId);
}

// static
LibraryWaveformNotifier* LibraryWaveformNotifier::instance() {
    static LibraryWaveformNotifier s_notifier;
    return &s_notifier;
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

    // waveform/<revision>/<location>/<colors>[/cues]
    const QStringList parts = m_id.split(QChar('/'));
    if (parts.size() >= 3) {
        const QString trackLocation = QString::fromUtf8(QByteArray::fromBase64(
                parts[2].toLatin1(), QByteArray::Base64UrlEncoding));
        const bool withCues = parts.value(4) == QLatin1String("cues");
        const LibraryWaveformData data =
                loadWaveformSummary(m_pConfig, trackLocation, withCues);
        if (data.pWaveform) {
            const LibraryWaveformColors colors = parseColors(parts.value(3));
            const QImage image = withCues
                    ? renderLibraryWaveformWithCues(*data.pWaveform,
                              m_requestedSize,
                              colors,
                              data.cues,
                              data.trackFrames)
                    : renderLibraryWaveform(*data.pWaveform, m_requestedSize, colors);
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
