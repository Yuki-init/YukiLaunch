#include "player.h"
#include "config.h"
#include "launcher.h"
#include "nav.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlEngine>
#include <QStandardPaths>
#include <csignal>
#include <sys/prctl.h>

Player *Player::instance()
{
    static Player *p = new Player;
    return p;
}

Player *Player::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
    return instance();
}

Player::Player()
{
    const QString run = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    m_socketPath = QStringLiteral("%1/yukilaunch-mpv-%2").arg(run.isEmpty() ? QDir::tempPath() : run).arg(QCoreApplication::applicationPid());
    connect(&m_socket, &QLocalSocket::connected, this, [this] {
        // 1: the track, 2: paused, 3: its tags, 4: nothing left to play
        send({QStringLiteral("observe_property"), 1, QStringLiteral("playlist-pos")});
        send({QStringLiteral("observe_property"), 2, QStringLiteral("pause")});
        send({QStringLiteral("observe_property"), 3, QStringLiteral("metadata")});
        send({QStringLiteral("observe_property"), 4, QStringLiteral("duration")});
        for (const QByteArray &c : std::as_const(m_queue))
            m_socket.write(c);
        m_queue.clear();
    });
    connect(&m_socket, &QLocalSocket::readyRead, this, &Player::read);
    m_retry.setInterval(40);
    connect(&m_retry, &QTimer::timeout, this, &Player::connectSocket);
    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, [this] {
        if (!m_paused && !Launcher::instance()->busy())
            send({QStringLiteral("get_property"), QStringLiteral("time-pos")});
    });
    connect(Launcher::instance(), &Launcher::stateChanged, this, &Player::gameStateChanged);
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        if (m_proc) {
            m_proc->disconnect(this);
            m_proc->terminate();
            m_proc->waitForFinished(1000);
        }
        QFile::remove(m_socketPath);
        QFile::remove(m_socketPath + QStringLiteral(".m3u8"));
    });
}

bool Player::available()
{
    return !QStandardPaths::findExecutable(QStringLiteral("mpv")).isEmpty();
}

// "03 - A Song.flac" reads better as the tag; without tags, the file's name.
QString Player::title() const
{
    return !m_title.isEmpty() ? m_title : QFileInfo(m_file).completeBaseName();
}

bool Player::start(const QStringList &args)
{
    if (m_proc)
        stop();
    const QString mpv = QStandardPaths::findExecutable(QStringLiteral("mpv"));
    if (mpv.isEmpty()) {
        Nav::instance()->showToast(QStringLiteral("Install mpv to play music and videos"));
        return false;
    }
    QFile::remove(m_socketPath);
    auto *p = new QProcess(this);
    m_proc = p;
    p->setProgram(mpv);
    p->setArguments(QStringList{QStringLiteral("--no-terminal"), QStringLiteral("--input-ipc-server=") + m_socketPath}
                    + QProcess::splitCommand(qEnvironmentVariable("YUKILAUNCH_MPV_ARGS")) + args); // the tests: no sound, no window
    p->setStandardOutputFile(QProcess::nullDevice());
    p->setStandardErrorFile(QProcess::nullDevice());
    p->setChildProcessModifier([] { ::prctl(PR_SET_PDEATHSIG, SIGTERM); }); // never outlives the launcher
    connect(p, &QProcess::finished, this, [this, p](int code) {
        if (m_proc == p) {
            if (m_video)
                qInfo("yukilaunch: video ended (exit %d)", code);
            ended();
        }
        p->deleteLater();
    });
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart || m_proc != p)
            return;
        Nav::instance()->showToast(QStringLiteral("Couldn't start mpv"));
        ended();
        p->deleteLater();
    });
    p->start();
    m_tries = 0;
    m_retry.start();
    return true;
}

void Player::connectSocket()
{
    if (m_socket.state() == QLocalSocket::ConnectedState || !m_proc || ++m_tries > 250) { // 10 s
        m_retry.stop();
        return;
    }
    if (m_socket.state() == QLocalSocket::UnconnectedState && QFileInfo::exists(m_socketPath))
        m_socket.connectToServer(m_socketPath);
}

void Player::send(const QJsonArray &command)
{
    const QByteArray line = QJsonDocument(QJsonObject{{QStringLiteral("command"), command},
                                                      {QStringLiteral("request_id"), command.at(1) == QStringLiteral("time-pos") ? 7 : 0}})
                                .toJson(QJsonDocument::Compact) + '\n';
    if (m_socket.state() == QLocalSocket::ConnectedState)
        m_socket.write(line);
    else if (m_proc && command.at(0) != QStringLiteral("get_property"))
        m_queue << line;
}

void Player::read()
{
    while (m_socket.canReadLine()) {
        const QJsonObject o = QJsonDocument::fromJson(m_socket.readLine()).object();
        if (o.value(QStringLiteral("request_id")).toInt() == 7 && o.value(QStringLiteral("data")).isDouble()) {
            m_position = o.value(QStringLiteral("data")).toDouble();
            emit positionChanged();
            continue;
        }
        const QString event = o.value(QStringLiteral("event")).toString();
        if (event != u"property-change")
            continue;
        const QJsonValue data = o.value(QStringLiteral("data"));
        switch (o.value(QStringLiteral("id")).toInt()) {
        case 1: {
            const int i = data.toInt(-1);
            if (!m_music || i < 0 || i >= m_files.size() || (i == m_index && !m_file.isEmpty()))
                break;
            m_index = i;
            m_file = m_files[i];
            m_title.clear();
            m_artist.clear();
            m_position = m_duration = 0;
            emit changed();
            emit positionChanged();
            break;
        }
        case 2:
            m_paused = data.toBool();
            emit changed();
            break;
        case 3: {
            const QJsonObject tags = data.toObject();
            m_title.clear();
            m_artist.clear();
            for (auto it = tags.begin(); it != tags.end(); ++it) { // TITLE in FLAC and Ogg, title in MP3
                if (it.key().compare(u"title", Qt::CaseInsensitive) == 0)
                    m_title = it.value().toString().trimmed();
                else if (it.key().compare(u"artist", Qt::CaseInsensitive) == 0)
                    m_artist = it.value().toString().trimmed();
            }
            emit changed();
            break;
        }
        case 4:
            m_duration = data.toDouble();
            emit positionChanged();
            break;
        }
    }
}

