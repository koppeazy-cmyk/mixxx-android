#pragma once

#include <QColor>
#include <QObject>
#include <QVector2D>

#include "rendergraph/node.h"
#include "util/class.h"
#include "waveform/renderers/waveformmarkrange.h"
#include "waveform/renderers/waveformrendererabstract.h"

class QDomNode;
class SkinContext;

namespace rendergraph {
class GeometryNode;
} // namespace rendergraph

namespace allshader {
class WaveformRenderMarkRange;
} // namespace allshader

class allshader::WaveformRenderMarkRange final : public QObject,
                                                 public ::WaveformRendererAbstract,
                                                 public rendergraph::Node {
  public:
    explicit WaveformRenderMarkRange(WaveformWidgetRenderer* waveformWidget);

    void addRange(WaveformMarkRange&& range) {
        m_markRanges.push_back(std::move(range));
    }

    // [AI-GENERATED] The ranges stay between the ticks of the beats, see
    // WaveformRenderBeat::setTickUnit(). 0 for the whole height [AI-GENERATED]
    void setTickUnit(double tickUnit) {
        m_tickUnit = static_cast<float>(tickUnit);
    }
    // [AI-GENERATED] See WaveformRenderBeat::setTickMargin() [AI-GENERATED]
    void setTickMargin(double tickMargin) {
        m_tickMargin = static_cast<float>(tickMargin);
    }

    // Pure virtual from WaveformRendererAbstract, not used
    void draw(QPainter* painter, QPaintEvent* event) override final;

    void setup(const QDomNode& node, const SkinContext& skinContext) override;

    void update() override;

  private:
    void updateNode(rendergraph::GeometryNode* pChild,
            QColor color,
            QVector2D lt,
            QVector2D rb);

    std::vector<WaveformMarkRange> m_markRanges;
    float m_tickUnit{0.f};
    float m_tickMargin{2.5f};

    DISALLOW_COPY_AND_ASSIGN(WaveformRenderMarkRange);
};
