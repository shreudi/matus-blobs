#pragma once

#include <qelapsedtimer.h>
#include <qpoint.h>
#include <qpointer.h>
#include <qqmlengine.h>
#include <qqmllist.h>
#include <qsize.h>

#include "blobshape.hpp"

namespace matus::blobs {

class BlobRect : public BlobShape {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(qreal stiffness READ stiffness WRITE setStiffness NOTIFY stiffnessChanged)
    Q_PROPERTY(qreal damping READ damping WRITE setDamping NOTIFY dampingChanged)
    Q_PROPERTY(qreal deformScale READ deformScale WRITE setDeformScale NOTIFY deformScaleChanged)
    Q_PROPERTY(bool castShadow READ castShadow WRITE setCastShadow NOTIFY castShadowChanged)
    Q_PROPERTY(qreal smoothing READ smoothing WRITE setSmoothing NOTIFY smoothingChanged)
    Q_PROPERTY(bool excludeInverted READ excludeInverted WRITE setExcludeInverted NOTIFY excludeInvertedChanged)
    Q_PROPERTY(QPointF dentCenter READ dentCenter WRITE setDentCenter NOTIFY dentCenterChanged)
    Q_PROPERTY(QSizeF dentRadii READ dentRadii WRITE setDentRadii NOTIFY dentRadiiChanged)
    Q_PROPERTY(qreal dentDepth READ dentDepth WRITE setDentDepth NOTIFY dentDepthChanged)
    Q_PROPERTY(QQmlListProperty<matus::blobs::BlobRect> exclude READ exclude NOTIFY excludeChanged)
    Q_PROPERTY(QQmlListProperty<matus::blobs::BlobRect> excludeCorners READ excludeCorners NOTIFY
            excludeCornersChanged)
    Q_PROPERTY(qreal topLeftRadius READ topLeftRadius WRITE setTopLeftRadius NOTIFY topLeftRadiusChanged)
    Q_PROPERTY(qreal topRightRadius READ topRightRadius WRITE setTopRightRadius NOTIFY topRightRadiusChanged)
    Q_PROPERTY(qreal bottomLeftRadius READ bottomLeftRadius WRITE setBottomLeftRadius NOTIFY bottomLeftRadiusChanged)
    Q_PROPERTY(
        qreal bottomRightRadius READ bottomRightRadius WRITE setBottomRightRadius NOTIFY bottomRightRadiusChanged)

public:
    explicit BlobRect(QQuickItem* parent = nullptr);
    ~BlobRect() override;

    [[nodiscard]] qreal stiffness() const;
    void setStiffness(qreal s);

    [[nodiscard]] qreal damping() const;
    void setDamping(qreal damping);

    [[nodiscard]] qreal deformScale() const;
    void setDeformScale(qreal s);

    [[nodiscard]] bool castShadow() const;
    void setCastShadow(bool c);

    [[nodiscard]] qreal smoothing() const;
    void setSmoothing(qreal s);

    [[nodiscard]] bool excludeInverted() const;
    void setExcludeInverted(bool e);

    [[nodiscard]] QPointF dentCenter() const;
    void setDentCenter(const QPointF& c);

    [[nodiscard]] QSizeF dentRadii() const;
    void setDentRadii(const QSizeF& r);

    [[nodiscard]] qreal dentDepth() const;
    void setDentDepth(qreal d);

    QQmlListProperty<BlobRect> exclude();
    QQmlListProperty<BlobRect> excludeCorners();

    [[nodiscard]] qreal topLeftRadius() const;
    void setTopLeftRadius(qreal r);

    [[nodiscard]] qreal topRightRadius() const;
    void setTopRightRadius(qreal r);

    [[nodiscard]] qreal bottomLeftRadius() const;
    void setBottomLeftRadius(qreal r);

    [[nodiscard]] qreal bottomRightRadius() const;
    void setBottomRightRadius(qreal r);

signals:
    void stiffnessChanged();
    void dampingChanged();
    void deformScaleChanged();
    void castShadowChanged();
    void smoothingChanged();
    void excludeInvertedChanged();
    void dentCenterChanged();
    void dentRadiiChanged();
    void dentDepthChanged();
    void excludeChanged();
    void excludeCornersChanged();
    void topLeftRadiusChanged();
    void topRightRadiusChanged();
    void bottomLeftRadiusChanged();
    void bottomRightRadiusChanged();

protected:
    void updatePolish() override;
    void updatePhysics() override;

    [[nodiscard]] bool isExcluded(const BlobShape* other) const override;
    [[nodiscard]] bool isCornerExcluded(const BlobShape* other) const override;
    [[nodiscard]] float effectiveSmoothing(float groupSmoothing) const override;
    [[nodiscard]] bool castsShadow() const override;
    [[nodiscard]] bool isInvertedExcluded() const override;
    [[nodiscard]] float outwardDentPadding() const override;
    void cornerRadii(float out[4]) const override;
    void writeRectExtras(BlobRectData& r) const override;

private:
    void checkAtRest(float speed);
    void resetDeformToRest();

    // Physics state
    QPointF m_prevScenePos;
    QElapsedTimer m_elapsed;
    bool m_physicsActive = false;
    bool m_hasPrevPos = false;

    // Symmetric 2x2 deformation matrix components (rest state: identity)
    float m_dm00 = 1.0f;
    float m_dm01 = 0.0f;
    float m_dm11 = 1.0f;

    // Spring velocities for each component
    float m_dmVel00 = 0.0f;
    float m_dmVel01 = 0.0f;
    float m_dmVel11 = 0.0f;

    qreal m_stiffness = 200.0;
    qreal m_damping = 16.0;
    qreal m_deformScale = 0.0005;

    bool m_castShadow = true;
    qreal m_smoothing = -1.0;
    bool m_excludeInverted = false;
    QPointF m_dentCenter{ 0.0, 0.0 };
    QSizeF m_dentRadii{ 0.0, 0.0 };
    qreal m_dentDepth = 0.0;

    qreal m_topLeftRadius = -1.0;
    qreal m_topRightRadius = -1.0;
    qreal m_bottomLeftRadius = -1.0;
    qreal m_bottomRightRadius = -1.0;

    QList<QPointer<BlobRect>> m_exclude;
    QList<QPointer<BlobRect>> m_excludeCorners;

    static void excludeAppend(QQmlListProperty<BlobRect>* prop, BlobRect* rect);
    static qsizetype excludeCount(QQmlListProperty<BlobRect>* prop);
    static BlobRect* excludeAt(QQmlListProperty<BlobRect>* prop, qsizetype index);
    static void excludeClear(QQmlListProperty<BlobRect>* prop);
    static void excludeReplace(QQmlListProperty<BlobRect>* prop, qsizetype index, BlobRect* rect);
    static void excludeRemoveLast(QQmlListProperty<BlobRect>* prop);

    static void excludeCornersAppend(QQmlListProperty<BlobRect>* prop, BlobRect* rect);
    static qsizetype excludeCornersCount(QQmlListProperty<BlobRect>* prop);
    static BlobRect* excludeCornersAt(QQmlListProperty<BlobRect>* prop, qsizetype index);
    static void excludeCornersClear(QQmlListProperty<BlobRect>* prop);
    static void excludeCornersReplace(QQmlListProperty<BlobRect>* prop, qsizetype index, BlobRect* rect);
    static void excludeCornersRemoveLast(QQmlListProperty<BlobRect>* prop);
};

} // namespace matus::blobs
