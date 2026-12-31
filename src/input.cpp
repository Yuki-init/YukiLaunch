#include "input.h"
#include "config.h"
#include "search.h"
#include "store.h"

#include <QCoreApplication>
#include <QKeyEvent>
#include <QQmlEngine>
#include <QQuickWindow>

#ifdef YUKI_HAVE_SDL
#include <SDL3/SDL.h>
#endif


Input *Input::instance()
{
    static Input *i = new Input;
    return i;
}

Input *Input::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
    return instance();
}

void Input::init()
{
    qApp->installEventFilter(this);
    decide();
    connect(Config::instance(), &Config::valueChanged, this, [this](const QString &key) {
        if (key.isEmpty() || key.startsWith(QStringLiteral("input/")))
            decide();
    });
#ifdef YUKI_HAVE_SDL
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    if (!SDL_Init(SDL_INIT_GAMEPAD)) {
        qWarning("yukilaunch: no gamepad input: %s", SDL_GetError());
        return;
    }
    connect(&m_poll, &QTimer::timeout, this, &Input::poll);
    m_poll.start(8);
    connect(qApp, &QCoreApplication::aboutToQuit, this, [] { SDL_Quit(); });
#endif
    // the repeat clock also runs without SDL, for keyboards whose repeat is off
    if (!m_poll.isActive()) {
        connect(&m_poll, &QTimer::timeout, this, &Input::poll);
        m_poll.start(16);
    }
}

void Input::press(const QString &a, bool repeatable)
{
    emit action(a);
    if (repeatable) {
        m_held = a;
        m_heldFor.start();
        m_nextRepeat = m_repeatDelay;
    }
}

void Input::release(const QString &a)
{
    if (m_held == a)
        m_held.clear();
}

void Input::poll()
{
#ifdef YUKI_HAVE_SDL
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_EVENT_GAMEPAD_ADDED:
            if (SDL_Gamepad *pad = SDL_OpenGamepad(e.gdevice.which)) {
                ++m_pads;
                decide();
                qInfo("yukilaunch: gamepad '%s', %s labels, confirm on the %s button", SDL_GetGamepadName(pad),
                      m_nintendo ? "Nintendo" : "Xbox", m_confirmEast ? "east" : "south");
            }
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            if (SDL_Gamepad *pad = SDL_GetGamepadFromID(e.gdevice.which)) {
                SDL_CloseGamepad(pad);
                m_pads = std::max(0, m_pads - 1);
                updateLabels();
            }
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP: {
            const bool down = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
            QString a;
            bool rep = false;
            switch (e.gbutton.button) {
            case SDL_GAMEPAD_BUTTON_DPAD_UP: a = QStringLiteral("up"); rep = true; break;
            case SDL_GAMEPAD_BUTTON_DPAD_DOWN: a = QStringLiteral("down"); rep = true; break;
            case SDL_GAMEPAD_BUTTON_DPAD_LEFT: a = QStringLiteral("left"); rep = true; break;
            case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: a = QStringLiteral("right"); rep = true; break;
            case SDL_GAMEPAD_BUTTON_SOUTH: a = m_confirmEast ? QStringLiteral("back") : QStringLiteral("accept"); break;
            case SDL_GAMEPAD_BUTTON_EAST: a = m_confirmEast ? QStringLiteral("accept") : QStringLiteral("back"); break;
            case SDL_GAMEPAD_BUTTON_NORTH: a = QStringLiteral("favorite"); break;
            case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: a = QStringLiteral("pageUp"); rep = true; break;
            case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: a = QStringLiteral("pageDown"); rep = true; break;
            case SDL_GAMEPAD_BUTTON_START: a = QStringLiteral("menu"); break;
            case SDL_GAMEPAD_BUTTON_BACK: a = QStringLiteral("systems"); break;
            case SDL_GAMEPAD_BUTTON_GUIDE: a = QStringLiteral("menu"); break;
            default: break;
            }
            if (a.isEmpty())
                break;
            if (down)
                press(a, rep);
            else
                release(a);
            break;
        }
        case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
            const float v = e.gaxis.value / 32767.0f;
            if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) {
                bool &held = e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? m_lt : m_rt;
                if (!held && v > 0.6f) {
                    held = true;
                    press(e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? QStringLiteral("prevSystem") : QStringLiteral("nextSystem"), false);
                } else if (held && v < 0.3f) {
                    held = false;
                }
                break;
            }
            if (e.gaxis.axis != SDL_GAMEPAD_AXIS_LEFTX && e.gaxis.axis != SDL_GAMEPAD_AXIS_LEFTY)
                break;
            // one held direction per stick axis; a press when the stick passes 55%, a release under 35%
            const bool x = e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX;
            QString &held = x ? m_axisX : m_axisY;
            QString dir;
            if (v < -0.55f)
                dir = x ? QStringLiteral("left") : QStringLiteral("up");
            else if (v > 0.55f)
                dir = x ? QStringLiteral("right") : QStringLiteral("down");
            if (!dir.isEmpty() && dir != held) {
                if (!held.isEmpty())
                    release(held);
                held = dir;
                press(dir, true);
            } else if (dir.isEmpty() && !held.isEmpty() && std::abs(v) < 0.35f) {
                release(held);
                held.clear();
            }
            break;
        }
        default:
            break;
        }
    }
#endif
    if (!m_held.isEmpty() && m_heldFor.elapsed() >= m_nextRepeat) {
        emit action(m_held);
        m_nextRepeat += m_heldFor.elapsed() > 2000 ? m_repeatFast : m_repeatEvery;
    }
}

