#include "panel.h"
#include "config.h"
#include "library.h"
#include "nav.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QStandardPaths>
#include <csignal>

GamePanel *GamePanel::instance()
{
    static GamePanel *p = new GamePanel;
    return p;
}

GamePanel *GamePanel::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
    return instance();
}

GamePanel::GamePanel()
{
    m_poll.setInterval(2000);
    connect(&m_poll, &QTimer::timeout, this, &GamePanel::query);
    m_idle.setSingleShot(true);
    m_idle.setInterval(20000); // then only a faint line, not to draw the eye from the game
    connect(&m_idle, &QTimer::timeout, this, [this] {
        m_awake = false;
        m_question.clear();
        m_poll.stop();
        emit changed();
    });
    m_messageOff.setSingleShot(true);
    m_messageOff.setInterval(4000);
    connect(&m_messageOff, &QTimer::timeout, this, [this] {
        m_message.clear();
        emit changed();
    });
}

bool GamePanel::usesBothScreens(const QString &system)
{
    static const QStringList known{QStringLiteral("nds"), QStringLiteral("n3ds"), QStringLiteral("wiiu")};
    return Config::instance()->flag(QStringLiteral("two_screens/") + system, known.contains(system));
}

bool GamePanel::prepare(int gameId, esde::LaunchSpec *spec)
{
    m_controls = false;
    const Game &g = Library::instance()->game(gameId);
    if (!Nav::instance()->dual() || !Config::instance()->flag(QStringLiteral("screens/game_menu"), true)
        || g.system == u"tools" || usesBothScreens(g.system)) // tools: nothing there should be quit halfway
        return false;

    const QFileInfo file(g.path);
    m_stem = file.completeBaseName();
    m_contentDir = file.absolutePath();
    const Nav *nav = Nav::instance();
    m_game = nav->game();
    m_game.insert(QStringLiteral("name"), g.name);
    const System *sys = Library::instance()->realSystem(g.system); // not the collection it was started from
    m_game.insert(QStringLiteral("system"), sys ? sys->def.fullName : g.system);
    m_discs = 0;
    if (!QFileInfo(spec->program).fileName().startsWith(u"retroarch", Qt::CaseInsensitive))
        return true;

    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/yukilaunch");
    QDir().mkpath(dir);
    QFile extra(dir + QStringLiteral("/retroarch.cfg"));
    if (!extra.open(QIODevice::WriteOnly | QIODevice::Truncate) || extra.write("stdin_cmd_enable = \"true\"\n") < 0)
        return true;
    // the command may append a config itself: RetroArch takes several, with | between them
    const int i = int(spec->args.indexOf(QStringLiteral("--appendconfig")));
    if (i >= 0 && i + 1 < spec->args.size())
        spec->args[i + 1] += u'|' + extra.fileName();
    else
        spec->args = QStringList{QStringLiteral("--appendconfig"), extra.fileName()} + spec->args;
    m_controls = true;
    if (QFile list(g.path); file.suffix().compare(u"m3u", Qt::CaseInsensitive) == 0 && list.open(QIODevice::ReadOnly))
        for (const QByteArray &line : list.readAll().split('\n'))
            if (const QByteArray l = line.trimmed(); !l.isEmpty() && !l.startsWith('#'))
                ++m_discs;
    return true;
}

void GamePanel::started(QProcess *process, const QString &log)
{
    m_proc = process;
    m_log = log;
    m_paused = m_quitting = m_tray = false;
    m_stateDir.clear();
    m_question.clear();
    m_message.clear();
    m_saved = m_savingSince = {};
    m_active = true;
    emit activeChanged();
    wake();
}

void GamePanel::ended()
{
    if (!m_active)
        return;
    m_poll.stop();
    m_idle.stop();
    m_active = m_awake = false;
    m_proc = nullptr;
    emit activeChanged();
    emit changed();
}

void GamePanel::wake()
{
    if (!m_active)
        return;
    m_idle.start();
    if (m_awake)
        return;
    m_awake = true;
    if (m_controls)
        m_poll.start();
    query();
    emit changed();
}

void GamePanel::say(const QString &text)
{
    m_message = text;
    m_messageOff.start();
    emit changed();
}

