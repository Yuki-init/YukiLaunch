#include "device.h"
#include "config.h"

#include <QDir>
#include <QFile>
#include <QQmlEngine>
#include <QTime>

static QString readLine(const QString &f)
{
    QFile file(f);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readLine()).trimmed() : QString();
}

Device *Device::instance()
{
    static Device *d = new Device;
    return d;
}

Device *Device::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
    return instance();
}

Device::Device()
{
    const QDir ps(QStringLiteral("/sys/class/power_supply"));
    for (const QString &d : ps.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (readLine(ps.filePath(d) + QStringLiteral("/type")) == u"Battery") {
            m_batteryDir = ps.filePath(d);
            break;
        }
    }
    connect(&m_timer, &QTimer::timeout, this, &Device::update);
    m_timer.start(5000);
    connect(Config::instance(), &Config::valueChanged, this, [this](const QString &key) {
        if (key.isEmpty() || key == u"general/clock24")
            update();
    });
    update();
}

void Device::update()
{
    const bool h24 = Config::instance()->flag(QStringLiteral("general/clock24"), true);
    m_time = QTime::currentTime().toString(h24 ? QStringLiteral("HH:mm") : QStringLiteral("h:mm ap"));
    if (!m_batteryDir.isEmpty() && (m_ticks++ % 6) == 0) { // battery every 30 s
        bool ok = false;
        const int cap = readLine(m_batteryDir + QStringLiteral("/capacity")).toInt(&ok);
        m_battery = ok ? std::clamp(cap, 0, 100) : -1;
        const QString st = readLine(m_batteryDir + QStringLiteral("/status"));
        m_charging = st == u"Charging" || st == u"Full";
    }
    emit tick();
}
