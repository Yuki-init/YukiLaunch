#pragma once
// WindowManager: decides the screen layout and makes one window per screen.
//   single  one window, "Single", on one screen (the external one when docked, unless screens/prefer_external=false)
//   dual    "Top" and "Bottom" on two built-in screens (RG DS): art and details on top, the touch list below
// auto (the default) is dual with two built-in panels and nothing external plugged in. Screens coming and going
// (docking) rebuild the windows. While a game runs the windows are hidden, but for the bottom one where the game has a
// menu there (panel.*). Built-in means not HDMI, DP, DVI or VGA by output name.
#include <QList>
#include <QObject>
#include <QPointer>
#include <QSize>
#include <QTimer>

class QQmlEngine;
class QQuickWindow;
class QScreen;

class WindowManager : public QObject
{
    Q_OBJECT
public:
    WindowManager(QQmlEngine *engine, const QString &layout, QSize windowed, QObject *parent = nullptr);
    ~WindowManager() override;

    void build();
    bool screenshot(const QString &dir, const QString &prefix) const;

private:
    QQuickWindow *create(const QString &role, QScreen *screen, int slot);
    void clear();
    void setShown(bool shown);
    void focusGameScreen() const;
    void showPanel(bool on);
    void settingChanged(const QString &key);

    QQmlEngine *m_engine;
    QString m_layout;
    QSize m_windowed;
    bool m_swapped = false;
    QList<QPointer<QQuickWindow>> m_windows;
    QStringList m_roles;
    QPointer<QObject> m_panel; // GamePanel.qml, over the bottom window
    QTimer m_rebuild;  // screens plugged in or removed
    QTimer m_apply;    // a setting changed
};
