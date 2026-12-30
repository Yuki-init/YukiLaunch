#pragma once
// Launcher: starts a game's emulator and waits for it. While it runs, the windows are hidden and their graphics
// memory released (WindowManager), and input is ignored. Output goes to ~/.local/share/yukilaunch/launch.log.
#include "esde.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

class Launcher : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)       // "", "starting", "running"
    Q_PROPERTY(QString gameName READ gameName NOTIFY stateChanged)

public:
    static Launcher *instance();
    static Launcher *create(QQmlEngine *, QJSEngine *);

    void setDryRun(bool on) { m_dryRun = on; }
    void launch(int gameId);
    // something else has the screen (a video): the windows go away and come back as for a game
    void externalStarted(const QString &name);
    void externalEnded();
    bool busy() const { return !m_state.isEmpty(); }
    QString state() const { return m_state; }
    QString gameName() const { return m_gameName; }

signals:
    void aboutToStart(); // the game's process is next
    void stateChanged();

private:
    Launcher() = default;
    void start(esde::LaunchSpec spec, int gameId);
    void setState(const QString &s);

    QString m_state, m_gameName;
    QPointer<QProcess> m_proc;
    QString m_gamePath;
    QElapsedTimer m_ran; // since the game started; stands still while the device sleeps
    bool m_dryRun = false;
};
