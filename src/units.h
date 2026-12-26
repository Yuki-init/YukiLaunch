#pragma once
// Units: the scaling model. An attached property any item can read: Units.u is 1% of the short side of the window
// the item is in (times general/scale). Layouts are written in u, so a 640x480 panel and a 2560x1440 monitor get
// the same layout, only sharper; aspect and shape let a layout reflow between 4:3, 1:1 and 16:9.
// Each window has its own value, so the two screens of a dual-screen device each scale to themselves.
#include <QObject>
#include <QPointer>
#include <QtQml/qqmlregistration.h>

class QQuickWindow;

class Units : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Units is an attached property: Units.u")
    QML_ATTACHED(Units)
    Q_PROPERTY(qreal u READ u NOTIFY changed)
    Q_PROPERTY(qreal width READ width NOTIFY changed)
    Q_PROPERTY(qreal height READ height NOTIFY changed)
    Q_PROPERTY(qreal aspect READ aspect NOTIFY changed)
    Q_PROPERTY(qreal dpr READ dpr NOTIFY changed)
    // "tall" (portrait), "square" (up to 1.2:1, the RGB30's 720x720), "standard" (4:3, 3:2), "wide" (16:10 and up)
    Q_PROPERTY(QString shape READ shape NOTIFY changed)

public:
    explicit Units(QObject *attachee);
    static Units *qmlAttachedProperties(QObject *o) { return new Units(o); }

    qreal u() const { return m_u; }
    qreal width() const { return m_w; }
    qreal height() const { return m_h; }
    qreal aspect() const { return m_h > 0 ? m_w / m_h : 1; }
    qreal dpr() const { return m_dpr; }
    QString shape() const;

    // n units in logical pixels, snapped to whole device pixels, at least one: lines and borders stay crisp.
    Q_INVOKABLE qreal px(qreal n) const;
    // The size to decode a raster image at, for an item n logical pixels across: device pixels rounded up to
    // a multiple of 64. One source image serves every screen; a 480p device never holds a 1440p decode in memory,
    // and small size changes (animations) reuse the decode instead of making a new one.
    Q_INVOKABLE int texture(qreal logical) const;

signals:
    void changed();

private:
    void setWindow(QQuickWindow *w);
    void update();

    QPointer<QQuickWindow> m_window;
    QList<QMetaObject::Connection> m_conns;
    qreal m_w = 640, m_h = 480, m_dpr = 1, m_u = 4.8;
};
