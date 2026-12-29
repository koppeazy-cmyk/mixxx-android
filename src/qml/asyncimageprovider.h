#pragma once

#include <QImage>
#include <QQuickAsyncImageProvider>
#include <QRunnable>
#include <QSize>
#include <QString>
#include <QThread>
#include <QThreadPool>
#include <memory>

#include "library/coverart.h"
#include "library/trackcollectionmanager.h"
#include "preferences/usersettings.h"

namespace mixxx {
namespace qml {

class AsyncImageResponse : public QQuickImageResponse, public QRunnable {
    Q_OBJECT
  public:
    AsyncImageResponse(
            QString id,
            QSize requestedSize,
            std::shared_ptr<TrackCollectionManager> pTrackCollectionManager);

    QQuickTextureFactory* textureFactory() const override;

    void run() override;

  private:
    QString m_id;
    QSize m_requestedSize;
    std::shared_ptr<TrackCollectionManager> m_pTrackCollectionManager;

    QImage m_image;
};

class AsyncImageProvider : public QQuickAsyncImageProvider {
  public:
    /// Without a config there are no waveforms, only cover art
    explicit AsyncImageProvider(
            std::shared_ptr<TrackCollectionManager> pTrackCollectionManager,
            UserSettingsPointer pConfig = {});

    QQuickImageResponse* requestImageResponse(
            const QString& id, const QSize& requestedSize) override;

    static const QString kProviderName;
    static QUrl trackLocationToCoverArtUrl(const QString& trackLocation);
    static QString coverArtUrlIdToTrackLocation(const QString& coverArtUrlId);

  private:
    QThreadPool pool;
    // The waveforms have a thread of their own, so they never delay the covers
    QThreadPool m_waveformPool;
    std::shared_ptr<TrackCollectionManager> m_pTrackCollectionManager;
    UserSettingsPointer m_pConfig;
};

} // namespace qml
} // namespace mixxx
