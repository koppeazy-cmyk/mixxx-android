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
#include "analyzer/tracksensestore.h"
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
#include "waveform/renderers/playerwaveform.h"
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
constexpr double kCueImageHeight = 40.0;
constexpr double kCueTop = 2.5;
constexpr double kCueSize = 8.0;
constexpr double kCueFontSize = 7.0;
constexpr double kWaveformTop = 6.2;
constexpr double kWaveformBottom = 31.0;
constexpr double kSectionsTop = 33.5;
constexpr double kSectionsHeight = 4.3;
// Half of a cue, for the ones at the start and at the end
constexpr double kSideMargin = 4.0;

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
    QList<mixxx::qml::LibraryWaveformSection> sections;
    double trackFrames = 0;
};

QList<mixxx::qml::LibraryWaveformSection> loadSections(const QString& trackLocation) {
    QList<mixxx::qml::LibraryWaveformSection> sections;
    const auto result = mixxx::analyzer::TrackSenseStore::load(trackLocation);
    if (!result || !result->isValid()) {
        return sections;
    }
    for (const auto& section : result->sections) {
        // The colors of the sections of the decks
        sections.append({section.startFrame / result->totalFrames,
                section.endFrame / result->totalFrames,
                mixxx::vividColor(QColor::fromRgb(section.colorRgb))});
    }
    return sections;
}

/// What the waveform has at one column of an image
struct WaveformColumn {
    // 0.0 to 1.0, relative to the peak of the track
    double height = 0;
    double low = 0;
    double mid = 0;
    double high = 0;
};

QList<WaveformColumn> waveformColumns(const Waveform& waveform, int width) {
    // The channels alternate
    const int numFrames = waveform.getDataSize() / 2;
    QList<WaveformColumn> columns;
    if (numFrames <= 0 || width <= 0) {
        return columns;
    }
    int peak = 1;
    for (int i = 0; i < numFrames * 2; i += 2) {
        peak = std::max(peak, waveform.getAll(i) + waveform.getAll(i + 1));
    }
    columns.reserve(width);
    for (int x = 0; x < width; ++x) {
        const int begin = static_cast<int>(static_cast<qint64>(x) * numFrames / width);
        const int end = std::max(begin + 1,
                static_cast<int>(static_cast<qint64>(x + 1) * numFrames / width));
        int all = 0;
        WaveformColumn column;
        for (int frame = begin; frame < end; ++frame) {
            const int i = frame * 2;
            all = std::max(all, waveform.getAll(i) + waveform.getAll(i + 1));
            column.low += waveform.getLow(i) + waveform.getLow(i + 1);
            column.mid += waveform.getMid(i) + waveform.getMid(i + 1);
            column.high += waveform.getHigh(i) + waveform.getHigh(i + 1);
        }
        column.height = static_cast<double>(all) / peak;
        columns.append(column);
    }
    return columns;
}

/// The same mix of the colors as in the overview of the decks, invalid for a
/// column without a signal
QColor mixedColor(const WaveformColumn& column,
        const mixxx::qml::LibraryWaveformColors& colors) {
    const double red = column.low * colors.low.redF() +
            column.mid * colors.mid.redF() + column.high * colors.high.redF();
    const double green = column.low * colors.low.greenF() +
            column.mid * colors.mid.greenF() + column.high * colors.high.greenF();
    const double blue = column.low * colors.low.blueF() +
            column.mid * colors.mid.blueF() + column.high * colors.high.blueF();
    const double max = std::max({red, green, blue});
    if (max <= 0.0) {
        return {};
    }
    return QColor(static_cast<int>(mixxx::vividComponent(red / max) * 255),
            static_cast<int>(mixxx::vividComponent(green / max) * 255),
            static_cast<int>(mixxx::vividComponent(blue / max) * 255));
}

/// The color at a height of the waveform (0.0 to 1.0) in a column that is
/// `columnHeight` high: darker to the top, and lighter in the lower part of the
/// column
QRgb shadedColor(const QColor& color, double height, double columnHeight) {
    const double brightness = 0.95 - 0.45 * height;
    const bool light = height < columnHeight * 0.38;
    const auto shade = [brightness, light](int component) {
        const double shaded = component * brightness;
        return std::min(255,
                qRound(light ? shaded * 0.85 + component * 0.1 + 38 : shaded));
    };
    return qRgb(shade(color.red()), shade(color.green()), shade(color.blue()));
}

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
        data.sections = loadSections(trackLocation);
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
    if (waveform.getDataSize() < 2 || size.isEmpty()) {
        return {};
    }
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull()) {
        return {};
    }
    image.fill(Qt::transparent);
    const QList<WaveformColumn> columns = waveformColumns(waveform, size.width());
    for (int x = 0; x < columns.size(); ++x) {
        const QColor color = mixedColor(columns[x], colors);
        if (!color.isValid()) {
            continue;
        }
        const int columnHeight = static_cast<int>(columns[x].height * size.height());
        for (int y = size.height() - columnHeight; y < size.height(); ++y) {
            reinterpret_cast<QRgb*>(image.scanLine(y))[x] = color.rgb();
        }
    }
    return image;
}