bool Input::eventFilter(QObject *obj, QEvent *ev)
{
    if (ev->type() != QEvent::KeyPress && ev->type() != QEvent::KeyRelease)
        return false;
    // Key events reach the window first and then its items: act on the window's copy only.
    if (!qobject_cast<QQuickWindow *>(obj))
        return false;
    auto *k = static_cast<QKeyEvent *>(ev);
    QString a;
    bool rep = false;
    if (Search *s = Search::instance(); s->isOpen() && !s->onResults()) { // letters are typed here, not shortcuts
        const QString t = k->text();
        const bool letter = t.size() == 1 && t[0].isPrint() && !(k->modifiers() & (Qt::ControlModifier | Qt::AltModifier));
        if (letter || k->key() == Qt::Key_Backspace) {
            if (ev->type() == QEvent::KeyPress)
                letter ? s->keyboard(t.toLower()) : s->erase();
            return true;
        }
    }
    if (Store *s = Store::instance(); s->typing()) {
        const QString t = k->text();
        const bool letter = t.size() == 1 && t[0].isPrint() && !(k->modifiers() & (Qt::ControlModifier | Qt::AltModifier));
        if (letter || k->key() == Qt::Key_Backspace) {
            if (ev->type() == QEvent::KeyPress)
                letter ? s->keyboard(t) : s->erase();
            return true;
        }
    }
    switch (k->key()) {
    case Qt::Key_Up: a = QStringLiteral("up"); rep = true; break;
    case Qt::Key_Down: a = QStringLiteral("down"); rep = true; break;
    case Qt::Key_Left: a = QStringLiteral("left"); rep = true; break;
    case Qt::Key_Right: a = QStringLiteral("right"); rep = true; break;
    case Qt::Key_Return: case Qt::Key_Enter: case Qt::Key_Space: a = QStringLiteral("accept"); break;
    case Qt::Key_Escape: case Qt::Key_Backspace: a = QStringLiteral("back"); break;
    case Qt::Key_F: a = QStringLiteral("favorite"); break;
    case Qt::Key_M: case Qt::Key_F1: case Qt::Key_Menu: a = QStringLiteral("menu"); break;
    case Qt::Key_PageUp: a = QStringLiteral("pageUp"); rep = true; break;
    case Qt::Key_PageDown: a = QStringLiteral("pageDown"); rep = true; break;
    case Qt::Key_Tab: a = QStringLiteral("nextSystem"); break;
    case Qt::Key_Backtab: a = QStringLiteral("prevSystem"); break;
    case Qt::Key_Home: a = QStringLiteral("systems"); break;
    default: return false;
    }
    if (k->isAutoRepeat())
        return true; // our own repeat drives held keys, at the same pace as the pad
    if (ev->type() == QEvent::KeyPress)
        press(a, rep);
    else
        release(a);
    return true;
}

void Input::decide()
{
    const Config *c = Config::instance();
    // Nintendo layout (A on the right) unless set to Xbox: handhelds have it, and SDL reports many of them as Xbox pads
    m_nintendo = c->value(QStringLiteral("input/labels")) != u"xbox";
    m_confirmEast = m_nintendo != swapAB(); // on A, or on B when swapped
    const QString repeat = c->value(QStringLiteral("input/repeat"), QStringLiteral("normal"));
    m_repeatDelay = repeat == u"slow" ? 550 : repeat == u"fast" ? 260 : 380;
    m_repeatEvery = repeat == u"slow" ? 120 : repeat == u"fast" ? 45 : 70;
    m_repeatFast = repeat == u"slow" ? 70 : repeat == u"fast" ? 20 : 35;
    updateLabels();
}

bool Input::swapAB() const
{
    return Config::instance()->flag(QStringLiteral("input/swap_ab"), false);
}

void Input::updateLabels()
{
    QVariantMap l;
    if (m_pads > 0) {
        l.insert(QStringLiteral("accept"), QStringLiteral("A"));
        l.insert(QStringLiteral("back"), QStringLiteral("B"));
        // the north button: X on Nintendo-style pads, Y on Xbox-style ones
        l.insert(QStringLiteral("favorite"), m_nintendo ? QStringLiteral("X") : QStringLiteral("Y"));
        l.insert(QStringLiteral("menu"), QStringLiteral("Start"));
        l.insert(QStringLiteral("systems"), QStringLiteral("Select"));
        l.insert(QStringLiteral("pageDown"), QStringLiteral("L/R"));
        l.insert(QStringLiteral("nextSystem"), QStringLiteral("L2/R2"));
        if (m_confirmEast != m_nintendo) { // confirm was moved off the button labelled A
            l.insert(QStringLiteral("accept"), QStringLiteral("B"));
            l.insert(QStringLiteral("back"), QStringLiteral("A"));
        }
    } else {
        l.insert(QStringLiteral("accept"), QStringLiteral("Enter"));
        l.insert(QStringLiteral("back"), QStringLiteral("Esc"));
        l.insert(QStringLiteral("favorite"), QStringLiteral("F"));
        l.insert(QStringLiteral("menu"), QStringLiteral("M"));
        l.insert(QStringLiteral("systems"), QStringLiteral("Home"));
        l.insert(QStringLiteral("pageDown"), QStringLiteral("PgUp/Dn"));
        l.insert(QStringLiteral("nextSystem"), QStringLiteral("Tab"));
    }
    m_labels = l;
    emit labelsChanged();
}
