#include "windows.h"
#include "config.h"
#include "launcher.h"
#include "nav.h"

#include <QDir>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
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
    connect(Launcher::instance(), &Launcher::stateChanged, this, [this] {
        const QString s = Launcher::instance()->state();
        if (s == u"running")
            setShown(false);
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
    if (key.isEmpty() || key.startsWith(QStringLiteral("screens/")) || key.startsWith(QStringLiteral("esde/"))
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
    const Config *cfg = Config::instance();
    const QList<QScreen *> screens = QGuiApplication::screens();
    QList<QScreen *> internal, external;
    for (QScreen *s : screens)
        (isExternal(s) ? external : internal) << s;
    const bool preferExternal = cfg->flag(QStringLiteral("screens/prefer_external"), true);

    const bool dual = m_layout == u"dual"
        || (m_layout == u"auto" && internal.size() >= 2 && (external.isEmpty() || !preferExternal));

    QString names;
    for (QScreen *s : screens)
        names += s->name() + QStringLiteral(" %1x%2 ").arg(s->geometry().width()).arg(s->geometry().height());
    qInfo("yukilaunch: screens: %s-> %s layout", qPrintable(names), dual ? "dual" : "single");

    Nav::instance()->setDual(dual);
    Nav::instance()->setCross(false); // a layout that is a cross says so itself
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
        QScreen *s = byName(cfg->value(QStringLiteral("screens/single")));
        if (!s && preferExternal && !external.isEmpty())
            s = external.first();
        if (!s)
            s = QGuiApplication::primaryScreen();
        create(QStringLiteral("Single"), s, 0);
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
    QObject *obj = comp.isReady() ? comp.create() : nullptr;
    auto *win = qobject_cast<QQuickWindow *>(obj);
    if (!win && !themed.isEmpty()) { // a broken theme must not leave the user without a window to change it in
        qWarning("yukilaunch: the layout's %s.qml failed, using the built-in one: %s", qPrintable(role), qPrintable(comp.errorString()));
        delete obj;
        QQmlComponent builtin(m_engine);
        builtin.loadFromModule("Yuki", role);
        obj = builtin.isReady() ? builtin.create() : nullptr;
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
    if (screen)
        win->setScreen(screen);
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

void WindowManager::setShown(bool shown)
{
    for (const auto &w : std::as_const(m_windows)) {
        if (!w)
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
        if (!m_windows[i])
            continue;
        const QString file = QStringLiteral("%1/%2%3.png").arg(dir, prefix, m_roles[i].toLower());
        const QImage img = m_windows[i]->grabWindow();
        ok = !img.isNull() && img.save(file) && ok;
        qInfo("yukilaunch: screenshot %s (%dx%d)", qPrintable(file), img.width(), img.height());
    }
    return ok;
}
