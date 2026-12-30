#include "extras.h"
#include "config.h"
#include "gamefile.h"
#include "launcher.h"
#include "library.h"
#include "nav.h"
#include "player.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlEngine>
#include <QSaveFile>
#include <QStandardPaths>
#include <QtConcurrent>
#include <csignal>
#include <sys/prctl.h>

// <cache>/extras/<key>.png and .at3; .none when the game has neither, so that it is not opened again.
static QString cacheBase(const QString &path)
{
    const QFileInfo fi(path);
    const QByteArray id = QStringLiteral("%1|%2|%3").arg(path).arg(fi.size()).arg(fi.lastModified().toMSecsSinceEpoch()).toUtf8();
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/yukilaunch/extras/")
           + QString::fromLatin1(QCryptographicHash::hash(id, QCryptographicHash::Md5).toHex());
}

// Also in themes that leave the screenshots out; not when the user has turned all art behind the list off.
static bool picturesOn()
{
    const Config *cfg = Config::instance();
    return cfg->flag(QStringLiteral("general/game_pictures"), true) && cfg->value(QStringLiteral("general/backdrop")) != u"false";
}

static QString existing(const QString &file)
{
    return QFileInfo::exists(file) ? file : QString();
}

static bool save(const QString &file, const QByteArray &data)
{
    QSaveFile f(file);
    return f.open(QIODevice::WriteOnly) && f.write(data) == data.size() && f.commit();
}

Extras *Extras::instance()
{
    static Extras *e = new Extras;
    return e;
}

Extras *Extras::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
    return instance();
}

Extras::Extras()
{
    m_look.setSingleShot(true);
    m_look.setInterval(250); // scrolling past a game does not open its file
    connect(&m_look, &QTimer::timeout, this, &Extras::look);
    m_wait.setSingleShot(true);
    m_wait.setInterval(900);
    connect(&m_wait, &QTimer::timeout, this, &Extras::play);
    const Nav *nav = Nav::instance();
    for (auto s : {&Nav::gameChanged, &Nav::viewChanged, &Nav::sectionChanged, &Nav::menuChanged})
        connect(nav, s, this, &Extras::update);
    connect(Launcher::instance(), &Launcher::stateChanged, this, &Extras::update);
    connect(Player::instance(), &Player::changed, this, &Extras::update);
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, &Extras::update);
    connect(Config::instance(), &Config::valueChanged, this, [this](const QString &key) {
        if (key.isEmpty() || key == u"general/game_pictures" || key == u"general/backdrop" || key == u"media/game_sounds") {
            m_path.clear();
            update();
        }
    });
    connect(qApp, &QCoreApplication::aboutToQuit, this, &Extras::stop);
    update();
}

bool Extras::quiet() const
{
    const Nav *nav = Nav::instance();
    return nav->view() != u"games" || nav->menuOpen() || (nav->cross() && nav->section() < nav->firstSystem())
           || Launcher::instance()->busy() || Player::instance()->music() || Player::instance()->video()
           || qGuiApp->applicationState() != Qt::ApplicationActive;
}

void Extras::update()
{
    const Library *lib = Library::instance();
    const int id = Nav::instance()->view() == u"games" ? Nav::instance()->currentGameId() : -1;
    const QString path = id >= 0 ? lib->game(id).path : QString();
    if (path != m_path) {
        m_path = path;
        ++m_request;
        m_look.stop();
        stop();
        m_heard = false;
        QString picture, sound;
        if (!path.isEmpty()) {
            const Game &g = lib->game(id);
            picture = g.media.value(QStringLiteral("fanart"));
            sound = g.media.value(QStringLiteral("sounds"));
            if ((picture.isEmpty() || sound.isEmpty()) && gamefile::canHave(g.system, path)) {
                const QString base = cacheBase(path);
                const QString p = existing(base + QStringLiteral(".png")), s = existing(base + QStringLiteral(".at3"));
                if (p.isEmpty() && s.isEmpty() && !QFileInfo::exists(base + QStringLiteral(".none")))
                    m_look.start();
                if (picture.isEmpty())
                    picture = p;
                if (sound.isEmpty())
                    sound = s;
            }
        }
        show(picture, sound);
        return;
    }
    if (quiet())
        stop();
    else if (!m_sound.isEmpty() && !m_heard && !m_proc && !m_wait.isActive())
        m_wait.start();
}

