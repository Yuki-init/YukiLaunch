// YukiLaunch: a game launcher for handhelds, from 3.5" 640x480 panels to 1440p monitors and dual-screen devices.
#include "config.h"
#include "downloads.h"
#include "device.h"
#include "esde.h"
#include "extras.h"
#include "input.h"
#include "launcher.h"
#include "library.h"
#include "media.h"
#include "nav.h"
#include "panel.h"
#include "player.h"
#include "power.h"
#include "search.h"
#include "settings.h"
#include "store.h"
#include "windows.h"

#include <QCommandLineParser>
#include <QFileInfo>
#include <QGuiApplication>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QQmlNetworkAccessManagerFactory>
#include <QStandardPaths>
#include <QQmlEngine>
#include <QTextStream>
#include <QTimer>
#include <cstdio>
#include <unistd.h>
#include <vector>

static constexpr int kRestart = 1000; // run()'s result for the menu's Restart: no real exit code is above 255
static constexpr char kRestarted[] = "YUKILAUNCH_RESTARTED";

// The store's covers, kept between visits.
class CoverCache : public QQmlNetworkAccessManagerFactory
{
public:
    QNetworkAccessManager *create(QObject *parent) override
    {
        auto *net = new QNetworkAccessManager(parent);
        auto *cache = new QNetworkDiskCache(net);
        cache->setCacheDirectory(QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/yukilaunch/store"));
        cache->setMaximumCacheSize(50 << 20);
        net->setCache(cache);
        return net;
    }
};

static int run(int argc, char *argv[])
{
    // Qt Quick sizes its texture atlas (glyphs, small images) to the next power of two above the window: 4096 px
    // wide at 1440p, 32 MB of GPU memory. 1024x1024 holds what a launcher needs (measured: tests/bench/compare.sh).
    if (!qEnvironmentVariableIsSet("QSG_ATLAS_WIDTH"))
        qputenv("QSG_ATLAS_WIDTH", "1024");
    if (!qEnvironmentVariableIsSet("QSG_ATLAS_HEIGHT"))
        qputenv("QSG_ATLAS_HEIGHT", "1024");
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("yukilaunch"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("YukiLaunch"));
    QGuiApplication::setApplicationVersion(QStringLiteral(YUKI_VERSION));
    QGuiApplication::setDesktopFileName(QStringLiteral("yukilaunch")); // the Wayland app_id

    QCommandLineParser p;
    p.setApplicationDescription(QStringLiteral("YukiLaunch, a game launcher that reads ES-DE's systems, gamelists and media."));
    p.addHelpOption();
    p.addVersionOption();
    const QCommandLineOption layoutOpt(QStringLiteral("layout"), QStringLiteral("Screen layout: auto, single or dual."), QStringLiteral("layout"));
    const QCommandLineOption windowedOpt(QStringLiteral("windowed"), QStringLiteral("Windows of this size instead of fullscreen, e.g. 640x480 (for testing; dual gives two)."), QStringLiteral("WxH"));
    const QCommandLineOption homeOpt(QStringLiteral("esde-home"), QStringLiteral("ES-DE's data folder (default $ESDE_APPDATA_DIR or ~/ES-DE)."), QStringLiteral("dir"));
    const QCommandLineOption romOpt(QStringLiteral("rom-dir"), QStringLiteral("ROM folder, over ES-DE's ROMDirectory setting."), QStringLiteral("dir"));
    const QCommandLineOption mediaOpt(QStringLiteral("media-dir"), QStringLiteral("Media folder, over ES-DE's MediaDirectory setting."), QStringLiteral("dir"));
    const QCommandLineOption setOpt(QStringLiteral("set"), QStringLiteral("A setting, as in config.ini: section/key=value. Repeatable."), QStringLiteral("key=value"));
    const QCommandLineOption dryOpt(QStringLiteral("dry-run"), QStringLiteral("Print launch commands instead of running them."));
    const QCommandLineOption viewOpt(QStringLiteral("view"), QStringLiteral("Start in this view: systems, games, search, settings, settings:<page> (appearance, controls, ...) or media:<kind> (music, video, photo)."), QStringLiteral("view"));
    const QCommandLineOption systemOpt(QStringLiteral("system"), QStringLiteral("Start on this system (ES-DE name, e.g. snes)."), QStringLiteral("name"));
    const QCommandLineOption gameOpt(QStringLiteral("game"), QStringLiteral("Start on this game (index in the list)."), QStringLiteral("n"));
    const QCommandLineOption shotOpt(QStringLiteral("screenshot"), QStringLiteral("Save each window to DIR/<prefix><role>.png once loaded, then quit."), QStringLiteral("dir"));
    const QCommandLineOption prefixOpt(QStringLiteral("shot-prefix"), QStringLiteral("File name prefix for --screenshot."), QStringLiteral("prefix"));
    const QCommandLineOption actionsOpt(QStringLiteral("actions"), QStringLiteral("Comma-separated input actions to play once loaded (testing), e.g. down,down,accept."), QStringLiteral("list"));
    p.addOptions({actionsOpt, layoutOpt, windowedOpt, homeOpt, romOpt, mediaOpt, setOpt, dryOpt, viewOpt, systemOpt, gameOpt, shotOpt, prefixOpt});
    p.process(app);
    // after a restart, --view, --actions and --screenshot (start state, tests) are not played again
    const bool restarted = qEnvironmentVariableIsSet(kRestarted);
    qunsetenv(kRestarted);

    Config::instance()->load(p.values(setOpt));
    Library *lib = Library::instance();
    lib->setOverrides(p.value(homeOpt), p.value(romOpt), p.value(mediaOpt));
    Nav *nav = Nav::instance();
    Launcher::instance()->setDryRun(p.isSet(dryOpt));
    power::setDryRun(p.isSet(dryOpt));
    Device::instance();
    Extras::instance();
    Input *input = Input::instance();
    input->init();
    QObject::connect(input, &Input::action, nav, &Nav::action);
    QObject::connect(nav, &Nav::restartRequested, &app, [] { QCoreApplication::exit(kRestart); });

    QSize windowed;
    if (p.isSet(windowedOpt)) {
        const QStringList wh = p.value(windowedOpt).split(u'x');
        if (wh.size() == 2)
            windowed = QSize(wh[0].toInt(), wh[1].toInt());
    }

    CoverCache covers;
    QQmlEngine engine;
    engine.setNetworkAccessManagerFactory(&covers);
    QObject::connect(&engine, &QQmlEngine::quit, &app, &QCoreApplication::quit);
    WindowManager wm(&engine, p.value(layoutOpt), windowed);

    bool first = true;
    QObject::connect(lib, &Library::loaded, &app, [&] {
        if (!first)
            return;
        first = false;
        Downloads::instance()->start();
        if (restarted)
            return;
        nav->start(p.value(viewOpt), p.value(systemOpt), p.isSet(gameOpt) ? p.value(gameOpt).toInt() : -1);
        const QStringList actions = p.value(actionsOpt).split(u',', Qt::SkipEmptyParts);
        int delay = 0;
        for (const QString &a : actions) {
            delay += 60;
            QTimer::singleShot(delay, nav, [nav, a] {
                nav->action(a.trimmed());
                QTextStream out(stdout);
                out << "after " << a.trimmed() << ": view=" << nav->view()
                                    << " system=" << nav->system().value(QStringLiteral("name")).toString()
                                    << " game=" << nav->game().value(QStringLiteral("name")).toString();
                if (nav->menuOpen())
                    out << " menu=" << nav->menuItems().value(nav->menuIndex()).toMap().value(QStringLiteral("id")).toString();
                if (nav->cross())
                    out << " section=" << nav->section() << " row=" << nav->settingsRow();
                if (const Media *m = Media::instance(); m->isOpen() || nav->onMedia())
                    out << " media=" << m->kind() << "/" << m->title() << " > "
                        << m->rows().value(m->index()).toMap().value(QStringLiteral("name")).toString()
                        << (m->photo().isEmpty() ? QString() : QStringLiteral(" photo %1/%2 x%3").arg(m->photoNumber()).arg(m->photoCount()).arg(m->zoom()));
                if (const Player *pl = Player::instance(); pl->music())
                    out << (pl->paused() ? " paused=" : " playing=") << pl->title() << " by " << pl->artist();
                if (const Extras *x = Extras::instance(); !x->picture().isEmpty() || !x->playing().isEmpty())
                    out << " picture=" << x->picture().fileName() << " sound=" << QFileInfo(x->playing()).fileName();
                if (const Search *s = Search::instance(); s->isOpen())
                    out << " search='" << s->query() << "' matches=" << s->total() << (s->onResults() ? " on results " : " on keys ")
                        << (s->onResults() ? s->index() : s->key());
                if (const Store *s = Store::instance(); s->isOpen())
                    out << " store=" << s->page() << (s->busy() ? " busy" : "") << " title='" << s->title() << "' text='" << s->text() << "' row=" << s->index()
                        << " of=" << (s->page() == u"home" ? int(s->places().size()) : s->count()) << " place='" << s->places().value(s->index()).toMap().value(QStringLiteral("name")).toString()
                        << "' item='" << s->game().value(QStringLiteral("name")).toString() << "' status=" << s->game().value(QStringLiteral("status")).toString()
                        << " error='" << s->error() << "' question='" << s->question() << "' code=" << s->code();
                if (const GamePanel *gp = GamePanel::instance(); gp->active())
                    out << " panel=" << (gp->controls() ? "retroarch" : "quit only") << (gp->paused() ? " paused" : "")
                        << " restore='" << gp->restorePoint() << "' message='" << gp->message() << "' question='" << gp->question() << "'";
                if (Settings::instance()->isOpen())
                    out << " settings=" << Settings::instance()->title() << " > " << Settings::instance()->label();
                out << Qt::endl;
            });
        }
        if (p.isSet(shotOpt)) {
            // time for asynchronous image loads and the page fades
            QTimer::singleShot(delay + 1200, &app, [&] {
                const bool ok = wm.screenshot(p.value(shotOpt), p.value(prefixOpt));
                QCoreApplication::exit(ok ? 0 : 1);
            });
        } else if (!actions.isEmpty()) {
            QTimer::singleShot(delay + 800, &app, [] { QCoreApplication::exit(0); });
        }
    });

    wm.build();
    lib->reload();
    return app.exec();
}

int main(int argc, char *argv[])
{
    // Qt removes the arguments it handles (-platform ...) from argv: keep them all for a restart
    std::vector<char *> args(argv, argv + argc);
    args.push_back(nullptr);
    const int code = run(argc, argv);
    if (code != kRestart)
        return code;
    // Restart: the same process starts over, so the session (gamescope, sway) waiting on it carries on. Looked up by
    // name again: after an update this is the new version.
    qInfo("yukilaunch: restarting");
    qputenv(kRestarted, "1");
    execvp(args[0], args.data());
    perror("yukilaunch: restart");
    return 1; // a failure, so that a session with Restart=on-failure starts it again
}
