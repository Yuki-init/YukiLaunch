#pragma once
// Device: the status bar's clock and battery (from /sys/class/power_supply).
#include <QObject>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

class Device : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString time READ time NOTIFY tick)
    Q_PROPERTY(int battery READ battery NOTIFY tick)     // percent, -1 with no battery
    Q_PROPERTY(bool charging READ charging NOTIFY tick)

public:
    static Device *instance();
    static Device *create(QQmlEngine *, QJSEngine *);
    QString time() const { return m_time; }
    int battery() const { return m_battery; }
    bool charging() const { return m_charging; }

signals:
    void tick();

private:
    Device();
    void update();
    QTimer m_timer;
    QString m_time, m_batteryDir;
    int m_battery = -1;
    bool m_charging = false;
    int m_ticks = 0;
};
