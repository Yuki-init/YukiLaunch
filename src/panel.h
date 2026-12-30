#pragma once
// GamePanel: the menu on the bottom screen while a game that needs only one screen is on the top one (dual layout),
// in the manner of a console's Virtual Console: restore points, pause, reset, quit. GamePanel.qml draws it over the
// bottom window. Touch only: the gamepad belongs to the game.
// RetroArch is driven through its stdin commands, switched on for that start with --appendconfig: unlike its network
// commands, nobody else on the Wi-Fi can send them. Its answers come on stdout, which is launch.log. Any other
// emulator gets the same page with only Quit.
#include "esde.h"

#include <QDateTime>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

class GamePanel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Panel)
    QML_SINGLETON
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(bool controls READ controls NOTIFY activeChanged) // RetroArch: more than Quit
    Q_PROPERTY(int discs READ discs NOTIFY activeChanged)        // of a game started from a list of them (.m3u), else 0
    Q_PROPERTY(QVariantMap game READ game NOTIFY activeChanged)
    Q_PROPERTY(bool awake READ awake NOTIFY changed)
    Q_PROPERTY(bool paused READ paused NOTIFY changed)
    Q_PROPERTY(QString restorePoint READ restorePoint NOTIFY changed) // when it was made; empty: none
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QString question READ question NOTIFY changed)         // asks before doing it
    Q_PROPERTY(QString answer READ answer NOTIFY changed)             // the button that says yes

public:
    static GamePanel *instance();
    static GamePanel *create(QQmlEngine *, QJSEngine *);

    // Whether this game keeps the menu below. Changes the command so that RetroArch listens.
    bool prepare(int gameId, esde::LaunchSpec *spec);
    static bool usesBothScreens(const QString &system); // two_screens/<system>, else what is known of it
    void started(QProcess *process, const QString &log);
    void ended();

    bool active() const { return m_active; }
    bool controls() const { return m_controls; }
    int discs() const { return m_discs; }
    QVariantMap game() const { return m_game; }
    bool awake() const { return m_awake; }
    bool paused() const { return m_paused; }
    QString restorePoint() const;
    QString message() const { return m_message; }
    QString question() const;
    QString answer() const;

    // save, load, pause, forward, reset, screenshot, menu, nextDisc, prevDisc, quit; yes and no answer the question
    Q_INVOKABLE void press(const QString &id);
    Q_INVOKABLE void wake();

signals:
    void activeChanged();
    void changed();

private:
    GamePanel();
    void send(const QByteArray &commands);
    void query(); // asks RetroArch how it is, and reads the answer a moment later
    void read();
    void run(const QString &id);
    void say(const QString &text);
    void quit(bool force);
    void changeDisc(const QByteArray &command);
    QDateTime newestState() const;

    bool m_active = false, m_controls = false, m_awake = false, m_paused = false;
    bool m_quitting = false, m_tray = false;
    int m_discs = 0;
    QVariantMap m_game;
    QString m_stem; // the game's file name as RetroArch names its saves
    QString m_contentDir, m_log, m_stateDir, m_message, m_question;
    QDateTime m_saved, m_savingSince;
    QPointer<QProcess> m_proc;
    QTimer m_poll, m_idle, m_messageOff;
};
