#pragma once
#include <QObject>
#include <QQmlEngine>

#include "effects/effectsmanager.h"
#include "qml/qmlchainpresetmodel.h"
#include "qml/qmleffectslotproxy.h"
#include "qml/qmleffectunitproxy.h"
#include "qml/qmlvisibleeffectsmodel.h"

namespace mixxx {
namespace qml {

class QmlChainPresetModel;

class QmlEffectsManagerProxy : public QObject {
    Q_OBJECT
    Q_PROPERTY(mixxx::qml::QmlVisibleEffectsModel* visibleEffectsModel
                    MEMBER m_pVisibleEffectsModel CONSTANT)
    Q_PROPERTY(mixxx::qml::QmlChainPresetModel* quickChainPresetModel
                    MEMBER m_pQuickChainPresetModel CONSTANT)
    Q_PROPERTY(mixxx::qml::QmlChainPresetModel* standardChainPresetModel
                    MEMBER m_pStandardChainPresetModel CONSTANT)
    /// The equalizers of the decks cut a band completely, or only down to
    /// -26 dB [AI-GENERATED]
    Q_PROPERTY(bool eqIsolator READ eqIsolator WRITE setEqIsolator NOTIFY eqIsolatorChanged)
    QML_NAMED_ELEMENT(EffectsManager)
    QML_SINGLETON

  public:
    explicit QmlEffectsManagerProxy(
            std::shared_ptr<EffectsManager> pEffectsManager,
            QObject* parent = nullptr);

    Q_INVOKABLE mixxx::qml::QmlEffectSlotProxy* getEffectSlot(
            int unitNumber, int effectNumber) const;
    Q_INVOKABLE mixxx::qml::QmlEffectUnitProxy* getEffectUnit(int unitNumber) const;

    bool eqIsolator() const;
    void setEqIsolator(bool isolator);

    static QmlEffectsManagerProxy* create(QQmlEngine* pQmlEngine, QJSEngine* pJsEngine);
    static void registerEffectsManager(std::shared_ptr<EffectsManager> pEffectsManager) {
        s_pEffectManager = std::move(pEffectsManager);
    }

  signals:
    void eqIsolatorChanged();

  private:
    static inline std::shared_ptr<EffectsManager> s_pEffectManager;

    const std::shared_ptr<EffectsManager> m_pEffectsManager;
    QmlVisibleEffectsModel* m_pVisibleEffectsModel;
    QmlChainPresetModel* m_pQuickChainPresetModel;
    QmlChainPresetModel* m_pStandardChainPresetModel;
    QList<QmlEffectUnitProxy*> m_effectUnitProxies;
};

} // namespace qml
} // namespace mixxx
