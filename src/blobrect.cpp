#include "blobrect.hpp"

#include <algorithm>
#include <cmath>

#include "blobgroup.hpp"

namespace matus::blobs {

BlobRect::BlobRect(QQuickItem* parent)
    : BlobShape(parent) {}

BlobRect::~BlobRect() {
    if (m_group)
        m_group->removeShape(this);
}

void BlobRect::updatePolish() {
    BlobShape::updatePolish();

    // Strict static-frame idle gating: only schedule another polish/update pass
    // while spring deformation is still active and above rest thresholds.
    if (m_physicsActive) {
        QMetaObject::invokeMethod(
            this,
            [this] {
                if (m_physicsActive && m_group)
                    m_group->markDirty();
            },
            Qt::QueuedConnection);
    }
}

void BlobRect::updatePhysics() {
    if (m_deformScale <= 0.0) {
        if (m_physicsActive)
            resetDeformToRest();
        m_hasPrevPos = false;
        return;
    }

    const QPointF groupPos = mapToGroup(QPointF(width() / 2.0, height() / 2.0));

    if (!m_hasPrevPos) {
        m_prevScenePos = groupPos;
        m_elapsed.start();
        m_hasPrevPos = true;
        return;
    }

    const qint64 elapsedMs = m_elapsed.elapsed();
    if (elapsedMs < 1)
        return;

    const float dt = static_cast<float>(m_elapsed.restart()) / 1000.0f;
    if (dt > 0.1f) {
        m_prevScenePos = groupPos;
        if (m_physicsActive)
            resetDeformToRest();
        return;
    }

    const float velX = static_cast<float>(groupPos.x() - m_prevScenePos.x()) / dt;
    const float velY = static_cast<float>(groupPos.y() - m_prevScenePos.y()) / dt;
    m_prevScenePos = groupPos;

    const float speed = std::sqrt(velX * velX + velY * velY);

    if (!m_physicsActive) {
        if (speed < 5.0f)
            return;
        m_physicsActive = true;
    }

    // Target symmetric deformation matrix from velocity: R * diag(stretch, compress) * R^T
    const auto stretchFactor = static_cast<float>(m_deformScale);
    constexpr float k_maxStretch = 0.35f;

    float target00 = 1.0f;
    float target01 = 0.0f;
    float target11 = 1.0f;

    if (speed > 5.0f) {
        const float targetStretch = 1.0f + std::min(speed * stretchFactor, k_maxStretch);
        const float targetCompress = 1.0f / targetStretch;

        const float cosA = velX / speed;
        const float sinA = velY / speed;
        const float cos2 = cosA * cosA;
        const float sin2 = sinA * sinA;
        const float cs = cosA * sinA;

        target00 = targetStretch * cos2 + targetCompress * sin2;
        target01 = (targetStretch - targetCompress) * cs;
        target11 = targetStretch * sin2 + targetCompress * cos2;
    }

    // Implicitly damped spring per symmetric component so 1 / (1 + c * dt) stays in (0, 1).
    const float stiffness = std::max(0.0f, static_cast<float>(m_stiffness));
    const float damping = std::max(0.0f, static_cast<float>(m_damping));
    const float invDamp = 1.0f / (1.0f + damping * dt);

    m_dmVel00 = (m_dmVel00 - stiffness * (m_dm00 - target00) * dt) * invDamp;
    m_dm00 += m_dmVel00 * dt;

    m_dmVel01 = (m_dmVel01 - stiffness * (m_dm01 - target01) * dt) * invDamp;
    m_dm01 += m_dmVel01 * dt;

    m_dmVel11 = (m_dmVel11 - stiffness * (m_dm11 - target11) * dt) * invDamp;
    m_dm11 += m_dmVel11 * dt;

    const QMatrix4x4 next(m_dm00, m_dm01, 0, 0, m_dm01, m_dm11, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1);
    if (m_deformMatrix != next) {
        m_deformMatrix = next;
        emit rawDeformMatrixChanged();
        updateCenteredDeformMatrix();
    }

    checkAtRest(speed);
}

qreal BlobRect::stiffness() const {
    return m_stiffness;
}

void BlobRect::setStiffness(qreal s) {
    const qreal clamped = std::max<qreal>(0.0, s);
    if (!qFuzzyCompare(m_stiffness, clamped)) {
        m_stiffness = clamped;
        emit stiffnessChanged();
    }
}

qreal BlobRect::damping() const {
    return m_damping;
}

void BlobRect::setDamping(qreal damping) {
    const qreal clamped = std::max<qreal>(0.0, damping);
    if (!qFuzzyCompare(m_damping, clamped)) {
        m_damping = clamped;
        emit dampingChanged();
    }
}

qreal BlobRect::deformScale() const {
    return m_deformScale;
}

void BlobRect::setDeformScale(qreal s) {
    const qreal clamped = std::max<qreal>(0.0, s);
    if (!qFuzzyCompare(m_deformScale, clamped)) {
        m_deformScale = clamped;
        emit deformScaleChanged();
        if (m_deformScale <= 0.0 && m_physicsActive) {
            resetDeformToRest();
            if (m_group)
                m_group->markDirty();
        }
    }
}

bool BlobRect::castShadow() const {
    return m_castShadow;
}

void BlobRect::setCastShadow(bool c) {
    if (m_castShadow == c)
        return;
    m_castShadow = c;
    emit castShadowChanged();
    if (m_group)
        m_group->markDirty();
}

qreal BlobRect::smoothing() const {
    return m_smoothing;
}

void BlobRect::setSmoothing(qreal s) {
    if (qFuzzyCompare(m_smoothing, s))
        return;
    m_smoothing = s;
    emit smoothingChanged();
    if (m_group)
        m_group->markDirty();
}

bool BlobRect::excludeInverted() const {
    return m_excludeInverted;
}

void BlobRect::setExcludeInverted(bool e) {
    if (m_excludeInverted == e)
        return;
    m_excludeInverted = e;
    emit excludeInvertedChanged();
    if (m_group)
        m_group->markDirty();
}

QPointF BlobRect::dentCenter() const {
    return m_dentCenter;
}

void BlobRect::setDentCenter(const QPointF& c) {
    if (m_dentCenter == c)
        return;
    m_dentCenter = c;
    emit dentCenterChanged();
    if (m_group)
        m_group->markShapeDirty(this);
}

QSizeF BlobRect::dentRadii() const {
    return m_dentRadii;
}

void BlobRect::setDentRadii(const QSizeF& r) {
    if (m_dentRadii == r)
        return;
    m_dentRadii = r;
    emit dentRadiiChanged();
    if (m_group)
        m_group->markShapeDirty(this);
}

qreal BlobRect::dentDepth() const {
    return m_dentDepth;
}

void BlobRect::setDentDepth(qreal d) {
    if (qFuzzyCompare(m_dentDepth, d))
        return;
    m_dentDepth = d;
    emit dentDepthChanged();
    if (m_group)
        m_group->markShapeDirty(this);
}

float BlobRect::effectiveSmoothing(float groupSmoothing) const {
    return (m_smoothing >= 0.0) ? static_cast<float>(m_smoothing) : groupSmoothing;
}

bool BlobRect::castsShadow() const {
    return m_castShadow;
}

bool BlobRect::isInvertedExcluded() const {
    return m_excludeInverted;
}

float BlobRect::outwardDentPadding() const {
    if (m_dentRadii.width() <= 0.0 || m_dentRadii.height() <= 0.0 || m_dentDepth >= 0.0)
        return 0.0f;
    return static_cast<float>(-m_dentDepth);
}

void BlobRect::writeRectExtras(BlobRectData& r) const {
    r.smoothing = (m_smoothing >= 0.0) ? static_cast<float>(m_smoothing) : -1.0f;
    if (m_dentRadii.width() > 0.0 && m_dentRadii.height() > 0.0 && std::abs(m_dentDepth) > 0.01) {
        const QPointF groupDent = mapToGroup(m_dentCenter);
        r.dentCx = static_cast<float>(groupDent.x());
        r.dentCy = static_cast<float>(groupDent.y());
        r.dentRx = static_cast<float>(m_dentRadii.width());
        r.dentRy = static_cast<float>(m_dentRadii.height());
        r.dentDepth = static_cast<float>(m_dentDepth);
    } else {
        r.dentCx = 0.0f;
        r.dentCy = 0.0f;
        r.dentRx = 0.0f;
        r.dentRy = 0.0f;
        r.dentDepth = 0.0f;
    }
}

qreal BlobRect::topLeftRadius() const {
    return m_topLeftRadius;
}

void BlobRect::setTopLeftRadius(qreal r) {
    if (!qFuzzyCompare(m_topLeftRadius, r)) {
        m_topLeftRadius = r;
        emit topLeftRadiusChanged();
        if (m_group)
            m_group->markDirty();
    }
}

qreal BlobRect::topRightRadius() const {
    return m_topRightRadius;
}

void BlobRect::setTopRightRadius(qreal r) {
    if (!qFuzzyCompare(m_topRightRadius, r)) {
        m_topRightRadius = r;
        emit topRightRadiusChanged();
        if (m_group)
            m_group->markDirty();
    }
}

qreal BlobRect::bottomLeftRadius() const {
    return m_bottomLeftRadius;
}

void BlobRect::setBottomLeftRadius(qreal r) {
    if (!qFuzzyCompare(m_bottomLeftRadius, r)) {
        m_bottomLeftRadius = r;
        emit bottomLeftRadiusChanged();
        if (m_group)
            m_group->markDirty();
    }
}

qreal BlobRect::bottomRightRadius() const {
    return m_bottomRightRadius;
}

void BlobRect::setBottomRightRadius(qreal r) {
    if (!qFuzzyCompare(m_bottomRightRadius, r)) {
        m_bottomRightRadius = r;
        emit bottomRightRadiusChanged();
        if (m_group)
            m_group->markDirty();
    }
}

void BlobRect::cornerRadii(float out[4]) const {
    const auto maxR = static_cast<float>(std::min(width(), height())) * 0.5f;
    const auto base = std::min(static_cast<float>(m_radius), maxR);
    out[0] = std::min(m_topRightRadius >= 0 ? static_cast<float>(m_topRightRadius) : base, maxR);
    out[1] = std::min(m_bottomRightRadius >= 0 ? static_cast<float>(m_bottomRightRadius) : base, maxR);
    out[2] = std::min(m_bottomLeftRadius >= 0 ? static_cast<float>(m_bottomLeftRadius) : base, maxR);
    out[3] = std::min(m_topLeftRadius >= 0 ? static_cast<float>(m_topLeftRadius) : base, maxR);
}

bool BlobRect::isExcluded(const BlobShape* other) const {
    return std::ranges::any_of(m_exclude, [other](const auto& ptr) {
        return ptr == other;
    });
}

bool BlobRect::isCornerExcluded(const BlobShape* other) const {
    return std::ranges::any_of(m_excludeCorners, [other](const auto& ptr) {
        return ptr == other;
    });
}

QQmlListProperty<BlobRect> BlobRect::exclude() {
    return { this, nullptr, &excludeAppend, &excludeCount, &excludeAt, &excludeClear, &excludeReplace,
        &excludeRemoveLast };
}

QQmlListProperty<BlobRect> BlobRect::excludeCorners() {
    return { this, nullptr, &excludeCornersAppend, &excludeCornersCount, &excludeCornersAt, &excludeCornersClear,
        &excludeCornersReplace, &excludeCornersRemoveLast };
}

void BlobRect::excludeAppend(QQmlListProperty<BlobRect>* prop, BlobRect* rect) {
    auto* const self = static_cast<BlobRect*>(prop->object);
    self->m_exclude.removeIf([](const QPointer<BlobRect>& p) { return p.isNull(); });
    if (!rect || self->m_exclude.contains(rect))
        return;
    self->m_exclude.append(rect);
    if (self->m_group)
        self->m_group->markDirty();
    emit self->excludeChanged();
}

qsizetype BlobRect::excludeCount(QQmlListProperty<BlobRect>* prop) {
    const auto* self = static_cast<BlobRect*>(prop->object);
    return self->m_exclude.size();
}

BlobRect* BlobRect::excludeAt(QQmlListProperty<BlobRect>* prop, qsizetype index) {
    const auto* self = static_cast<BlobRect*>(prop->object);
    if (index < 0 || index >= self->m_exclude.size())
        return nullptr;
    return self->m_exclude.at(index).data();
}

void BlobRect::excludeClear(QQmlListProperty<BlobRect>* prop) {
    auto* const self = static_cast<BlobRect*>(prop->object);
    if (self->m_exclude.isEmpty())
        return;
    self->m_exclude.clear();
    if (self->m_group)
        self->m_group->markDirty();
    emit self->excludeChanged();
}

void BlobRect::excludeReplace(QQmlListProperty<BlobRect>* prop, qsizetype index, BlobRect* rect) {
    auto* const self = static_cast<BlobRect*>(prop->object);
    if (index < 0 || index >= self->m_exclude.size())
        return;
    self->m_exclude[index] = rect;
    if (self->m_group)
        self->m_group->markDirty();
    emit self->excludeChanged();
}

void BlobRect::excludeRemoveLast(QQmlListProperty<BlobRect>* prop) {
    auto* const self = static_cast<BlobRect*>(prop->object);
    if (self->m_exclude.isEmpty())
        return;
    self->m_exclude.removeLast();
    if (self->m_group)
        self->m_group->markDirty();
    emit self->excludeChanged();
}

void BlobRect::excludeCornersAppend(QQmlListProperty<BlobRect>* prop, BlobRect* rect) {
    auto* const self = static_cast<BlobRect*>(prop->object);
    self->m_excludeCorners.removeIf([](const QPointer<BlobRect>& p) { return p.isNull(); });
    if (!rect || self->m_excludeCorners.contains(rect))
        return;
    self->m_excludeCorners.append(rect);
    if (self->m_group)
        self->m_group->markDirty();
    emit self->excludeCornersChanged();
}

qsizetype BlobRect::excludeCornersCount(QQmlListProperty<BlobRect>* prop) {
    const auto* self = static_cast<const BlobRect*>(prop->object);
    return self->m_excludeCorners.size();
}

BlobRect* BlobRect::excludeCornersAt(QQmlListProperty<BlobRect>* prop, qsizetype index) {
    const auto* self = static_cast<BlobRect*>(prop->object);
    if (index < 0 || index >= self->m_excludeCorners.size())
        return nullptr;
    return self->m_excludeCorners.at(index).data();
}

void BlobRect::excludeCornersClear(QQmlListProperty<BlobRect>* prop) {
    auto* const self = static_cast<BlobRect*>(prop->object);
    if (self->m_excludeCorners.isEmpty())
        return;
    self->m_excludeCorners.clear();
    if (self->m_group)
        self->m_group->markDirty();
    emit self->excludeCornersChanged();
}

void BlobRect::excludeCornersReplace(QQmlListProperty<BlobRect>* prop, qsizetype index, BlobRect* rect) {
    auto* const self = static_cast<BlobRect*>(prop->object);
    if (index < 0 || index >= self->m_excludeCorners.size())
        return;
    self->m_excludeCorners[index] = rect;
    if (self->m_group)
        self->m_group->markDirty();
    emit self->excludeCornersChanged();
}

void BlobRect::excludeCornersRemoveLast(QQmlListProperty<BlobRect>* prop) {
    auto* const self = static_cast<BlobRect*>(prop->object);
    if (self->m_excludeCorners.isEmpty())
        return;
    self->m_excludeCorners.removeLast();
    if (self->m_group)
        self->m_group->markDirty();
    emit self->excludeCornersChanged();
}

void BlobRect::checkAtRest(float speed) {
    const float totalDelta = std::abs(m_dm00 - 1.0f) + std::abs(m_dm01) + std::abs(m_dm11 - 1.0f);
    const float totalVel = std::abs(m_dmVel00) + std::abs(m_dmVel01) + std::abs(m_dmVel11);

    if (totalDelta < 0.004f && totalVel < 0.05f && speed < 5.0f)
        resetDeformToRest();
}

void BlobRect::resetDeformToRest() {
    m_dm00 = 1.0f;
    m_dm01 = 0.0f;
    m_dm11 = 1.0f;
    m_dmVel00 = 0.0f;
    m_dmVel01 = 0.0f;
    m_dmVel11 = 0.0f;
    const QMatrix4x4 identity;
    if (m_deformMatrix != identity) {
        m_deformMatrix = identity;
        emit rawDeformMatrixChanged();
        updateCenteredDeformMatrix();
    }
    m_physicsActive = false;
}

} // namespace matus::blobs
