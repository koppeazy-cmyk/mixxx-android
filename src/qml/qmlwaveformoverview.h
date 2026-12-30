#pragma once

#include <QPainter>
#include <QPointer>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickPaintedItem>
#include <QString>
#include <memory>

#include "control/controlproxy.h"
#include "qmltrackproxy.h"
#include "waveform/waveform.h"

class ControlProxy;

namespace mixxx {
namespace qml {

class QmlWaveformOverview : public QQuickPaintedItem {
    Q_OBJECT
    Q_FLAGS(Channels)
    Q_PROPERTY(QString group READ getGroup WRITE setGroup NOTIFY groupChanged)
    Q_PROPERTY(mixxx::qml::QmlTrackProxy* track READ getTrack WRITE setTrack
                    NOTIFY trackChanged REQUIRED)
    Q_PROPERTY(mixxx::qml::QmlWaveformOverview::Channels channels READ
                    getChannels WRITE setChannels NOTIFY channelsChanged)
    Q_PROPERTY(mixxx::qml::QmlWaveformOverview::Renderer renderer READ
                    renderer WRITE setRenderer NOTIFY rendererChanged)
    Q_PROPERTY(bool stereo READ stereo WRITE setStereo NOTIFY stereoChanged)
    Q_PROPERTY(bool normalized READ normalized WRITE setNormalized NOTIFY
                    normalizedChanged)
    Q_PROPERTY(bool minuteMarkers READ minuteMarkers WRITE setMinuteMarkers
                    NOTIFY minuteMarkersChanged)
    Q_PROPERTY(double analyzerProgress READ analyzerProgress WRITE setAnalyzerProgress
                    NOTIFY analyzerProgressChanged)
    Q_PROPERTY(QColor colorHigh MEMBER m_colorHigh NOTIFY colorHighChanged)
    Q_PROPERTY(QColor colorMid MEMBER m_colorMid NOTIFY colorMidChanged)
    Q_PROPERTY(QColor colorLow MEMBER m_colorLow NOTIFY colorLowChanged)
    QML_NAMED_ELEMENT(WaveformOverview)

  public:
    enum class ChannelFlag : int {
        LeftChannel = 1,
        RightChannel = 2,
        BothChannels = LeftChannel | RightChannel,
    };
    Q_DECLARE_FLAGS(Channels, ChannelFlag)

    enum class Renderer {
        RGB = 1,
        Filtered = 2,
        HSV = 3,
        // [AI-GENERATED] The bands one over the other, in the height of RGB [AI-GENERATED]
        ThreeBand = 4,
        // [AI-GENERATED] Two bars like in rekordbox, see renderPlayerWaveform().
        // Without stereo only, always scaled to the peak of the track [AI-GENERATED]
        Player = 5,
        // [AI-GENERATED] The same in blue, see kPlayerBlues [AI-GENERATED]
        PlayerBlue = 6,
    };
    Q_ENUM(Renderer)

    QmlWaveformOverview(QQuickItem* parent = nullptr);
    ~QmlWaveformOverview() override = default;

    void paint(QPainter* painter) override;
    void componentComplete() override;

    void setTrack(QmlTrackProxy* track);
    QmlTrackProxy* getTrack() const;
    void setGroup(const QString& group);
    QString getGroup() const {
        return m_group;
    }

    void setChannels(Channels channels);
    Channels getChannels() const;
    Renderer renderer() const {
        return m_renderer;
    }
    void setRenderer(Renderer renderer);
    bool stereo() const {
        return m_stereo;
    }
    void setStereo(bool stereo);
    bool normalized() const {
        return m_normalized;
    }
    void setNormalized(bool normalized);
    bool minuteMarkers() const {
        return m_minuteMarkers;
    }
    void setMinuteMarkers(bool minuteMarkers);
    double analyzerProgress() const {
        return m_analyzerProgress;
    }
    void setAnalyzerProgress(double analyzerProgress);
  private slots:
    void slotWaveformUpdated();

  signals:
    void groupChanged();
    void trackChanged();
    void channelsChanged(mixxx::qml::QmlWaveformOverview::Channels channels);
    void rendererChanged(mixxx::qml::QmlWaveformOverview::Renderer renderer);
    void stereoChanged();
    void normalizedChanged();
    void minuteMarkersChanged();
    void analyzerProgressChanged();
    void colorHighChanged(const QColor& color);
    void colorMidChanged(const QColor& color);
    void colorLowChanged(const QColor& color);

  private:
    void drawFiltered(QPainter* pPainter,
            Channels channels,
            ConstWaveformPointer pWaveform,
            int completion) const;
    void drawRgb(QPainter* pPainter,
            Channels channels,
            ConstWaveformPointer pWaveform,
            int completion) const;
    // [AI-GENERATED] The RGB renderer with both channels in one, as solid bars
    // of one pixel of the screen [AI-GENERATED]
    void drawRgbBars(QPainter* pPainter,
            ConstWaveformPointer pWaveform,
            int completion,
            double amplitudeScale) const;
    void drawHsv(QPainter* pPainter,
            Channels channels,
            ConstWaveformPointer pWaveform,
            int completion) const;
    void drawMinuteMarkers(QPainter* pPainter, double duration) const;
    QColor getRgbPenColor(ConstWaveformPointer pWaveform, int completion) const;
    QColor getRgbPenColor(qreal low, qreal mid, qreal high) const;
    QString m_group;
    QmlTrackProxy* m_pTrack;
    std::unique_ptr<ControlProxy> m_pReplayGain;
    std::unique_ptr<ControlProxy> m_pReplayGainEnabled;
    std::unique_ptr<ControlProxy> m_pReplayGainBoost;
    std::unique_ptr<ControlProxy> m_pReplayGainDefaultBoost;
    Channels m_channels;
    Renderer m_renderer;
    bool m_stereo;
    bool m_normalized;
    bool m_minuteMarkers;
    double m_analyzerProgress{-1.0};
    QColor m_colorHigh;
    QColor m_colorMid;
    QColor m_colorLow;
};

} // namespace qml
} // namespace mixxx