void GamePanel::send(const QByteArray &commands)
{
    if (m_controls && m_proc && m_proc->state() == QProcess::Running)
        m_proc->write(commands);
}

void GamePanel::query()
{
    if (!m_controls)
        return;
    // the folder's answer has no line end of its own: the status after it marks where it stops
    send("GET_CONFIG_PARAM savestate_directory\nGET_STATUS\n");
    QTimer::singleShot(300, this, &GamePanel::read);
}

void GamePanel::read()
{
    if (!m_active)
        return;
    QFile f(m_log);
    if (!f.open(QIODevice::ReadOnly))
        return;
    f.seek(std::max<qint64>(0, f.size() - 16384));
    const QString tail = QString::fromUtf8(f.readAll());
    static const QRegularExpression re(QStringLiteral("GET_CONFIG_PARAM savestate_directory ([^\\n]*?)GET_STATUS (PLAYING|PAUSED|CONTENTLESS)"));
    QRegularExpressionMatch last;
    for (auto it = re.globalMatch(tail); it.hasNext();)
        last = it.next();
    if (last.hasMatch()) {
        m_stateDir = last.captured(1);
        m_paused = last.captured(2) == u"PAUSED";
    }
    m_saved = newestState();
    if (m_savingSince.isValid()) { // say it only once the file is there
        if (m_saved.isValid() && m_saved >= m_savingSince) {
            m_savingSince = {};
            say(QStringLiteral("Restore point created"));
        } else if (m_savingSince.secsTo(QDateTime::currentDateTime()) >= 5) {
            m_savingSince = {};
            say(QStringLiteral("No restore point was made. Some games can't."));
        }
    }
    emit changed();
}

// <game>.state, .state1 ... in RetroArch's folder, in its folder for the core, or next to the game.
QDateTime GamePanel::newestState() const
{
    QStringList dirs{m_contentDir};
    if (!m_stateDir.isEmpty()) {
        dirs << m_stateDir;
        for (const QFileInfo &d : QDir(m_stateDir).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot))
            dirs << d.filePath();
    }
    static const QRegularExpression slot(QStringLiteral("^\\.state\\d*$")); // not .state.auto, .state.png
    QDateTime newest;
    for (const QString &d : std::as_const(dirs))
        for (const QFileInfo &f : QDir(d).entryInfoList(QDir::Files))
            if (f.fileName().startsWith(m_stem) && slot.match(f.fileName().mid(m_stem.size())).hasMatch()
                && (!newest.isValid() || f.lastModified() > newest))
                newest = f.lastModified();
    return newest;
}

QString GamePanel::restorePoint() const
{
    if (!m_saved.isValid())
        return {};
    const QString time = m_saved.toString(Config::instance()->flag(QStringLiteral("general/clock24"), true) ? QStringLiteral("HH:mm") : QStringLiteral("h:mm ap"));
    return m_saved.date() == QDate::currentDate() ? QStringLiteral("Today, ") + time
                                                  : QLocale().toString(m_saved.date(), QLocale::ShortFormat) + QStringLiteral(", ") + time;
}

QString GamePanel::question() const
{
    if (m_question == u"save")
        return QStringLiteral("Replace the restore point from %1?").arg(restorePoint());
    if (m_question == u"load")
        return QStringLiteral("Go back to the restore point from %1? What you did since is lost.").arg(restorePoint());
    if (m_question == u"reset")
        return QStringLiteral("Start the game over? Anything you haven't saved is lost.");
    if (m_question == u"force")
        return QStringLiteral("The game isn't closing. Force it to stop? Anything it hasn't saved is lost.");
    if (m_question == u"quit")
        return QStringLiteral("Quit the game? Anything you haven't saved is lost.");
    return {};
}

QString GamePanel::answer() const
{
    return m_question == u"save"  ? QStringLiteral("Replace")
         : m_question == u"load"  ? QStringLiteral("Go back")
         : m_question == u"reset" ? QStringLiteral("Reset")
         : m_question == u"force" ? QStringLiteral("Force")
                                  : QStringLiteral("Quit");
}

