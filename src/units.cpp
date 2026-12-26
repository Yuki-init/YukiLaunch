#include "units.h"
#include "config.h"

#include <QGuiApplication>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScreen>
#include <cmath>

Units::Units(QObject *attachee) : QObject(attachee)
{
    if (auto *w = qobject_cast<QQuickWindow *>(attachee)) {
        setWindow(w);
    } else if (auto *item = qobject_cast<QQuickItem *>(attachee)) {
        connect(item, &QQuickItem::windowChanged, this, &Units::setWindow);
        setWindow(item->window());
    } else {
        update();
    }
}

void Units::setWindow(QQuickWindow *w)
{
    if (w == m_window && w)
        return;
    for (const auto &c : std::as_const(m_conns))
        disconnect(c);
    m_conns.clear();
    m_window = w;
    if (w) {
        m_conns << connect(w, &QWindow::widthChanged, this, &Units::update)
                << connect(w, &QWindow::heightChanged, this, &Units::update)
                << connect(w, &QWindow::screenChanged, this, &Units::update);
    }
    update();
}

void Units::update()
{
    qreal w = 0, h = 0, dpr = 1;
    if (m_window) {
        w = m_window->width();
        h = m_window->height();
        dpr = m_window->devicePixelRatio();
    }
    if (w <= 0 || h <= 0) {
        QScreen *s = m_window && m_window->screen() ? m_window->screen() : QGuiApplication::primaryScreen();
        if (s) {
            w = s->geometry().width();
            h = s->geometry().height();
            dpr = s->devicePixelRatio();
        } else {
            w = 640;
            h = 480;
        }
    }
    const qreal u = std::min(w, h) / 100.0 * Config::instance()->scale();
    if (u == m_u && w == m_w && h == m_h && dpr == m_dpr)
        return;
    m_w = w;
    m_h = h;
    m_dpr = dpr;
    m_u = u;
    emit changed();
}

QString Units::shape() const
{
    const qreal a = aspect();
    if (a < 0.9)
        return QStringLiteral("tall");
    if (a <= 1.2)
        return QStringLiteral("square");
    if (a < 1.55)
        return QStringLiteral("standard");
    return QStringLiteral("wide");
}

qreal Units::px(qreal n) const
{
    const qreal device = std::round(n * m_u * m_dpr);
    return std::max<qreal>(1.0, device) / m_dpr;
}

int Units::texture(qreal logical) const
{
    const int device = int(std::ceil(std::max<qreal>(logical, 1) * m_dpr));
    return ((device + 63) / 64) * 64;
}
