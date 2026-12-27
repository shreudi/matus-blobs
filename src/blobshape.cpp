#include "blobshape.hpp"

#include <qdebug.h>
#include <qquickwindow.h>
#include <qsggeometry.h>
#include <qsgnode.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "blobgroup.hpp"
#include "blobinvertedrect.hpp"

namespace matus::blobs {

namespace {

float deformPadding(const QMatrix4x4& dm, float hw, float hh) {
    const float dm00 = dm(0, 0);
    const float dm01 = dm(0, 1);
    const float dm10 = dm(1, 0);
    const float dm11 = dm(1, 1);
    const float boundX = std::abs(dm00) * hw + std::abs(dm01) * hh;
    const float boundY = std::abs(dm10) * hw + std::abs(dm11) * hh;
    const float extraX = std::max(boundX - hw, 0.0f) + std::abs(dm(0, 3));
    const float extraY = std::max(boundY - hh, 0.0f) + std::abs(dm(1, 3));
    return std::max(extraX, extraY);
}

float cpuSdBox(float px, float py, float cx, float cy, float hw, float hh) {
    const float dx = std::abs(px - cx) - hw;
    const float dy = std::abs(py - cy) - hh;
    const float mdx = std::max(dx, 0.0f);
    const float mdy = std::max(dy, 0.0f);
    return std::sqrt(mdx * mdx + mdy * mdy) + std::min(std::max(dx, dy), 0.0f);
}

float cpuSmoothstep(float edge0, float edge1, float x) {
    if (edge1 <= edge0)
        return x < edge0 ? 0.0f : 1.0f;
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float cornerFillFactor(float sd, float smoothFactor) {
    if (smoothFactor <= 0.0f)
        return 1.0f;
    const float outside = cpuSmoothstep(0.0f, smoothFactor, sd);
    const float inside = cpuSmoothstep(0.0f, -smoothFactor, sd);
    return std::max(outside, inside);
}

// Corner order matches BlobRectData::radius: TR, BR, BL, TL
void rectCorners(const BlobRectData& r, float outX[4], float outY[4]) {
    outX[0] = r.cx + r.hw;
    outY[0] = r.cy - r.hh;
    outX[1] = r.cx + r.hw;
    outY[1] = r.cy + r.hh;
    outX[2] = r.cx - r.hw;
    outY[2] = r.cy + r.hh;
    outX[3] = r.cx - r.hw;
    outY[3] = r.cy - r.hh;
}

} // namespace

BlobShape::BlobShape(QQuickItem* parent)
    : QQuickItem(parent) {
    setFlag(ItemHasContents);
}

BlobGroup* BlobShape::group() const {
    return m_group.data();
}

void BlobShape::setGroup(BlobGroup* g) {
    if (m_group == g)
        return;
    if (m_group && isComponentComplete())
        unregisterFromGroup();
    m_group = g;
    if (m_group && isComponentComplete())
        registerWithGroup();
    emit groupChanged();
    if (m_group)
        m_group->markDirty();
    else
        update();
}

qreal BlobShape::radius() const {
    return m_radius;
}

void BlobShape::setRadius(qreal r) {
    if (qFuzzyCompare(m_radius, r))
        return;
    m_radius = r;
    emit radiusChanged();
    if (m_group)
        m_group->markDirty();
}

QMatrix4x4 BlobShape::deformMatrix() const {
    return m_centeredDeformMatrix;
}

QMatrix4x4 BlobShape::rawDeformMatrix() const {
    return m_deformMatrix;
}

void BlobShape::componentComplete() {
    QQuickItem::componentComplete();
    if (m_group)
        registerWithGroup();
}

void BlobShape::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    updateCenteredDeformMatrix();
    if (m_group) {
        m_pendingDx += static_cast<float>(newGeometry.x() - oldGeometry.x());
        m_pendingDy += static_cast<float>(newGeometry.y() - oldGeometry.y());
        const auto dw = std::abs(newGeometry.width() - oldGeometry.width());
        const auto dh = std::abs(newGeometry.height() - oldGeometry.height());
        if (std::abs(m_pendingDx) > 1e-3f || std::abs(m_pendingDy) > 1e-3f || dw > 1e-3 || dh > 1e-3) {
            m_pendingDx = 0.0f;
            m_pendingDy = 0.0f;
            m_group->markShapeDirty(this);
        }
    }
}

void BlobShape::itemChange(ItemChange change, const ItemChangeData& value) {
    QQuickItem::itemChange(change, value);
    if (change == ItemVisibleHasChanged && m_group)
        m_group->markDirty();
}

QPointF BlobShape::mapToGroup(const QPointF& localPt) const {
    if (m_group) {
        if (auto* root = m_group->effectiveCoordinateRoot())
            return mapToItem(root, localPt);
    }
    return mapToScene(localPt);
}

void BlobShape::updateCenteredDeformMatrix() {
    const auto cx = static_cast<float>(width()) * 0.5f;
    const auto cy = static_cast<float>(height()) * 0.5f;
    QMatrix4x4 result;
    result.translate(cx, cy);
    result *= m_deformMatrix;
    result.translate(-cx, -cy);
    if (m_centeredDeformMatrix != result) {
        m_centeredDeformMatrix = result;
        emit deformMatrixChanged();
    }
}

bool BlobShape::isInvertedRect() const {
    return false;
}

bool BlobShape::isExcluded(const BlobShape* other) const {
    Q_UNUSED(other);
    return false;
}

bool BlobShape::isCornerExcluded(const BlobShape* other) const {
    Q_UNUSED(other);
    return false;
}

float BlobShape::effectiveSmoothing(float groupSmoothing) const {
    return groupSmoothing;
}

bool BlobShape::castsShadow() const {
    return true;
}

bool BlobShape::isInvertedExcluded() const {
    return false;
}

float BlobShape::outwardDentPadding() const {
    return 0.0f;
}

void BlobShape::cornerRadii(float out[4]) const {
    const auto maxR = static_cast<float>(std::min(width(), height())) * 0.5f;
    const auto r = std::min(static_cast<float>(m_radius), maxR);
    out[0] = r;
    out[1] = r;
    out[2] = r;
    out[3] = r;
}

void BlobShape::writeRectExtras(BlobRectData& r) const {
    Q_UNUSED(r);
}

void BlobShape::updatePhysics() {}

void BlobShape::registerWithGroup() {
    if (m_group)
        m_group->addShape(this);
}

void BlobShape::unregisterFromGroup() {
    if (m_group)
        m_group->removeShape(this);
}

void BlobShape::updatePolish() {
    if (!m_group)
        return;

    // Ensure all shapes have up-to-date physics once per frame.
    m_group->ensurePhysicsUpdated();

    const float groupSmooth = m_group->effectiveSmoothing();
    const float maxSmooth = m_group->maxSmoothing();
    const float mySmooth = isInvertedRect() ? maxSmooth : std::max(groupSmooth, effectiveSmoothing(groupSmooth));
    const float shPad = m_group->shadowPad();
    const float pad = m_group->boundsPadFor(mySmooth);

    m_cachedMaxSmoothFactor = maxSmooth;
    updatePaddedBounds(pad);

    QVector<BlobShape*> rectShapes;
    collectNearbyRects(groupSmooth, rectShapes);
    computeExcludeMasks(rectShapes);
    cacheInvertedRect(std::max(maxSmooth * 2.0f, m_group->boundsPadFor(maxSmooth)) + shPad);
    applyCornerFill(groupSmooth, rectShapes);
}

QRectF BlobShape::localPaddedRect(float pad) const {
    if (isInvertedRect())
        return { 0, 0, width(), height() };

    const auto hw = static_cast<float>(width()) * 0.5f;
    const auto hh = static_cast<float>(height()) * 0.5f;
    const auto totalPad = static_cast<double>(pad + deformPadding(m_deformMatrix, hw, hh) + outwardDentPadding());

    return { -totalPad, -totalPad, width() + 2.0 * totalPad, height() + 2.0 * totalPad };
}

QRectF BlobShape::paddedSceneRect(const QPointF& scenePos, float pad) const {
    return localPaddedRect(pad).translated(scenePos);
}

void BlobShape::updatePaddedBounds(float pad) {
    m_localPaddedRect = localPaddedRect(pad);

    const QRectF padded = m_localPaddedRect.translated(mapToGroup(QPointF(0, 0)));
    m_cachedPaddedX = static_cast<float>(padded.x());
    m_cachedPaddedY = static_cast<float>(padded.y());
    m_cachedPaddedW = static_cast<float>(padded.width());
    m_cachedPaddedH = static_cast<float>(padded.height());
}

void BlobShape::writeRectData(BlobRectData& r, const QPointF& scenePos, float pad) const {
    const QMatrix4x4& dm = m_deformMatrix;
    const float m00 = dm(0, 0);
    const float m10 = dm(1, 0);
    const float m01 = dm(0, 1);
    const float m11 = dm(1, 1);

    r.cx = static_cast<float>(scenePos.x() + width() / 2.0);
    r.cy = static_cast<float>(scenePos.y() + height() / 2.0);
    r.hw = static_cast<float>(width() / 2.0);
    r.hh = static_cast<float>(height() / 2.0);
    cornerRadii(r.radius);
    r.offsetX = dm(0, 3);
    r.offsetY = dm(1, 3);

    const float det = m00 * m11 - m01 * m10;
    const float invDet = std::abs(det) > 1e-6f ? 1.0f / det : 1.0f;
    r.invDeform[0] = m11 * invDet;
    r.invDeform[1] = -m10 * invDet;
    r.invDeform[2] = -m01 * invDet;
    r.invDeform[3] = m00 * invDet;

    const float halfTr = 0.5f * (m00 + m11);
    const float halfDiff = 0.5f * (m00 - m11);
    r.minEig = halfTr - std::sqrt(halfDiff * halfDiff + m01 * m01);

    r.screenHalfX = std::abs(m00) * r.hw + std::abs(m01) * r.hh;
    r.screenHalfY = std::abs(m10) * r.hw + std::abs(m11) * r.hh;
    r.castShadow = castsShadow();
    r.excludeInverted = isInvertedExcluded();
    r.smoothing = -1.0f;
    writeRectExtras(r);

    const QRectF quad = paddedSceneRect(scenePos, pad);
    r.quadCx = static_cast<float>(quad.center().x());
    r.quadCy = static_cast<float>(quad.center().y());
    r.quadHw = static_cast<float>(quad.width() * 0.5);
    r.quadHh = static_cast<float>(quad.height() * 0.5);
}

void BlobShape::collectNearbyRects(float groupSmooth, QVector<BlobShape*>& rectShapes) {
    m_cachedRects.clear();
    m_cachedMyIndex = -2;

    const QRectF myPadded(static_cast<double>(m_cachedPaddedX), static_cast<double>(m_cachedPaddedY),
        static_cast<double>(m_cachedPaddedW), static_cast<double>(m_cachedPaddedH));
    const bool inverted = isInvertedRect();

    rectShapes.reserve(k_maxRects);
    m_cachedRects.reserve(k_maxRects);

    for (BlobShape* other : m_group->shapes()) {
        if (other->isInvertedRect() || !other->isVisible())
            continue;

        if (other->width() <= 0 || other->height() <= 0)
            continue;

        const QPointF otherPos = other->mapToGroup(QPointF(0, 0));
        const float otherPad = m_group->boundsPadFor(std::max(groupSmooth, other->effectiveSmoothing(groupSmooth)));

        if (!inverted && !myPadded.intersects(other->paddedSceneRect(otherPos, otherPad)))
            continue;

        if (m_cachedRects.size() >= k_maxRects) {
            static bool s_warnedMaxRects = false;
            if (!s_warnedMaxRects) {
                s_warnedMaxRects = true;
                qWarning() << "MatusBlobs: more than" << k_maxRects
                           << "active BlobRects overlap in one BlobGroup; extra shapes are truncated.";
            }
            break;
        }

        if (other == this)
            m_cachedMyIndex = static_cast<int>(m_cachedRects.size());

        BlobRectData r;
        other->writeRectData(r, otherPos, otherPad);
        m_cachedRects.append(r);
        rectShapes.append(other);
    }

    if (inverted) {
        m_cachedMyIndex = -1;
    } else if (m_cachedMyIndex == -2 && isVisible() && width() > 0 && height() > 0 && !m_cachedRects.isEmpty()) {
        // Ensure the owning shape is always present even when more than k_maxRects exist.
        const QPointF myPos = mapToGroup(QPointF(0, 0));
        const float myPad = m_group->boundsPadFor(std::max(groupSmooth, effectiveSmoothing(groupSmooth)));
        BlobRectData selfData;
        writeRectData(selfData, myPos, myPad);
        const auto slot = m_cachedRects.size() - 1;
        m_cachedRects[slot] = selfData;
        rectShapes[slot] = this;
        m_cachedMyIndex = static_cast<int>(slot);
    }
}

void BlobShape::computeExcludeMasks(const QVector<BlobShape*>& rectShapes) {
    const auto cachedCount = m_cachedRects.size();
    for (qsizetype i = 0; i < cachedCount; ++i) {
        quint32 mask = 0;
        const BlobShape* si = rectShapes[i];
        for (qsizetype j = 0; j < cachedCount; ++j) {
            if (j == i)
                continue;
            const BlobShape* sj = rectShapes[j];
            if (si->isExcluded(sj) || sj->isExcluded(si))
                mask |= (1u << static_cast<quint32>(j));
        }
        m_cachedRects[i].excludeMask = mask;
    }
}

bool BlobShape::isNearInvertedBorder(float cx, float cy, float hw, float hh, float margin) const {
    const float myCX = m_cachedPaddedX + m_cachedPaddedW * 0.5f;
    const float myCY = m_cachedPaddedY + m_cachedPaddedH * 0.5f;
    const float myHW = m_cachedPaddedW * 0.5f;
    const float myHH = m_cachedPaddedH * 0.5f;

    return (myCX - myHW < cx - hw + margin) || (myCX + myHW > cx + hw - margin)
        || (myCY - myHH < cy - hh + margin) || (myCY + myHH > cy + hh - margin);
}

void BlobShape::cacheInvertedRect(float margin) {
    m_cachedHasInverted = false;
    m_cachedInvertedRadius = 0.0f;
    m_cachedInvertedOuterRadius = 0.0f;
    m_cachedDentCount = 0;
    std::memset(m_cachedInvertedOuter, 0, sizeof(m_cachedInvertedOuter));
    std::memset(m_cachedInvertedInner, 0, sizeof(m_cachedInvertedInner));
    std::fill(std::begin(m_cachedInvertedDents), std::end(m_cachedInvertedDents), BlobDentData{});

    const auto* inv = m_group->invertedRect();
    if (!inv || !inv->isVisible() || inv->width() <= 0 || inv->height() <= 0)
        return;

    const QPointF invPos = inv->mapToGroup(QPointF(0, 0));
    const auto outerLeft = static_cast<float>(invPos.x());
    const auto outerTop = static_cast<float>(invPos.y());
    const auto outerRight = static_cast<float>(invPos.x() + inv->width());
    const auto outerBot = static_cast<float>(invPos.y() + inv->height());
    const float outerCX = (outerLeft + outerRight) * 0.5f;
    const float outerCY = (outerTop + outerBot) * 0.5f;
    const float outerHW = (outerRight - outerLeft) * 0.5f;
    const float outerHH = (outerBot - outerTop) * 0.5f;

    const auto bL = static_cast<float>(inv->borderLeft());
    const auto bR = static_cast<float>(inv->borderRight());
    const auto bT = static_cast<float>(inv->borderTop());
    const auto bB = static_cast<float>(inv->borderBottom());

    // Offset <= 0 borders 2px outside so edge-docked shapes fuse seamlessly for fill/fillets;
    // the fragment shader expands those offscreen edges past shadowMargin so they cast no shadow.
    const float innerLeft = (bL <= 0.0f) ? (outerLeft - 2.0f) : (outerLeft + bL);
    const float innerRight = (bR <= 0.0f) ? (outerRight + 2.0f) : (outerRight - bR);
    const float innerTop = (bT <= 0.0f) ? (outerTop - 2.0f) : (outerTop + bT);
    const float innerBot = (bB <= 0.0f) ? (outerBot + 2.0f) : (outerBot - bB);

    const float innerCX = (innerLeft + innerRight) * 0.5f;
    const float innerCY = (innerTop + innerBot) * 0.5f;
    const float innerHW = std::max(0.0f, (innerRight - innerLeft) * 0.5f);
    const float innerHH = std::max(0.0f, (innerBot - innerTop) * 0.5f);

    const float dentAbsMargin = inv->totalDentAbsDepth();
    const float invCornerMargin = std::max(0.0f, static_cast<float>(inv->radius()));
    const float baseInset = m_group->maxSmoothing() + m_group->shadowPad() + inv->maxDentInwardBulge() + 4.0f;
    const float effectiveMargin = std::max(margin + dentAbsMargin, baseInset + 2.0f) + invCornerMargin;
    if (!isInvertedRect()
        && !isNearInvertedBorder(innerCX, innerCY, innerHW, innerHH, effectiveMargin))
        return;

    m_cachedHasInverted = true;
    m_cachedInvertedRadius = static_cast<float>(inv->radius());
    m_cachedInvertedOuterRadius = std::max(0.0f, static_cast<float>(inv->outerRadius()));

    m_cachedInvertedOuter[0] = outerCX;
    m_cachedInvertedOuter[1] = outerCY;
    m_cachedInvertedOuter[2] = outerHW;
    m_cachedInvertedOuter[3] = outerHH;

    m_cachedInvertedInner[0] = innerCX;
    m_cachedInvertedInner[1] = innerCY;
    m_cachedInvertedInner[2] = innerHW;
    m_cachedInvertedInner[3] = innerHH;

    m_cachedDentCount = inv->writeSceneDents(m_cachedInvertedDents);
}

void BlobShape::accumulateNeighbourFill(qsizetype index, const QVector<BlobShape*>& rectShapes,
    const float cornerX[4], const float cornerY[4], float groupSmooth, float factors[4]) const {
    const auto rectCount = m_cachedRects.size();
    const quint32 excludeMask = m_cachedRects[index].excludeMask;
    const BlobShape* si = rectShapes[index];
    const float ki = si->effectiveSmoothing(groupSmooth);
    if (ki <= 0.0f)
        return;

    for (qsizetype j = 0; j < rectCount; ++j) {
        if (j == index)
            continue;
        if (excludeMask & (1u << static_cast<quint32>(j)))
            continue;

        const BlobShape* sj = rectShapes[j];
        if (si->isCornerExcluded(sj) || sj->isCornerExcluded(si))
            continue;

        const float pairK = std::min(ki, sj->effectiveSmoothing(groupSmooth));
        if (pairK <= 0.0f)
            continue;

        const auto& rj = m_cachedRects[j];
        for (int k = 0; k < 4; ++k) {
            const float sd = cpuSdBox(cornerX[k], cornerY[k], rj.cx, rj.cy, rj.hw, rj.hh);
            factors[k] = std::min(factors[k], cornerFillFactor(sd, pairK));
        }
    }
}

void BlobShape::accumulateInvertedFill(
    const float cornerX[4], const float cornerY[4], float smoothFactor, float factors[4]) const {
    if (smoothFactor <= 0.0f)
        return;
    const float icx = m_cachedInvertedInner[0];
    const float icy = m_cachedInvertedInner[1];
    const float ihw = m_cachedInvertedInner[2];
    const float ihh = m_cachedInvertedInner[3];

    for (int k = 0; k < 4; ++k) {
        const float sd = cpuSdBox(cornerX[k], cornerY[k], icx, icy, ihw, ihh);
        factors[k] = std::min(factors[k], cpuSmoothstep(0.0f, smoothFactor, -sd));
    }
}

void BlobShape::applyCornerFill(float groupSmooth, const QVector<BlobShape*>& rectShapes) {
    constexpr float k_minR = 2.0f;
    const bool cornerFill = m_group->cornerFill();
    const auto rectCount = m_cachedRects.size();

    for (qsizetype i = 0; i < rectCount; ++i) {
        float cornerX[4];
        float cornerY[4];
        rectCorners(m_cachedRects[i], cornerX, cornerY);

        const float ki = rectShapes[i]->effectiveSmoothing(groupSmooth);
        float factors[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
        if (cornerFill && ki > 0.0f) {
            accumulateNeighbourFill(i, rectShapes, cornerX, cornerY, groupSmooth, factors);
            if (m_cachedHasInverted && !rectShapes[i]->isInvertedExcluded())
                accumulateInvertedFill(cornerX, cornerY, ki, factors);
        }

        auto& ri = m_cachedRects[i];
        for (int k = 0; k < 4; ++k)
            ri.radius[k] = cornerFill ? std::max(ri.radius[k] * factors[k], std::min(ri.radius[k], k_minR)) : ri.radius[k];
    }
}

void BlobShape::populateMaterial(BlobMaterial* material) const {
    material->m_paddedX = m_cachedPaddedX;
    material->m_paddedY = m_cachedPaddedY;
    material->m_paddedW = m_cachedPaddedW;
    material->m_paddedH = m_cachedPaddedH;
    material->m_smoothFactor = m_group->effectiveSmoothing();
    material->m_maxSmoothFactor = m_cachedMaxSmoothFactor;
    material->m_myIndex = m_cachedMyIndex;
    material->m_color = m_group->color();
    material->m_hasInverted = m_cachedHasInverted ? 1 : 0;
    material->m_invertedRadius = m_cachedInvertedRadius;
    material->m_invertedOuterRadius = m_cachedInvertedOuterRadius;
    material->m_dentCount = m_cachedDentCount;
    const float dpr = window() ? static_cast<float>(window()->effectiveDevicePixelRatio()) : 1.0f;
    material->m_devicePixelRatio = (dpr > 0.0f) ? dpr : 1.0f;
    for (int i = 0; i < k_maxInvertedDents; ++i)
        material->m_invertedDents[i] = m_cachedInvertedDents[i];
    std::memcpy(material->m_invertedOuter, m_cachedInvertedOuter, sizeof(m_cachedInvertedOuter));
    std::memcpy(material->m_invertedInner, m_cachedInvertedInner, sizeof(m_cachedInvertedInner));

    material->m_shadowEnabled = m_group->shadowEnabled() ? 1 : 0;
    material->m_shadowRadius = std::max(0.0f, static_cast<float>(m_group->shadowRadius()));
    material->m_shadowColor = m_group->shadowColor();
    material->m_shadowOpacity = std::clamp(static_cast<float>(m_group->shadowOpacity()), 0.0f, 1.0f);

    const int count = static_cast<int>(m_cachedRects.size());
    material->m_rectCount = count;
    for (int i = 0; i < count; ++i)
        material->m_rects[i] = m_cachedRects[i];
}

QSGNode* BlobShape::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) {
    Q_UNUSED(data);

    if (!m_group) {
        delete oldNode;
        return nullptr;
    }

    auto* node = static_cast<QSGGeometryNode*>(oldNode);
    if (!node || node->geometry()->vertexCount() != 4) {
        delete oldNode;
        node = new QSGGeometryNode;

        auto* geometry = new QSGGeometry(QSGGeometry::defaultAttributes_TexturedPoint2D(), 4);
        geometry->setDrawingMode(QSGGeometry::DrawTriangleStrip);
        node->setGeometry(geometry);
        node->setFlag(QSGNode::OwnsGeometry);

        auto* material = new BlobMaterial;
        material->setFlag(QSGMaterial::Blending);
        node->setMaterial(material);
        node->setFlag(QSGNode::OwnsMaterial);
    }

    auto* geometry = node->geometry();
    auto* v = geometry->vertexDataAsTexturedPoint2D();

    const auto x0 = static_cast<float>(m_localPaddedRect.x());
    const auto y0 = static_cast<float>(m_localPaddedRect.y());
    const float x1 = x0 + static_cast<float>(m_localPaddedRect.width());
    const float y1 = y0 + static_cast<float>(m_localPaddedRect.height());

    v[0].set(x0, y0, 0.0f, 0.0f);
    v[1].set(x1, y0, 1.0f, 0.0f);
    v[2].set(x0, y1, 0.0f, 1.0f);
    v[3].set(x1, y1, 1.0f, 1.0f);

    node->markDirty(QSGNode::DirtyGeometry);

    populateMaterial(static_cast<BlobMaterial*>(node->material()));
    node->markDirty(QSGNode::DirtyMaterial);

    return node;
}

} // namespace matus::blobs
