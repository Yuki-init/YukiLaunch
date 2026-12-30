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
    Q_PROPERTY(QString date READ date NOTIFY tick)       // 30/12 (Wed)

public:
    static Device *instance();
    static Device *create(QQmlEngine *, QJSEngine *);
    QString time() const { return m_time; }
    int battery() const { return m_battery; }
    bool charging() const { return m_charging; }
    QString date() const { return m_date; }
    // The built-in screens' brightness, all of them together, in steps of 1 to 5. 0: there is none to set.
    static int brightness();
    static void setBrightness(int step);

signals:
    void tick();

private:
    Device();
    void update();
    QTimer m_timer;
    QString m_time, m_date, m_batteryDir;
    int m_battery = -1;
    bool m_charging = false;
    int m_ticks = 0;
};
