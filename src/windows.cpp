#include "windows.h"
#include "config.h"
#include "launcher.h"
#include "nav.h"
#include "panel.h"

#include <QDir>
#include <QGuiApplication>
#include <QLocalSocket>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScreen>

static bool isExternal(const QScreen *s)
{
    const QString n = s->name().toUpper();
    return n.startsWith(u"HDMI") || n.startsWith(u"DP") || n.startsWith(u"DISPLAYPORT") || n.startsWith(u"DVI")
        || n.startsWith(u"VGA");
}

static QScreen *byName(const QString &name)
{
    if (name.isEmpty())
        return nullptr;
    for (QScreen *s : QGuiApplication::screens())
        if (s->name() == name)
            return s;
    return nullptr;
}

WindowManager::WindowManager(QQmlEngine *engine, const QString &layout, QSize windowed, QObject *parent)
    : QObject(parent), m_engine(engine), m_layout(layout), m_windowed(windowed)
{
    if (m_layout.isEmpty())
        m_layout = Config::instance()->value(QStringLiteral("screens/layout"), QStringLiteral("auto"));
    m_swapped = Config::instance()->flag(QStringLiteral("screens/swap"), false);

    m_rebuild.setSingleShot(true);
    m_rebuild.setInterval(800); // outputs come and go in bursts while a dock connects
    connect(&m_rebuild, &QTimer::timeout, this, [this] {
        if (Launcher::instance()->busy())
            m_rebuild.start(); // after the game
        else
            build();
    });
    if (m_windowed.isEmpty()) {
        connect(qApp, &QGuiApplication::screenAdded, &m_rebuild, qOverload<>(&QTimer::start));
        connect(qApp, &QGuiApplication::screenRemoved, &m_rebuild, qOverload<>(&QTimer::start));
    }
    // Settings: rebuilding makes every size and colour new. Later, not now: the change can come from a tap in a window
    // this deletes, and stepping through values should not rebuild for each one.
    m_apply.setSingleShot(true);
    m_apply.setInterval(200);
    connect(&m_apply, &QTimer::timeout, this, [this] {
        if (Launcher::instance()->busy())
            m_rebuild.start();
        else
            build();
    });
    connect(Config::instance(), &Config::valueChanged, this, &WindowManager::settingChanged);
    connect(Nav::instance(), &Nav::swapScreensRequested, this, [this] {
        Config::instance()->setUserValue(QStringLiteral("screens/swap"), m_swapped ? QStringLiteral("false") : QStringLiteral("true"));
    });
    connect(Launcher::instance(), &Launcher::aboutToStart, this, &WindowManager::focusGameScreen);
    connect(GamePanel::instance(), &GamePanel::activeChanged, this, [this] { showPanel(GamePanel::instance()->active()); });
    connect(Launcher::instance(), &Launcher::stateChanged, this, [this] {
        const QString s = Launcher::instance()->state();
        if (s == u"running")
{
            setShown(false);
            if (GamePanel::instance()->active()) // hiding a window can move the focus to the one that stays
                QTimer::singleShot(100, this, &WindowManager::focusGameScreen);
        }
        else if (s.isEmpty())
            setShown(true);
    });
}

void WindowManager::settingChanged(const QString &key)
{
    const Config *cfg = Config::instance();
    if (key.isEmpty() || key == u"screens/layout") // from now on over --layout
        m_layout = cfg->value(QStringLiteral("screens/layout"), QStringLiteral("auto"));
    m_swapped = cfg->flag(QStringLiteral("screens/swap"), false);
    if (key.isEmpty() || key.startsWith(QStringLiteral("screens/"))
        || key == u"general/theme" || key == u"general/layout" || key == u"general/scale" || key == u"general/logos")
        m_apply.start();
}

WindowManager::~WindowManager()
{
    clear();
}

void WindowManager::clear()
{
    for (const auto &w : std::as_const(m_windows))
        delete w.data();
    m_windows.clear();
    m_roles.clear();
}

