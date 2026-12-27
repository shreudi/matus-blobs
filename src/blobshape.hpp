#pragma once

#include <qmatrix4x4.h>
#include <qpointer.h>
#include <qqmlengine.h>
#include <qquickitem.h>
#include <qvector.h>

#include "blobmaterial.hpp"

namespace matus::blobs {

class BlobGroup;

class BlobShape : public QQuickItem {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(matus::blobs::BlobGroup* group READ group WRITE setGroup NOTIFY groupChanged)
    Q_PROPERTY(qreal radius READ radius WRITE setRadius NOTIFY radiusChanged)
    Q_PROPERTY(QMatrix4x4 deformMatrix READ deformMatrix NOTIFY deformMatrixChanged)
    Q_PROPERTY(QMatrix4x4 rawDeformMatrix READ rawDeformMatrix NOTIFY rawDeformMatrixChanged)

    friend class BlobGroup;

public:
    explicit BlobShape(QQuickItem* parent = nullptr);
    ~BlobShape() override = default;

    [[nodiscard]] BlobGroup* group() const;
    void setGroup(BlobGroup* g);

    [[nodiscard]] qreal radius() const;
    void setRadius(qreal r);

    [[nodiscard]] QMatrix4x4 deformMatrix() const;
    [[nodiscard]] QMatrix4x4 rawDeformMatrix() const;

signals:
    void groupChanged();
    void radiusChanged();
    void deformMatrixChanged();
    void rawDeformMatrixChanged();

protected:
    void componentComplete() override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;
    void updatePolish() override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;

    [[nodiscard]] virtual bool isInvertedRect() const;
    [[nodiscard]] virtual bool isExcluded(const BlobShape* other) const;
    [[nodiscard]] virtual bool isCornerExcluded(const BlobShape* other) const;
    [[nodiscard]] virtual float effectiveSmoothing(float groupSmoothing) const;
    [[nodiscard]] virtual bool castsShadow() const;
    [[nodiscard]] virtual bool isInvertedExcluded() const;
    [[nodiscard]] virtual float outwardDentPadding() const;

    virtual void cornerRadii(float out[4]) const;
    virtual void writeRectExtras(BlobRectData& r) const;
    virtual void updatePhysics();

    virtual void registerWithGroup();
    virtual void unregisterFromGroup();
    void updateCenteredDeformMatrix();

    [[nodiscard]] QPointF mapToGroup(const QPointF& localPt) const;
    [[nodiscard]] QRectF localPaddedRect(float pad) const;
    [[nodiscard]] QRectF paddedSceneRect(const QPointF& scenePos, float pad) const;
    void writeRectData(BlobRectData& r, const QPointF& scenePos, float pad) const;
    void updatePaddedBounds(float pad);
    void collectNearbyRects(float groupSmooth, QVector<BlobShape*>& rectShapes);
    void computeExcludeMasks(const QVector<BlobShape*>& rectShapes);
    [[nodiscard]] bool isNearInvertedBorder(float cx, float cy, float hw, float hh, float margin) const;
    void cacheInvertedRect(float margin);
    void accumulateNeighbourFill(qsizetype index, const QVector<BlobShape*>& rectShapes, const float cornerX[4],
        const float cornerY[4], float smoothFactor, float factors[4]) const;
    void accumulateInvertedFill(
        const float cornerX[4], const float cornerY[4], float smoothFactor, float factors[4]) const;
    void applyCornerFill(float smoothFactor, const QVector<BlobShape*>& rectShapes);
    void populateMaterial(BlobMaterial* material) const;

    QPointer<BlobGroup> m_group;
    qreal m_radius = 0.0;
    QMatrix4x4 m_deformMatrix;
    QMatrix4x4 m_centeredDeformMatrix;

    // Cached data from updatePolish
    float m_cachedPaddedX = 0.0f;
    float m_cachedPaddedY = 0.0f;
    float m_cachedPaddedW = 0.0f;
    float m_cachedPaddedH = 0.0f;
    QRectF m_localPaddedRect;
    QVector<BlobRectData> m_cachedRects;
    int m_cachedMyIndex = -2;
    float m_pendingDx = 0.0f;
    float m_pendingDy = 0.0f;
    bool m_cachedHasInverted = false;
    float m_cachedInvertedRadius = 0.0f;
    float m_cachedInvertedOuterRadius = 0.0f;
    float m_cachedInvertedOuter[4] = {};
    float m_cachedInvertedInner[4] = {};
    int m_cachedDentCount = 0;
    BlobDentData m_cachedInvertedDents[k_maxInvertedDents] = {};
    float m_cachedMaxSmoothFactor = 0.0f;
};

} // namespace matus::blobs
