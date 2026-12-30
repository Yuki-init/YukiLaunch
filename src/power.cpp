#include "power.h"
#include "nav.h"

#include <QFile>
#include <QGuiApplication>
#include <QProcess>

namespace power {

static bool s_dryRun = false;

void setDryRun(bool on)
{
    s_dryRun = on;
}

bool canSleep()
{
    QFile f(QStringLiteral("/sys/power/state"));
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QList<QByteArray> states = f.readAll().simplified().split(' ');
    return states.contains("mem") || states.contains("freeze");
}

void run(const QString &verb)
{
    if (s_dryRun || QGuiApplication::platformName() == u"offscreen") {
        qInfo("yukilaunch: power: %s", qPrintable(verb));
        return;
    }
    auto *p = new QProcess(qApp);
    p->setProgram(QStringLiteral("systemctl"));
    p->setArguments({QStringLiteral("--no-ask-password"), verb});
    p->setStandardOutputFile(QProcess::nullDevice());
    const auto failed = [p, verb] {
        qWarning("yukilaunch: systemctl %s: %s", qPrintable(verb), p->readAllStandardError().trimmed().constData());
        Nav::instance()->showToast(verb == u"suspend" ? QStringLiteral("Couldn't go to sleep")
                                   : verb == u"reboot" ? QStringLiteral("Couldn't restart the device")
                                                       : QStringLiteral("Couldn't turn the device off"));
        p->deleteLater();
    };
    QObject::connect(p, &QProcess::finished, p, [p, failed](int code, QProcess::ExitStatus status) {
        if (code != 0 && status == QProcess::NormalExit)
            failed();
        else
            p->deleteLater();
    });
    QObject::connect(p, &QProcess::errorOccurred, p, [failed](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            failed();
    });
    p->start();
}

} // namespace power
