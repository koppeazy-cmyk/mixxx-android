#include "waveform/renderers/allshader/waveformrenderbeat.h"

#include <QDomNode>
#include <QVector4D>

#include "engine/engine.h"
#include "moc_waveformrenderbeat.cpp"
#include "rendergraph/geometry.h"
#include "rendergraph/material/rgbamaterial.h"
#include "rendergraph/vertexupdaters/rgbavertexupdater.h"
#include "skin/legacy/skincontext.h"
#include "track/track.h"
#include "util/colorcomponents.h"
#include "waveform/renderers/waveformwidgetrenderer.h"
#include "waveform/waveform.h"
#include "waveform/waveformwidgetfactory.h"
#include "widget/wskincolor.h"

using namespace rendergraph;

namespace {

constexpr int kBeatsPerBar = 4;
// The ticks at both ends of the line of a downbeat
constexpr float kDownbeatTickWidth = 3.f;
constexpr float kDownbeatTickBreadthRatio = 0.12f;

QVector4D toVector(const QColor& color) {
    float r, g, b, a;
    getRgbF(color, &r, &g, &b, &a);
    return {r, g, b, a};
}

} // namespace

namespace allshader {

WaveformRenderBeat::WaveformRenderBeat(WaveformWidgetRenderer* waveformWidget,
        ::WaveformRendererAbstract::PositionSource type)
        : ::WaveformRendererAbstract(waveformWidget),
          m_isSlipRenderer(type == ::WaveformRendererAbstract::Slip) {
    initForRectangles<RGBAMaterial>(0);
    setUsePreprocess(true);
}

void WaveformRenderBeat::setup(const QDomNode& node, const SkinContext& skinContext) {
    m_color = QColor(skinContext.selectString(node, QStringLiteral("BeatColor")));
    m_color = WSkinColor::getCorrectColor(m_color).toRgb();
}

void WaveformRenderBeat::draw(QPainter* painter, QPaintEvent* event) {
    Q_UNUSED(painter);
    Q_UNUSED(event);
    DEBUG_ASSERT(false);
}

void WaveformRenderBeat::preprocess() {
    if (!preprocessInner()) {
        geometry().allocate(0);
        markDirtyGeometry();
    }
}

bool WaveformRenderBeat::preprocessInner() {
    const TrackPointer trackInfo = m_waveformRenderer->getTrackInfo();

    if (!trackInfo || (m_isSlipRenderer && !m_waveformRenderer->isSlipActive())) {
        return false;
    }

    const bool isStemTrack = trackInfo && trackInfo->hasStem() &&
            trackInfo->getWaveform() && trackInfo->getWaveform()->hasStem();
    const bool splitStemTracks = isStemTrack && WaveformWidgetFactory::isCreated() &&
            WaveformWidgetFactory::instance()->isStemSplitTracks();

    auto positionType = m_isSlipRenderer ? ::WaveformRendererAbstract::Slip
                                         : ::WaveformRendererAbstract::Play;

    mixxx::BeatsPointer trackBeats = trackInfo->getBeats();
    if (!trackBeats) {
        return false;
    }

#ifndef __SCENEGRAPH__
    int alpha = m_waveformRenderer->getBeatGridAlpha();
    if (alpha == 0) {
        return false;
    }
    m_color.setAlphaF(alpha / 100.0f);
#endif

    if (!m_color.alpha()) {
        // Don't render the beatgrid lines is there are fully transparent
        return false;
    }

    const float devicePixelRatio = m_waveformRenderer->getDevicePixelRatio();

    const double trackSamples = m_waveformRenderer->getTrackSamples();
    if (trackSamples <= 0.0) {
        return false;
    }

    const double firstDisplayedPosition =
            m_waveformRenderer->getFirstDisplayedPosition(positionType);
    const double lastDisplayedPosition =
            m_waveformRenderer->getLastDisplayedPosition(positionType);

    const auto startPosition = mixxx::audio::FramePos::fromEngineSamplePos(
            firstDisplayedPosition * trackSamples);
    const auto endPosition = mixxx::audio::FramePos::fromEngineSamplePos(
            lastDisplayedPosition * trackSamples);

    if (!startPosition.isValid() || !endPosition.isValid()) {
        return false;
    }

    const float rendererBreadth = m_waveformRenderer->getBreadth();

    const int numVerticesPerLine = 6; // 2 triangles

    const auto firstBeat = trackBeats->iteratorFrom(startPosition);

    // [AI-GENERATED] Counted from the first marker of the beatgrid, which is
    // on a downbeat, like the beat_in_bar control [AI-GENERATED]
    const bool showDownbeats = m_downbeatColor.isValid() && !m_isSlipRenderer &&
            firstBeat != trackBeats->cend();
    int firstBeatInBar = 0;
    if (showDownbeats) {
        const int index = firstBeat - trackBeats->cfirstmarker();
        firstBeatInBar = ((index % kBeatsPerBar) + kBeatsPerBar) % kBeatsPerBar;
    }

    // Count the number of beats in the range to reserve space in the m_vertices vector.
    // Note that we could also use
    //   int numBearsInRange = trackBeats->numBeatsInRange(startPosition, endPosition);
    // for this, but there have been reports of that method failing with a DEBUG_ASSERT.
    int numBeatsInRange = 0;
    int numDownbeatsInRange = 0;
    int beatInBar = firstBeatInBar;
    for (auto it = firstBeat;
            it != trackBeats->cend() && *it <= endPosition;
            ++it) {
        numBeatsInRange++;
        if (showDownbeats && beatInBar == 0) {
            numDownbeatsInRange++;
        }
        beatInBar = (beatInBar + 1) % kBeatsPerBar;
    }

    const int numBoxesPerBeat = (m_isSlipRenderer && splitStemTracks)
            ? mixxx::kMaxSupportedStems
            : 1;
    const int numTicksPerDownbeat = 2;
    const int reserved = numVerticesPerLine *
            (numBeatsInRange * numBoxesPerBeat +
                    numDownbeatsInRange * numTicksPerDownbeat);
    geometry().allocate(reserved);

    RGBAVertexUpdater vertexUpdater{
            geometry().vertexDataAs<Geometry::RGBAColoredPoint2D>()};

    const QVector4D beatColor = toVector(m_color);
    QVector4D downbeatColor = beatColor;
    if (showDownbeats) {
        downbeatColor = toVector(m_downbeatColor);
        // Follows the opacity of the beatgrid
        downbeatColor.setW(downbeatColor.w() * beatColor.w());
    }
    const float tickBreadth = rendererBreadth * kDownbeatTickBreadthRatio;
    const float tickOffset = (kDownbeatTickWidth - 1.f) / 2.f;

    const float boxBreadth = splitStemTracks
            ? rendererBreadth / static_cast<float>(mixxx::kMaxSupportedStems)
            : rendererBreadth;

    beatInBar = firstBeatInBar;
    for (auto it = firstBeat;
            it != trackBeats->cend() && *it <= endPosition;
            ++it) {
        const bool isDownbeat = showDownbeats && beatInBar == 0;
        beatInBar = (beatInBar + 1) % kBeatsPerBar;

        double beatPosition = it->toEngineSamplePos();
        double xBeatPoint =
                m_waveformRenderer->transformSamplePositionInRendererWorld(
                        beatPosition, positionType);

        xBeatPoint = qRound(xBeatPoint * devicePixelRatio) / devicePixelRatio;

        const float x1 = static_cast<float>(xBeatPoint);
        const float x2 = x1 + 1.f;

        if (m_isSlipRenderer && splitStemTracks) {
            for (int stemIdx = 0; stemIdx < mixxx::kMaxSupportedStems; ++stemIdx) {
                const float posy1 = stemIdx * boxBreadth;
                const float posy2 = posy1 + boxBreadth / 2.f;
                vertexUpdater.addRectangle({x1, posy1}, {x2, posy2}, beatColor);
            }
        } else {
            vertexUpdater.addRectangle({x1, 0.f},
                    {x2, m_isSlipRenderer ? rendererBreadth / 2 : rendererBreadth},
                    isDownbeat ? downbeatColor : beatColor);
        }
        if (isDownbeat) {
            const float tickX1 = x1 - tickOffset;
            const float tickX2 = x2 + tickOffset;
            vertexUpdater.addRectangle(
                    {tickX1, 0.f}, {tickX2, tickBreadth}, downbeatColor);
            vertexUpdater.addRectangle({tickX1, rendererBreadth - tickBreadth},
                    {tickX2, rendererBreadth},
                    downbeatColor);
        }
    }
    markDirtyGeometry();

    DEBUG_ASSERT(reserved == vertexUpdater.index());

    return true;
}

} // namespace allshader