void Player::ended()
{
    const bool wasVideo = m_video;
    m_proc.clear();
    m_retry.stop();
    m_tick.stop();
    m_queue.clear();
    m_socket.abort();
    QFile::remove(m_socketPath);
    QFile::remove(m_socketPath + QStringLiteral(".m3u8"));
    m_music = m_video = m_paused = m_pausedForGame = false;
    m_file.clear();
    m_title.clear();
    m_artist.clear();
    m_position = m_duration = 0;
    m_index = -1;
    if (wasVideo)
        Launcher::instance()->externalEnded();
    emit changed();
    emit positionChanged();
}

void Player::playMusic(const QStringList &files, int start)
{
    if (files.isEmpty())
        return;
    stop();
    // the playlist goes in a file: a big folder is too long for a command line
    const QString list = m_socketPath + QStringLiteral(".m3u8");
    QFile f(list);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    f.write("#EXTM3U\n");
    for (const QString &file : files)
        f.write(file.toUtf8() + '\n');
    f.close();
    start = std::clamp(start, 0, int(files.size()) - 1);
    if (!this->start({QStringLiteral("--no-video"), QStringLiteral("--no-config"), QStringLiteral("--gapless-audio=yes"),
                      QStringLiteral("--audio-client-name=YukiLaunch"), QStringLiteral("--playlist-start=%1").arg(start),
                      QStringLiteral("--playlist=") + list}))
        return;
    m_files = files;
    m_index = start;
    m_music = true;
    m_file = files[start];
    m_tick.start();
    emit changed();
}

void Player::playVideo(const QString &file)
{
    if (Launcher::instance()->busy())
        return;
    const QString data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/yukilaunch/video");
    QDir().mkpath(data);
    if (!start({QStringLiteral("--fs"), QStringLiteral("--hwdec=auto-safe"), QStringLiteral("--title=") + QFileInfo(file).completeBaseName(),
                QStringLiteral("--osd-duration=2000"), QStringLiteral("--save-position-on-quit"),
                QStringLiteral("--watch-later-dir=") + data, QStringLiteral("--"), file}))
        return;
    m_video = true;
    Launcher::instance()->externalStarted(QFileInfo(file).completeBaseName());
    emit changed();
}

void Player::videoAction(const QString &a)
{
    const auto seek = [this](int s) { send({QStringLiteral("osd-msg-bar"), QStringLiteral("seek"), s}); };
    if (a == u"accept")
        send({QStringLiteral("osd-msg-bar"), QStringLiteral("cycle"), QStringLiteral("pause")});
    else if (a == u"left" || a == u"right")
        seek(a == u"left" ? -10 : 10);
    else if (a == u"pageUp" || a == u"pageDown")
        seek(a == u"pageUp" ? -60 : 60);
    else if (a == u"prevSystem" || a == u"nextSystem")
        seek(a == u"prevSystem" ? -300 : 300);
    else if (a == u"up" || a == u"down")
        send({QStringLiteral("osd-msg-bar"), QStringLiteral("add"), QStringLiteral("volume"), a == u"up" ? 5 : -5});
    else if (a == u"favorite")
        send({QStringLiteral("osd-msg-bar"), QStringLiteral("cycle"), QStringLiteral("sub")});
    else if (a == u"systems")
        send({QStringLiteral("osd-msg-bar"), QStringLiteral("cycle"), QStringLiteral("audio")});
    else if (a == u"back" || a == u"menu") {
        if (m_socket.state() == QLocalSocket::ConnectedState)
            send({QStringLiteral("quit-watch-later")}); // goes on from here next time
        else if (m_proc)
            m_proc->terminate(); // never got that far: the way out must work anyway
    }
}

void Player::togglePause()
{
    if (music())
        send({QStringLiteral("cycle"), QStringLiteral("pause")});
}

void Player::next()
{
    if (music())
        send({QStringLiteral("playlist-next"), QStringLiteral("force")}); // past the last one: the end
}

void Player::previous()
{
    if (!music())
        return;
    if (m_position > 4 || m_index == 0)
        send({QStringLiteral("seek"), 0, QStringLiteral("absolute")});
    else
        send({QStringLiteral("playlist-prev")});
    m_position = 0;
    emit positionChanged();
}

void Player::stop()
{
    if (!m_proc)
        return;
    QProcess *p = m_proc;
    ended(); // m_proc is clear now, so its end is not taken for the next one's
    p->terminate();
}

// A game has the sound to itself unless the user wants the music on (media/music_in_games).
void Player::gameStateChanged()
{
    if (!music())
        return;
    const bool busy = Launcher::instance()->busy();
    if (busy && !m_paused && !Config::instance()->flag(QStringLiteral("media/music_in_games"), false)) {
        m_pausedForGame = true;
        send({QStringLiteral("set_property"), QStringLiteral("pause"), true});
    } else if (!busy && m_pausedForGame) {
        m_pausedForGame = false;
        send({QStringLiteral("set_property"), QStringLiteral("pause"), false});
    }
}
