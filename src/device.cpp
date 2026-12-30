#include "device.h"
#include "config.h"

#include <QDate>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QProcess>
#include <QLocale>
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
    m_date = QLocale().toString(QDate::currentDate(), QStringLiteral("dd/MM (ddd)"));
    if (!m_batteryDir.isEmpty() && (m_ticks++ % 6) == 0) { // battery every 30 s
        bool ok = false;
        const int cap = readLine(m_batteryDir + QStringLiteral("/capacity")).toInt(&ok);
        m_battery = ok ? std::clamp(cap, 0, 100) : -1;
        const QString st = readLine(m_batteryDir + QStringLiteral("/status"));
        m_charging = st == u"Charging" || st == u"Full";
    }
    emit tick();
}

static const QString kBacklights = QStringLiteral("/sys/class/backlight");
static const int kPercent[] = {5, 20, 40, 70, 100}; // of steps 1 to 5: the eye sees more of a change in the dark

int Device::brightness()
{
    const QDir dir(kBacklights);
    for (const QString &d : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const int max = readLine(dir.filePath(d) + QStringLiteral("/max_brightness")).toInt();
        if (max <= 0)
            continue;
        const int now = readLine(dir.filePath(d) + QStringLiteral("/brightness")).toInt() * 100 / max;
        int best = 0;
        for (int i = 1; i < 5; ++i)
            if (std::abs(kPercent[i] - now) < std::abs(kPercent[best] - now))
                best = i;
        return best + 1;
    }
    return 0;
}

// brightnessctl may change it without being root: it asks logind.
void Device::setBrightness(int step)
{
    const int percent = kPercent[std::clamp(step, 1, 5) - 1];
    if (QGuiApplication::platformName() == u"offscreen") { // tests: not the brightness of the computer they run on
        qInfo("yukilaunch: brightness %d%%", percent);
        return;
    }
    for (const QString &d : QDir(kBacklights).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        QProcess::execute(QStringLiteral("brightnessctl"), {QStringLiteral("-q"), QStringLiteral("-c"), QStringLiteral("backlight"),
                                                           QStringLiteral("-d"), d, QStringLiteral("set"), QString::number(percent) + u'%'});
}
