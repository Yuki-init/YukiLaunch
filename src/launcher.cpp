#include "launcher.h"
#include "library.h"
#include "nav.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QQmlEngine>
#include <QStandardPaths>
#include <QTextStream>
#include <QTimer>

Launcher *Launcher::instance()
{
    static Launcher *l = new Launcher;
    return l;
}

Launcher *Launcher::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
    return instance();
}

void Launcher::setState(const QString &s)
{
    if (s == m_state)
        return;
    m_state = s;
    emit stateChanged();
}

static QString quoted(const QStringList &argv)
{
    QStringList out;
    for (const QString &a : argv)
        out << (a.contains(u' ') || a.isEmpty() ? u'"' + a + u'"' : a);
    return out.join(u' ');
}

void Launcher::launch(int gameId)
{
    if (busy())
        return;
    Library *lib = Library::instance();
    esde::LaunchSpec spec;
    QString error;
    if (!lib->launchSpec(gameId, &spec, &error)) {
        qWarning("yukilaunch: %s", qPrintable(error));
        Nav::instance()->showToast(error);
        return;
    }
    if (m_dryRun) {
        QTextStream(stdout) << "launch: " << quoted(QStringList{spec.program} + spec.args)
                            << (spec.workDir.isEmpty() ? QString() : QStringLiteral("  (in ") + spec.workDir + u')')
                            << Qt::endl;
        Nav::instance()->showToast(QStringLiteral("Dry run: ") + QFileInfo(spec.program).fileName());
        return;
    }
    m_gameName = lib->game(gameId).name;
    setState(QStringLiteral("starting"));
    // a moment for the "Starting" screen to show before the emulator takes the display
    QTimer::singleShot(350, this, [this, spec, gameId] { start(spec, gameId); });
}

void Launcher::externalStarted(const QString &name)
{
    m_gameName = name;
    setState(QStringLiteral("running"));
}

void Launcher::externalEnded()
{
    if (!m_proc)
        setState({});
}

void Launcher::start(const esde::LaunchSpec &spec, int gameId)
{
    const QString log = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/yukilaunch/launch.log");
    QDir().mkpath(QFileInfo(log).absolutePath());
    {
        QFile f(log);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            QTextStream(&f) << "# " << QDateTime::currentDateTime().toString(Qt::ISODate) << ' '
                            << quoted(QStringList{spec.program} + spec.args) << '\n';
    }
    auto *p = new QProcess(this);
    m_proc = p;
    p->setProgram(spec.program);
    p->setArguments(spec.args);
    p->setWorkingDirectory(spec.workDir.isEmpty() ? QDir::homePath() : spec.workDir);
    p->setProcessChannelMode(QProcess::MergedChannels);
    p->setStandardOutputFile(log, QIODevice::Append);
    connect(p, &QProcess::started, this, [this, gameId] {
        setState(QStringLiteral("running"));
        Library::instance()->markPlayed(gameId);
    });
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        Nav::instance()->showToast(QStringLiteral("Couldn't start %1").arg(QFileInfo(p->program()).fileName()));
        setState({});
        p->deleteLater();
    });
    connect(p, &QProcess::finished, this, [this, p](int code, QProcess::ExitStatus status) {
        qInfo("yukilaunch: game ended (%s %d)", status == QProcess::NormalExit ? "exit" : "crash", code);
        if (status == QProcess::CrashExit || (code != 0 && code != 1))
            Nav::instance()->showToast(QStringLiteral("The emulator stopped with an error (see launch.log)"));
        setState({});
        p->deleteLater();
    });
    p->start();
}
