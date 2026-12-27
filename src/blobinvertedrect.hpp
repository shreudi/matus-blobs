#pragma once

#include <array>

#include <qqmlengine.h>
#include <qvariant.h>

#include "blobshape.hpp"

namespace matus::blobs {

class BlobInvertedRect : public BlobShape {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(qreal borderLeft READ borderLeft WRITE setBorderLeft NOTIFY borderLeftChanged)
    Q_PROPERTY(qreal borderRight READ borderRight WRITE setBorderRight NOTIFY borderRightChanged)
    Q_PROPERTY(qreal borderTop READ borderTop WRITE setBorderTop NOTIFY borderTopChanged)
    Q_PROPERTY(qreal borderBottom READ borderBottom WRITE setBorderBottom NOTIFY borderBottomChanged)
    Q_PROPERTY(qreal outerRadius READ outerRadius WRITE setOuterRadius NOTIFY outerRadiusChanged)
    Q_PROPERTY(QVariant dents READ dents WRITE setDents NOTIFY dentsChanged)

public:
    explicit BlobInvertedRect(QQuickItem* parent = nullptr);
    ~BlobInvertedRect() override;

    [[nodiscard]] qreal borderLeft() const;
    void setBorderLeft(qreal v);

    [[nodiscard]] qreal borderRight() const;
    void setBorderRight(qreal v);

    [[nodiscard]] qreal borderTop() const;
    void setBorderTop(qreal v);

    [[nodiscard]] qreal borderBottom() const;
    void setBorderBottom(qreal v);

    [[nodiscard]] qreal outerRadius() const;
    void setOuterRadius(qreal r);

    [[nodiscard]] QVariant dents() const;
    void setDents(const QVariant& d);

    [[nodiscard]] int writeSceneDents(BlobDentData out[k_maxInvertedDents]) const;
    [[nodiscard]] float totalDentAbsDepth() const;
    [[nodiscard]] float maxDentInwardBulge() const;

signals:
    void borderLeftChanged();
    void borderRightChanged();
    void borderTopChanged();
    void borderBottomChanged();
    void outerRadiusChanged();
    void dentsChanged();

protected:
    [[nodiscard]] bool isInvertedRect() const override;

    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;

    void registerWithGroup() override;
    void unregisterFromGroup() override;

private:
    qreal m_borderLeft = 0.0;
    qreal m_borderRight = 0.0;
    qreal m_borderTop = 0.0;
    qreal m_borderBottom = 0.0;
    qreal m_outerRadius = 0.0;
    QVariant m_dents = QVariantList{};
    std::array<BlobDentData, k_maxInvertedDents> m_parsedDents{};
    int m_parsedDentCount = 0;
};

} // namespace matus::blobs
