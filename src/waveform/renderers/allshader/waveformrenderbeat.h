#pragma once

#include <QColor>

#include "rendergraph/geometrynode.h"
#include "util/class.h"
#include "waveform/renderers/waveformrendererabstract.h"

class QDomNode;
class SkinContext;

namespace allshader {
class WaveformRenderBeat;
} // namespace allshader

class allshader::WaveformRenderBeat final
        : public QObject,
          public ::WaveformRendererAbstract,
          public rendergraph::GeometryNode {
    Q_OBJECT
  public:
    explicit WaveformRenderBeat(WaveformWidgetRenderer* waveformWidget,
            ::WaveformRendererAbstract::PositionSource type =
                    ::WaveformRendererAbstract::Play);

    // Pure virtual from WaveformRendererAbstract, not used
    void draw(QPainter* painter, QPaintEvent* event) override final;

    void setup(const QDomNode& node, const SkinContext& skinContext) override;

    // Virtuals for rendergraph::Node
    void preprocess() override;

  public slots:
    void setColor(const QColor& color) {
        m_color = color;
    }
    // [AI-GENERATED] With a valid color the beats are drawn as a ruler along
    // both edges instead of lines over the waveform: a tick for every beat,
    // in this color for the first one of every bar of 4 beats [AI-GENERATED]
    void setDownbeatColor(const QColor& color) {
        m_downbeatColor = color;
    }
    // [AI-GENERATED] The ruler in the measures of a player: how much a unit of
    // its screen is here. 0 for a part of the height of the waveform [AI-GENERATED]
    void setTickUnit(double tickUnit) {
        m_tickUnit = static_cast<float>(tickUnit);
    }
    // [AI-GENERATED] How far these ticks are from the edges, in units [AI-GENERATED]
    void setTickMargin(double tickMargin) {
        m_tickMargin = static_cast<float>(tickMargin);
    }

  public:
    // [AI-GENERATED] Where the ticks of setTickUnit() end, from the edge of the
    // waveform. 0 without a unit [AI-GENERATED]
    static float ticksEnd(float tickUnit, float tickMargin, float devicePixelRatio);

  private:
    QColor m_color;
    QColor m_downbeatColor;
    float m_tickUnit{0.f};
    float m_tickMargin{2.5f};
    bool m_isSlipRenderer;

    bool preprocessInner();

    DISALLOW_COPY_AND_ASSIGN(WaveformRenderBeat);
};