void WindowManager::build()
{
    clear();
    Config *cfg = Config::instance();
    const QList<QScreen *> screens = QGuiApplication::screens();
    QList<QScreen *> internal, external;
    for (QScreen *s : screens)
        (isExternal(s) ? external : internal) << s;
    const bool preferExternal = cfg->flag(QStringLiteral("screens/prefer_external"), true);

    const bool dual = m_layout == u"dual"
        || (m_layout == u"auto" && internal.size() >= 2 && (external.isEmpty() || !preferExternal));

    QScreen *single = byName(cfg->value(QStringLiteral("screens/single")));
    if (!single && preferExternal && !external.isEmpty())
        single = external.first();
    if (!single)
        single = QGuiApplication::primaryScreen();
    const QSize size = !m_windowed.isEmpty() ? m_windowed : single ? single->geometry().size() : QSize();
    cfg->setScreens(dual, size.isEmpty() ? 0 : qreal(size.width()) / size.height());

    QString names;
    for (QScreen *s : screens)
        names += s->name() + QStringLiteral(" %1x%2 ").arg(s->geometry().width()).arg(s->geometry().height());
    qInfo("yukilaunch: screens: %s-> %s layout, theme %s", qPrintable(names), dual ? "dual" : "single", qPrintable(cfg->layout()));

    Nav::instance()->setDual(dual);
    Nav::instance()->resetLayout(); // a layout that is a cross, or has tiles in columns, says so itself
    if (dual) {
        QList<QScreen *> pool = internal.size() >= 2 ? internal : screens;
        QScreen *top = byName(cfg->value(QStringLiteral("screens/top")));
        QScreen *bottom = byName(cfg->value(QStringLiteral("screens/bottom")));
        if (!top)
            top = pool.value(0, QGuiApplication::primaryScreen());
        if (!bottom || bottom == top) {
            pool.removeAll(top);
            bottom = pool.value(0, top); // one screen: both windows on it (testing)
        }
        if (m_swapped)
            std::swap(top, bottom);
        create(QStringLiteral("Top"), top, 0);
        create(QStringLiteral("Bottom"), bottom, 1);
    } else {
        create(QStringLiteral("Single"), single, 0);
    }
}

QQuickWindow *WindowManager::create(const QString &role, QScreen *screen, int slot)
{
    QQmlComponent comp(m_engine);
    const QUrl themed = Config::instance()->themeQml(role + QStringLiteral(".qml"));
    if (!themed.isEmpty())
        comp.loadUrl(themed);
    else
        comp.loadFromModule("Yuki", role);
    // On its screen and at its size before anything in it is laid out: Units.px() is worked out once, and would go by the
    // first screen (the small panel of a docked device) otherwise.
    const QSize size = !m_windowed.isEmpty() ? m_windowed : screen ? screen->geometry().size() : QSize();
    const auto make = [&](QQmlComponent &c) -> QObject * {
        if (!c.isReady())
            return nullptr;
        QObject *o = c.beginCreate(m_engine->rootContext());
        if (auto *w = qobject_cast<QQuickWindow *>(o)) {
            if (screen)
                w->setScreen(screen);
            if (!size.isEmpty())
                w->resize(size);
        }
        c.completeCreate();
        if (c.isError()) {
            delete o;
            return nullptr;
        }
        return o;
    };
    QObject *obj = make(comp);
    auto *win = qobject_cast<QQuickWindow *>(obj);
    if (!win && !themed.isEmpty()) { // a broken theme must not leave the user without a window to change it in
        qWarning("yukilaunch: the layout's %s.qml failed, using the built-in one: %s", qPrintable(role), qPrintable(comp.errorString()));
        delete obj;
        QQmlComponent builtin(m_engine);
        builtin.loadFromModule("Yuki", role);
        obj = make(builtin);
        win = qobject_cast<QQuickWindow *>(obj);
    }
    if (!win) {
        qCritical("yukilaunch: cannot create the %s window: %s", qPrintable(role), qPrintable(comp.errorString()));
        delete obj;
        return nullptr;
    }
    // Hidden while a game runs: give the graphics memory back (it matters with 1 GB shared with the GPU).
    win->setPersistentGraphics(false);
    win->setPersistentSceneGraph(false);
    win->setTitle(role == u"Single" ? QStringLiteral("YukiLaunch") : QStringLiteral("YukiLaunch ") + role.toLower());
    if (!m_windowed.isEmpty()) {
        win->resize(m_windowed);
        if (screen)
            win->setPosition(screen->geometry().topLeft() + QPoint(40 + slot * (m_windowed.width() + 24), 40));
        win->show();
    } else {
        if (screen)
            win->setGeometry(screen->geometry());
        win->showFullScreen();
    }
    m_windows << win;
    m_roles << role;
    return win;
}

