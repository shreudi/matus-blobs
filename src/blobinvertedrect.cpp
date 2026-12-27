#include "blobinvertedrect.hpp"

#include <qdebug.h>
#include <qjsvalue.h>
#include <qsggeometry.h>
#include <qsgnode.h>

#include <algorithm>
#include <cmath>

#include "blobgroup.hpp"
#include "blobmaterial.hpp"

namespace matus::blobs {

namespace {

void setFrameIndices(quint16* idx) {
    // Top strip
    idx[0] = 0;
    idx[1] = 1;
    idx[2] = 4;
    idx[3] = 1;
    idx[4] = 5;
    idx[5] = 4;
    // Right strip
    idx[6] = 1;
    idx[7] = 2;
    idx[8] = 5;
    idx[9] = 2;
    idx[10] = 6;
    idx[11] = 5;
    // Bottom strip
    idx[12] = 2;
    idx[13] = 3;
    idx[14] = 6;
    idx[15] = 3;
    idx[16] = 7;
    idx[17] = 6;
    // Left strip
    idx[18] = 3;
    idx[19] = 0;
    idx[20] = 7;
    idx[21] = 0;
    idx[22] = 4;
    idx[23] = 7;
}

} // namespace

BlobInvertedRect::BlobInvertedRect(QQuickItem* parent)
    : BlobShape(parent) {}

BlobInvertedRect::~BlobInvertedRect() {
    if (m_group)
        m_group->clearInvertedRect(this);
}

QSGNode* BlobInvertedRect::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) {
    Q_UNUSED(data);

    if (!m_group) {
        delete oldNode;
        return nullptr;
    }

    const float maxSmooth = m_group->maxSmoothing();
    const float shPad = m_group->shadowPad();

    // Inset past the inner border edge by smoothing blend zone + shadow margin + inward dent bulge;
    // visible borders also need the inner corner radius so rounded corners stay inside the frame mesh,
    // while 0-thickness borders still keep baseInset so fillets/shadows/owner=-1 at docked edges render.
    const float baseInset = maxSmooth + shPad + maxDentInwardBulge() + 4.0f;
    const float cornerInset = std::max(0.0f, static_cast<float>(m_radius)) + baseInset;
    const float holeLeft = (m_borderLeft > 0.0) ? (static_cast<float>(m_borderLeft) + cornerInset) : baseInset;
    const float holeTop = (m_borderTop > 0.0) ? (static_cast<float>(m_borderTop) + cornerInset) : baseInset;
    const float holeRight = (m_borderRight > 0.0) ? (static_cast<float>(width() - m_borderRight) - cornerInset)
                                                  : (static_cast<float>(width()) - baseInset);
    const float holeBot = (m_borderBottom > 0.0) ? (static_cast<float>(height() - m_borderBottom) - cornerInset)
                                                : (static_cast<float>(height()) - baseInset);

    if (holeLeft >= holeRight || holeTop >= holeBot)
        return BlobShape::updatePaintNode(oldNode, nullptr);

    auto* node = static_cast<QSGGeometryNode*>(oldNode);

    if (!node || node->geometry()->vertexCount() != 8) {
        delete oldNode;
        node = new QSGGeometryNode;

        auto* geometry =
            new QSGGeometry(QSGGeometry::defaultAttributes_TexturedPoint2D(), 8, 24, QSGGeometry::UnsignedShortType);
        geometry->setDrawingMode(QSGGeometry::DrawTriangles);
        node->setGeometry(geometry);
        node->setFlag(QSGNode::OwnsGeometry);

        setFrameIndices(geometry->indexDataAsUShort());

        auto* material = new BlobMaterial;
        material->setFlag(QSGMaterial::Blending);
        node->setMaterial(material);
        node->setFlag(QSGNode::OwnsMaterial);
    }

    const auto x0 = static_cast<float>(m_localPaddedRect.x());
    const auto y0 = static_cast<float>(m_localPaddedRect.y());
    const float x1 = x0 + static_cast<float>(m_localPaddedRect.width());
    const float y1 = y0 + static_cast<float>(m_localPaddedRect.height());
    const float w = x1 - x0;
    const float h = y1 - y0;
    if (w <= 0.0f || h <= 0.0f) {
        delete node;
        return nullptr;
    }

    auto* v = node->geometry()->vertexDataAsTexturedPoint2D();

    // Outer corners
    v[0].set(x0, y0, 0.0f, 0.0f);
    v[1].set(x1, y0, 1.0f, 0.0f);
    v[2].set(x1, y1, 1.0f, 1.0f);
    v[3].set(x0, y1, 0.0f, 1.0f);
    // Inner corners (hole)
    v[4].set(holeLeft, holeTop, (holeLeft - x0) / w, (holeTop - y0) / h);
    v[5].set(holeRight, holeTop, (holeRight - x0) / w, (holeTop - y0) / h);
    v[6].set(holeRight, holeBot, (holeRight - x0) / w, (holeBot - y0) / h);
    v[7].set(holeLeft, holeBot, (holeLeft - x0) / w, (holeBot - y0) / h);

    node->markDirty(QSGNode::DirtyGeometry);

    populateMaterial(static_cast<BlobMaterial*>(node->material()));
    node->markDirty(QSGNode::DirtyMaterial);

    return node;
}

