#pragma once

#include <qcolor.h>
#include <qlist.h>
#include <qobject.h>
#include <qpointer.h>
#include <qqmlengine.h>
#include <qquickitem.h>

namespace matus::blobs {

class BlobShape;
class BlobInvertedRect;

class BlobGroup : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(qreal smoothing READ smoothing WRITE setSmoothing NOTIFY smoothingChanged)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(bool cornerFill READ cornerFill WRITE setCornerFill NOTIFY cornerFillChanged)
    Q_PROPERTY(bool shadowEnabled READ shadowEnabled WRITE setShadowEnabled NOTIFY shadowEnabledChanged)
    Q_PROPERTY(qreal shadowRadius READ shadowRadius WRITE setShadowRadius NOTIFY shadowRadiusChanged)
    Q_PROPERTY(QColor shadowColor READ shadowColor WRITE setShadowColor NOTIFY shadowColorChanged)
    Q_PROPERTY(qreal shadowOpacity READ shadowOpacity WRITE setShadowOpacity NOTIFY shadowOpacityChanged)
    Q_PROPERTY(QQuickItem* coordinateRoot READ coordinateRoot WRITE setCoordinateRoot NOTIFY coordinateRootChanged)

public:
    explicit BlobGroup(QObject* parent = nullptr);
    ~BlobGroup() override;

    [[nodiscard]] qreal smoothing() const;
    void setSmoothing(qreal s);

    [[nodiscard]] QColor color() const;
    void setColor(const QColor& c);

    [[nodiscard]] bool cornerFill() const;
    void setCornerFill(bool e);

    [[nodiscard]] bool shadowEnabled() const;
    void setShadowEnabled(bool e);

    [[nodiscard]] qreal shadowRadius() const;
    void setShadowRadius(qreal r);

    [[nodiscard]] QColor shadowColor() const;
    void setShadowColor(const QColor& c);

    [[nodiscard]] qreal shadowOpacity() const;
    void setShadowOpacity(qreal o);

    [[nodiscard]] QQuickItem* coordinateRoot() const;
    void setCoordinateRoot(QQuickItem* root);
    [[nodiscard]] QQuickItem* effectiveCoordinateRoot() const;

    [[nodiscard]] float effectiveSmoothing() const;
    [[nodiscard]] float maxSmoothing() const;
    [[nodiscard]] float shadowPad() const;
    [[nodiscard]] float boundsPad() const;
    [[nodiscard]] float boundsPadFor(float smooth) const;

    void addShape(BlobShape* shape);
    void removeShape(BlobShape* shape);

    void setInvertedRect(BlobInvertedRect* rect);
    void clearInvertedRect(BlobInvertedRect* rect);

    [[nodiscard]] const QList<BlobShape*>& shapes() const;
    [[nodiscard]] BlobInvertedRect* invertedRect() const;

    void markDirty();
    void markShapeDirty(BlobShape* source);
    void ensurePhysicsUpdated();

signals:
    void smoothingChanged();
    void colorChanged();
    void cornerFillChanged();
    void shadowEnabledChanged();
    void shadowRadiusChanged();
    void shadowColorChanged();
    void shadowOpacityChanged();
    void coordinateRootChanged();

private:
    qreal m_smoothing = 32.0;
    QColor m_color{ 0x44, 0x88, 0xff };
    bool m_cornerFill = true;

    bool m_shadowEnabled = false;
    qreal m_shadowRadius = 0.0;
    QColor m_shadowColor{ Qt::transparent };
    qreal m_shadowOpacity = 0.0;

    QPointer<QQuickItem> m_coordinateRoot;
    QList<BlobShape*> m_shapes;
    BlobInvertedRect* m_invertedRect = nullptr;
    bool m_physicsUpdated = false;
};

} // namespace matus::blobs