// sway opens a game on the screen with the focus, and RetroArch pauses without it: that must be the top screen, not the
// one touched last. Asked of sway itself, since a Wayland client cannot give the focus away.
void WindowManager::focusGameScreen() const
{
    const QString path = qEnvironmentVariable("SWAYSOCK");
    const int top = int(m_roles.indexOf(QStringLiteral("Top")));
    if (path.isEmpty() || top < 0 || !m_windows[top] || !m_windows[top]->screen())
        return;
    const QByteArray command = "focus output \"" + m_windows[top]->screen()->name().toUtf8() + '"';
    const quint32 head[2] = {quint32(command.size()), 0}; // length and RUN_COMMAND, in the machine's byte order
    QLocalSocket s;
    s.connectToServer(path);
    if (!s.waitForConnected(300))
        return qWarning("yukilaunch: sway does not answer: %s", qPrintable(s.errorString()));
    s.write("i3-ipc" + QByteArray(reinterpret_cast<const char *>(head), sizeof head) + command);
    if (!s.waitForReadyRead(300) || !s.readAll().contains("true"))
        qWarning("yukilaunch: sway could not focus %s", qPrintable(m_windows[top]->screen()->name()));
}

void WindowManager::showPanel(bool on)
{
    delete m_panel;
    const int i = int(m_roles.indexOf(QStringLiteral("Bottom")));
    if (!on || i < 0 || !m_windows[i])
        return;
    QQuickItem *page = m_windows[i]->contentItem();
    QQmlComponent comp(m_engine);
    comp.loadFromModule("Yuki", "GamePanel");
    auto *item = qobject_cast<QQuickItem *>(comp.beginCreate(qmlContext(m_windows[i]) ? qmlContext(m_windows[i]) : m_engine->rootContext()));
    if (!item) {
        qWarning("yukilaunch: no game menu: %s", qPrintable(comp.errorString()));
        return;
    }
    item->setParent(page);
    item->setParentItem(page);
    item->setZ(1000);
    item->setSize(page->size());
    comp.completeCreate();
    m_panel = item;
}

void WindowManager::setShown(bool shown)
{
    for (int i = 0; i < m_windows.size(); ++i) {
        QQuickWindow *w = m_windows[i];
        if (!w || (!shown && m_panel && m_roles[i] == u"Bottom"))
            continue;
        if (shown) {
            m_windowed.isEmpty() ? w->showFullScreen() : w->show();
            w->requestActivate();
        } else {
            w->hide();
            w->releaseResources();
        }
    }
}

bool WindowManager::screenshot(const QString &dir, const QString &prefix) const
{
    QDir().mkpath(dir);
    bool ok = !m_windows.isEmpty();
    for (int i = 0; i < m_windows.size(); ++i) {
        if (!m_windows[i] || !m_windows[i]->isVisible())
            continue;
        const QString file = QStringLiteral("%1/%2%3.png").arg(dir, prefix, m_roles[i].toLower());
        const QImage img = m_windows[i]->grabWindow();
        ok = !img.isNull() && img.save(file) && ok;
        qInfo("yukilaunch: screenshot %s (%dx%d)", qPrintable(file), img.width(), img.height());
    }
    return ok;
}
