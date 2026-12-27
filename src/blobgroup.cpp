#include "blobgroup.hpp"

#include <qdebug.h>

#include <algorithm>

#include "blobinvertedrect.hpp"
#include "blobshape.hpp"

namespace matus::blobs {

namespace {
constexpr float k_aaMargin = 4.0f;
} // namespace

BlobGroup::BlobGroup(QObject* parent)
    : QObject(parent) {}

BlobGroup::~BlobGroup() {
    const auto shapesCopy = m_shapes;
    m_shapes.clear();
    for (auto* shape : shapesCopy) {
        if (!shape)
            continue;
        shape->m_group = nullptr;
        emit shape->groupChanged();
        shape->update();
    }
    if (auto* inv = m_invertedRect) {
        m_invertedRect = nullptr;
        static_cast<BlobShape*>(inv)->m_group = nullptr;
        emit inv->groupChanged();
        inv->update();
    }
}

qreal BlobGroup::smoothing() const {
    return m_smoothing;
}

void BlobGroup::setSmoothing(qreal s) {
    if (qFuzzyCompare(m_smoothing, s))
        return;
    m_smoothing = s;
    emit smoothingChanged();
    markDirty();
}

QColor BlobGroup::color() const {
    return m_color;
}

void BlobGroup::setColor(const QColor& c) {
    if (m_color == c)
        return;
    m_color = c;
    emit colorChanged();
    markDirty();
}

bool BlobGroup::cornerFill() const {
    return m_cornerFill;
}

void BlobGroup::setCornerFill(bool e) {
    if (m_cornerFill == e)
        return;
    m_cornerFill = e;
    emit cornerFillChanged();
    markDirty();
}

bool BlobGroup::shadowEnabled() const {
    return m_shadowEnabled;
}

void BlobGroup::setShadowEnabled(bool e) {
    if (m_shadowEnabled == e)
        return;
    m_shadowEnabled = e;
    emit shadowEnabledChanged();
    markDirty();
}

qreal BlobGroup::shadowRadius() const {
    return m_shadowRadius;
}

void BlobGroup::setShadowRadius(qreal r) {
    if (qFuzzyCompare(m_shadowRadius, r))
        return;
    m_shadowRadius = r;
    emit shadowRadiusChanged();
    markDirty();
}

QColor BlobGroup::shadowColor() const {
    return m_shadowColor;
}

void BlobGroup::setShadowColor(const QColor& c) {
    if (m_shadowColor == c)
        return;
    m_shadowColor = c;
    emit shadowColorChanged();
    markDirty();
}

qreal BlobGroup::shadowOpacity() const {
    return m_shadowOpacity;
}

void BlobGroup::setShadowOpacity(qreal o) {
    if (qFuzzyCompare(m_shadowOpacity, o))
        return;
    m_shadowOpacity = o;
    emit shadowOpacityChanged();
    markDirty();
}

QQuickItem* BlobGroup::coordinateRoot() const {
    return m_coordinateRoot.data();
}

void BlobGroup::setCoordinateRoot(QQuickItem* root) {
    if (m_coordinateRoot == root)
        return;
    m_coordinateRoot = root;
    emit coordinateRootChanged();
    markDirty();
}

QQuickItem* BlobGroup::effectiveCoordinateRoot() const {
    if (m_coordinateRoot)
        return m_coordinateRoot.data();
    return qobject_cast<QQuickItem*>(parent());
}

float BlobGroup::effectiveSmoothing() const {
    return std::max(0.0f, static_cast<float>(m_smoothing));
}

float BlobGroup::maxSmoothing() const {
    const float groupK = effectiveSmoothing();
    float result = groupK;
    for (const auto* shape : std::as_const(m_shapes))
        result = std::max(result, shape->effectiveSmoothing(groupK));
    return result;
}

float BlobGroup::shadowPad() const {
    if (!m_shadowEnabled || m_shadowRadius <= 0.0 || m_shadowOpacity <= 0.0 || m_shadowColor.alphaF() <= 0.0)
        return 0.0f;
    return static_cast<float>(m_shadowRadius);
}

float BlobGroup::boundsPadFor(float smooth) const {
    return std::max(0.0f, smooth) + shadowPad() + k_aaMargin;
}

float BlobGroup::boundsPad() const {
    return boundsPadFor(effectiveSmoothing());
}

void BlobGroup::addShape(BlobShape* shape) {
    if (!shape || m_shapes.contains(shape))
        return;
    m_shapes.append(shape);
    markDirty();
}

void BlobGroup::removeShape(BlobShape* shape) {
    if (m_shapes.removeOne(shape))
        markDirty();
}

void BlobGroup::setInvertedRect(BlobInvertedRect* rect) {
    if (m_invertedRect == rect)
        return;
    if (m_invertedRect && rect) {
        qWarning() << "MatusBlobs: BlobGroup supports only one BlobInvertedRect at a time; detaching previous frame.";
        auto* old = m_invertedRect;
        m_invertedRect = nullptr;
        static_cast<BlobShape*>(old)->m_group = nullptr;
        emit old->groupChanged();
        old->update();
    }
    m_invertedRect = rect;
    markDirty();
}

void BlobGroup::clearInvertedRect(BlobInvertedRect* rect) {
    if (m_invertedRect != rect)
        return;
    m_invertedRect = nullptr;
    markDirty();
}

const QList<BlobShape*>& BlobGroup::shapes() const {
    return m_shapes;
}

BlobInvertedRect* BlobGroup::invertedRect() const {
    return m_invertedRect;
}

void BlobGroup::markDirty() {
    m_physicsUpdated = false;
    for (auto* shape : std::as_const(m_shapes)) {
        shape->polish();
        shape->update();
    }
    if (m_invertedRect) {
        static_cast<BlobShape*>(m_invertedRect)->polish();
        static_cast<BlobShape*>(m_invertedRect)->update();
    }
}

void BlobGroup::markShapeDirty(BlobShape* source) {
    m_physicsUpdated = false;

    source->polish();
    source->update();

    const float groupSmooth = effectiveSmoothing();
    const float srcSmooth = std::max(groupSmooth, source->effectiveSmoothing(groupSmooth));
    const float srcPad = boundsPadFor(srcSmooth);
    QRectF srcBase = source->paddedSceneRect(source->mapToGroup(QPointF(0, 0)), srcPad);
    if (source->m_cachedPaddedW > 0.0f && source->m_cachedPaddedH > 0.0f) {
        const QRectF oldSrc(static_cast<double>(source->m_cachedPaddedX),
            static_cast<double>(source->m_cachedPaddedY),
            static_cast<double>(source->m_cachedPaddedW),
            static_cast<double>(source->m_cachedPaddedH));
        srcBase = srcBase.united(oldSrc);
    }

    const float pad = maxSmoothing() * 2.0f + shadowPad();
    const QRectF srcRect = srcBase.adjusted(-pad, -pad, pad, pad);

    for (auto* shape : std::as_const(m_shapes)) {
        if (shape == source)
            continue;
        const float otherSmooth = std::max(groupSmooth, shape->effectiveSmoothing(groupSmooth));
        QRectF otherRect = shape->paddedSceneRect(shape->mapToGroup(QPointF(0, 0)), boundsPadFor(otherSmooth));
        if (shape->m_cachedPaddedW > 0.0f && shape->m_cachedPaddedH > 0.0f) {
            const QRectF oldOther(static_cast<double>(shape->m_cachedPaddedX),
                static_cast<double>(shape->m_cachedPaddedY),
                static_cast<double>(shape->m_cachedPaddedW),
                static_cast<double>(shape->m_cachedPaddedH));
            otherRect = otherRect.united(oldOther);
        }
        if (srcRect.intersects(otherRect)) {
            shape->polish();
            shape->update();
        }
    }

    if (m_invertedRect && static_cast<BlobShape*>(m_invertedRect) != source) {
        static_cast<BlobShape*>(m_invertedRect)->polish();
        static_cast<BlobShape*>(m_invertedRect)->update();
    }
}

void BlobGroup::ensurePhysicsUpdated() {
    if (m_physicsUpdated)
        return;
    m_physicsUpdated = true;
    for (auto* shape : std::as_const(m_shapes))
        shape->updatePhysics();
}

} // namespace matus::blobs