void Extras::look()
{
    if (!picturesOn() && Config::instance()->value(QStringLiteral("media/game_sounds")) == u"off")
        return;
    const int request = m_request;
    const QString path = m_path;
    QtConcurrent::run([path] {
        const gamefile::Extras x = gamefile::read(path);
        const QString base = cacheBase(path);
        QDir().mkpath(QFileInfo(base).path());
        if (x.picture.isEmpty() && x.sound.isEmpty())
            save(base + QStringLiteral(".none"), {});
        // the sound first: whoever finds the picture takes the sound to be there too
        const QString s = !x.sound.isEmpty() && save(base + QStringLiteral(".at3"), x.sound) ? base + QStringLiteral(".at3") : QString();
        const QString p = !x.picture.isEmpty() && save(base + QStringLiteral(".png"), x.picture) ? base + QStringLiteral(".png") : QString();
        return QStringList{p, s};
    }).then(this, [this, request](const QStringList &found) {
        if (request != m_request)
            return;
        const QString own = m_picture.toLocalFile();
        show(own.isEmpty() ? found[0] : own, m_sound.isEmpty() ? found[1] : m_sound);
    });
}

void Extras::show(const QString &picture, const QString &sound)
{
    const bool on = picturesOn();
    const QUrl url = on && !picture.isEmpty() ? QUrl::fromLocalFile(picture) : QUrl();
    m_sound = Config::instance()->value(QStringLiteral("media/game_sounds")) == u"off" ? QString() : sound;
    if (url != m_picture) {
        m_picture = url;
        emit pictureChanged();
    }
    if (!m_sound.isEmpty() && !quiet())
        m_wait.start();
}

void Extras::play()
{
    const QString mpv = QStandardPaths::findExecutable(QStringLiteral("mpv"));
    if (mpv.isEmpty() || m_sound.isEmpty() || m_proc || quiet())
        return;
    auto *p = new QProcess(this);
    m_proc = p;
    m_heard = true;
    m_playing = m_sound;
    const bool repeat = Config::instance()->value(QStringLiteral("media/game_sounds")) == u"repeat";
    p->setProgram(mpv);
    p->setArguments(QStringList{QStringLiteral("--no-terminal"), QStringLiteral("--no-video"), QStringLiteral("--no-resume-playback"), QStringLiteral("--volume=70"),
                                repeat ? QStringLiteral("--loop-file=inf") : QStringLiteral("--loop-file=no")}
                    + QProcess::splitCommand(qEnvironmentVariable("YUKILAUNCH_MPV_ARGS")) + QStringList{QStringLiteral("--"), m_sound});
    p->setStandardOutputFile(QProcess::nullDevice());
    p->setStandardErrorFile(QProcess::nullDevice());
    p->setChildProcessModifier([] { ::prctl(PR_SET_PDEATHSIG, SIGTERM); });
    connect(p, &QProcess::finished, p, &QObject::deleteLater);
    connect(p, &QProcess::errorOccurred, p, [p](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            p->deleteLater();
    });
    p->start(QIODevice::NotOpen);
}

void Extras::stop()
{
    m_wait.stop();
    if (!m_proc)
        return;
    QProcess *p = m_proc;
    m_proc = nullptr;
    m_heard = false; // cut short, by a menu say: from the start when that closes
    p->terminate();
    if (QCoreApplication::closingDown())
        p->waitForFinished(500);
}