qreal BlobInvertedRect::borderLeft() const {
    return m_borderLeft;
}

void BlobInvertedRect::setBorderLeft(qreal v) {
    if (qFuzzyCompare(m_borderLeft, v))
        return;
    m_borderLeft = v;
    emit borderLeftChanged();
    if (m_group)
        m_group->markDirty();
}

qreal BlobInvertedRect::borderRight() const {
    return m_borderRight;
}

void BlobInvertedRect::setBorderRight(qreal v) {
    if (qFuzzyCompare(m_borderRight, v))
        return;
    m_borderRight = v;
    emit borderRightChanged();
    if (m_group)
        m_group->markDirty();
}

qreal BlobInvertedRect::borderTop() const {
    return m_borderTop;
}

void BlobInvertedRect::setBorderTop(qreal v) {
    if (qFuzzyCompare(m_borderTop, v))
        return;
    m_borderTop = v;
    emit borderTopChanged();
    if (m_group)
        m_group->markDirty();
}

qreal BlobInvertedRect::borderBottom() const {
    return m_borderBottom;
}

void BlobInvertedRect::setBorderBottom(qreal v) {
    if (qFuzzyCompare(m_borderBottom, v))
        return;
    m_borderBottom = v;
    emit borderBottomChanged();
    if (m_group)
        m_group->markDirty();
}

qreal BlobInvertedRect::outerRadius() const {
    return m_outerRadius;
}

void BlobInvertedRect::setOuterRadius(qreal r) {
    if (qFuzzyCompare(m_outerRadius, r))
        return;
    m_outerRadius = r;
    emit outerRadiusChanged();
    if (m_group)
        m_group->markDirty();
}

QVariant BlobInvertedRect::dents() const {
    return m_dents;
}

void BlobInvertedRect::setDents(const QVariant& d) {
    const QVariant unwrapped = d.canConvert<QJSValue>() ? d.value<QJSValue>().toVariant() : d;
    if (m_dents == unwrapped)
        return;
    m_dents = unwrapped;

    m_parsedDents.fill(BlobDentData{});
    m_parsedDentCount = 0;

    if (m_dents.canConvert<QVariantList>()) {
        const QVariantList list = m_dents.toList();
        for (const QVariant& entry : list) {
            if (m_parsedDentCount >= k_maxInvertedDents) {
                qWarning() << "MatusBlobs: BlobInvertedRect supports at most" << k_maxInvertedDents
                           << "dents; extra entries are ignored.";
                break;
            }
            const QVariant item = entry.canConvert<QJSValue>() ? entry.value<QJSValue>().toVariant() : entry;
            if (!item.canConvert<QVariantMap>())
                continue;
            const QVariantMap map = item.toMap();
            const float radius = static_cast<float>(map.value(QStringLiteral("radius")).toDouble());
            const float depth = static_cast<float>(map.value(QStringLiteral("depth")).toDouble());
            const float cx = static_cast<float>(map.value(QStringLiteral("x")).toDouble());
            const float cy = static_cast<float>(map.value(QStringLiteral("y")).toDouble());
            if (!std::isfinite(radius) || !std::isfinite(depth) || !std::isfinite(cx) || !std::isfinite(cy))
                continue;
            if (radius <= 0.0f || std::abs(depth) <= 0.01f)
                continue;
            BlobDentData dent;
            dent.cx = cx;
            dent.cy = cy;
            dent.radius = radius;
            dent.depth = depth;
            m_parsedDents[static_cast<size_t>(m_parsedDentCount++)] = dent;
        }
    }

    emit dentsChanged();
    if (m_group)
        m_group->markDirty();
}

int BlobInvertedRect::writeSceneDents(BlobDentData out[k_maxInvertedDents]) const {
    for (int i = 0; i < m_parsedDentCount; ++i) {
        const auto& local = m_parsedDents[static_cast<size_t>(i)];
        const QPointF groupPos = mapToGroup(QPointF(static_cast<qreal>(local.cx), static_cast<qreal>(local.cy)));
        out[i].cx = static_cast<float>(groupPos.x());
        out[i].cy = static_cast<float>(groupPos.y());
        out[i].radius = local.radius;
        out[i].depth = local.depth;
    }
    return m_parsedDentCount;
}

float BlobInvertedRect::totalDentAbsDepth() const {
    float total = 0.0f;
    for (int i = 0; i < m_parsedDentCount; ++i)
        total += std::abs(m_parsedDents[static_cast<size_t>(i)].depth);
    return total;
}

float BlobInvertedRect::maxDentInwardBulge() const {
    float bulge = 0.0f;
    for (int i = 0; i < m_parsedDentCount; ++i)
        bulge += std::max(0.0f, -m_parsedDents[static_cast<size_t>(i)].depth);
    return bulge;
}

bool BlobInvertedRect::isInvertedRect() const {
    return true;
}

void BlobInvertedRect::registerWithGroup() {
    if (m_group)
        m_group->setInvertedRect(this);
}

void BlobInvertedRect::unregisterFromGroup() {
    if (m_group)
        m_group->clearInvertedRect(this);
}

} // namespace matus::blobs