void GamePanel::press(const QString &id)
{
    if (!m_active)
        return;
    const bool asleep = !m_awake;
    wake();
    if (asleep)
        return; // the first touch only wakes it: nobody aims at buttons they can't see
    if (id == u"no") {
        m_question.clear();
    } else if (id == u"yes") {
        const QString q = m_question;
        m_question.clear();
        run(q);
    } else if (m_question.isEmpty()) {
        if (id == u"load" && !m_saved.isValid())
            return;
        if (id == u"quit" && m_quitting)
            m_question = QStringLiteral("force");
        else if (id == u"load" || id == u"reset" || id == u"quit" || (id == u"save" && m_saved.isValid()))
            m_question = id;
        else
            run(id);
    }
    emit changed();
}

void GamePanel::run(const QString &id)
{
    if (id == u"quit" || id == u"force")
        return quit(id == u"force");
    if (id == u"nextDisc" || id == u"prevDisc")
        return changeDisc(id == u"nextDisc" ? "DISK_NEXT\n" : "DISK_PREV\n");
    static const QHash<QString, QByteArray> commands{
        {QStringLiteral("save"), "SAVE_STATE\n"},     {QStringLiteral("load"), "LOAD_STATE\n"},
        {QStringLiteral("pause"), "PAUSE_TOGGLE\n"},  {QStringLiteral("forward"), "FAST_FORWARD\n"},
        {QStringLiteral("reset"), "RESET\n"},         {QStringLiteral("screenshot"), "SCREENSHOT\n"},
        {QStringLiteral("menu"), "MENU_TOGGLE\n"}};
    if (!commands.contains(id))
        return;
    send(commands.value(id));
    if (id == u"save") {
        // file systems keep times more coarsely than the clock
        m_savingSince = QDateTime::currentDateTime().addMSecs(-50);
    }
    QTimer::singleShot(200, this, &GamePanel::query);
}

// As by hand: open the tray, change, close it. The game has to see the open tray, so not all at once.
void GamePanel::changeDisc(const QByteArray &command)
{
    if (m_tray || m_discs < 2)
        return;
    m_tray = true;
    const QPointer<QProcess> p = m_proc;
    const auto later = [this, p](int ms, const QByteArray &c, bool last) {
        QTimer::singleShot(ms, this, [this, p, c, last] {
            if (!p || p != m_proc)
                return;
            send(c);
            if (last)
                m_tray = false;
        });
    };
    send("DISK_EJECT_TOGGLE\n");
    later(700, command, false);
    later(1400, "DISK_EJECT_TOGGLE\n", true);
    say(QStringLiteral("Changing the disc: see the top screen"));
}

// The process and everything it started: scripts (ports, AppImages) run the game as a child, which would stay.
static QList<qint64> tree(qint64 root)
{
    QMultiHash<qint64, qint64> children;
    for (const QString &pid : QDir(QStringLiteral("/proc")).entryList(QDir::Dirs)) {
        QFile f(QStringLiteral("/proc/") + pid + QStringLiteral("/stat"));
        if (!pid[0].isDigit() || !f.open(QIODevice::ReadOnly))
            continue;
        const QByteArray stat = f.readAll();
        const QList<QByteArray> after = stat.mid(stat.lastIndexOf(')') + 2).split(' '); // state, parent
        if (after.size() > 1)
            children.insert(after[1].toLongLong(), pid.toLongLong());
    }
    QList<qint64> out{root};
    for (int i = 0; i < out.size(); ++i)
        out << children.values(out[i]);
    return out;
}

void GamePanel::quit(bool force)
{
    if (!m_proc || m_proc->processId() <= 0)
        return;
    const auto signalAll = [this](int sig) {
        if (m_proc && m_proc->processId() > 0)
            for (qint64 pid : tree(m_proc->processId()))
                ::kill(pid_t(pid), sig);
    };
    if (force)
        return signalAll(SIGKILL);
    m_quitting = true;
    say(QStringLiteral("Closing the game…"));
    if (!m_controls)
        return signalAll(SIGTERM);
    send("QUIT\n");
    const QPointer<QProcess> p = m_proc;
    QTimer::singleShot(500, this, [this, p] { // where RetroArch wants its quit key twice
        if (p && p == m_proc)
            send("QUIT\n");
    });
    QTimer::singleShot(5000, this, [p, signalAll, this] {
        if (p && p == m_proc)
            signalAll(SIGTERM);
    });
}