QImage renderLibraryWaveformWithCues(const Waveform& waveform,
        const QSize& size,
        const LibraryWaveformColors& colors,
        const QList<LibraryWaveformCue>& cues,
        double trackFrames,
        const QList<LibraryWaveformSection>& sections,
        LibraryWaveformStyle style) {
    const double scale = size.height() / kCueImageHeight;
    const int left = qRound(kSideMargin * scale);
    const int width = size.width() - 2 * left;
    const int top = qRound(kWaveformTop * scale);
    const int bottom = qRound(kWaveformBottom * scale);
    if (waveform.getDataSize() < 2 || width <= 0 || bottom <= top) {
        return {};
    }
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull()) {
        return {};
    }
    image.fill(Qt::transparent);

    // Their two bars are drawn below
    const bool player = style == LibraryWaveformStyle::Player ||
            style == LibraryWaveformStyle::Blue;
    const QList<WaveformColumn> columns = player
            ? QList<WaveformColumn>()
            : waveformColumns(waveform, width);
    for (int x = 0; x < columns.size(); ++x) {
        const WaveformColumn& column = columns[x];
        const double sum = column.low + column.mid + column.high;
        const QColor color = mixedColor(column, colors);
        if (sum <= 0 || !color.isValid()) {
            continue;
        }
        const int columnHeight = static_cast<int>(column.height * (bottom - top));
        for (int y = bottom - columnHeight; y < bottom; ++y) {
            // Of the middle of the pixel
            const double height = (bottom - y - 0.5) / (bottom - top);
            QRgb pixel;
            if (style == LibraryWaveformStyle::Layers) {
                const double level = height / column.height * sum;
                pixel = (level < column.low                      ? colors.low
                                : level < column.low + column.mid ? colors.mid
                                                                  : colors.high)
                                .rgb();
            } else {
                pixel = shadedColor(color, height, column.height);
            }
            reinterpret_cast<QRgb*>(image.scanLine(y))[left + x] = pixel;
        }
    }

    QPainter painter(&image);
    if (player) {
        painter.drawImage(left,
                top,
                renderPlayerWaveform(waveform,
                        QSize(width, bottom - top),
                        waveform.getDataSize(),
                        style == LibraryWaveformStyle::Blue));
    }
    const int sectionsTop = qRound(kSectionsTop * scale);
    const int sectionsHeight = qRound(kSectionsHeight * scale);
    for (const auto& section : sections) {
        const int start = qRound(std::clamp(section.start, 0.0, 1.0) * width);
        const int end = qRound(std::clamp(section.end, 0.0, 1.0) * width);
        // With a thin line up to the next section
        painter.fillRect(left + start,
                sectionsTop,
                std::max(1, end - start - 2),
                sectionsHeight,
                section.color);
    }

    if (trackFrames > 0) {
        QFont font(QStringLiteral("Open Sans"));
        font.setBold(true);
        font.setPixelSize(std::max(1, qRound(kCueFontSize * scale)));
        painter.setFont(font);
        painter.setPen(Qt::black);
        const int cueTop = qRound(kCueTop * scale);
        const int cueSize = qRound(kCueSize * scale);

        QList<LibraryWaveformCue> sortedCues;
        for (const auto& cue : cues) {
            if (cue.hotCue >= 0 && cue.hotCue < kNumCues && cue.positionFrames >= 0) {
                sortedCues.append(cue);
            }
        }
        std::stable_sort(sortedCues.begin(),
                sortedCues.end(),
                [](const auto& lhs, const auto& rhs) {
                    return lhs.positionFrames < rhs.positionFrames;
                });
        // Cues that are close to each other move apart, so that all letters can
        // be read: to the right, and back from the end of the image
        QList<int> lefts;
        int next = 0;
        for (const auto& cue : std::as_const(sortedCues)) {
            const int center = left + qRound(width * cue.positionFrames / trackFrames);
            lefts.append(std::max(center - cueSize / 2, next));
            next = lefts.last() + cueSize + 1;
        }
        int last = size.width() - cueSize;
        for (qsizetype i = lefts.size() - 1; i >= 0; --i) {
            lefts[i] = std::min(lefts[i], last);
            last = lefts[i] - cueSize - 1;
        }
        for (qsizetype i = 0; i < sortedCues.size(); ++i) {
            const QRect rect(lefts[i], cueTop, cueSize, cueSize);
            painter.fillRect(rect, sortedCues[i].color);
            painter.drawText(rect,
                    Qt::AlignCenter,
                    QString(QChar('A' + sortedCues[i].hotCue)));
        }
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

void updateLibraryWaveformSections(const Track& track) {
    invalidateLibraryWaveform(track.getLocation());
    emit LibraryWaveformNotifier::instance()->waveformChanged(track.getId());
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

    // waveform/<revision>/<location>/<colors>[/cues[/<style>]]
    const QStringList parts = m_id.split(QChar('/'));
    if (parts.size() >= 3) {
        const QString trackLocation = QString::fromUtf8(QByteArray::fromBase64(
                parts[2].toLatin1(), QByteArray::Base64UrlEncoding));
        const bool withCues = parts.value(4) == QLatin1String("cues");
        const LibraryWaveformData data =
                loadWaveformSummary(m_pConfig, trackLocation, withCues);
        if (data.pWaveform) {
            const LibraryWaveformColors colors = parseColors(parts.value(3));
            const QString styleName = parts.value(5);
            const LibraryWaveformStyle style = styleName == QLatin1String("player")
                    ? LibraryWaveformStyle::Player
                    : styleName == QLatin1String("blue")
                    ? LibraryWaveformStyle::Blue
                    : styleName == QLatin1String("layers")
                    ? LibraryWaveformStyle::Layers
                    : LibraryWaveformStyle::Mixed;
            const QImage image = withCues
                    ? renderLibraryWaveformWithCues(*data.pWaveform,
                              m_requestedSize,
                              colors,
                              data.cues,
                              data.trackFrames,
                              data.sections,
                              style)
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
