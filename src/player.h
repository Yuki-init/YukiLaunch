#pragma once
// Player: mpv, started when something is played and gone when it stops, driven over its JSON socket. Music plays with
// no window, so it goes on under the launcher; a video gets the screen, as a game does (Launcher hides the windows),
// and the pad's input comes here instead of Nav, because mpv need not know about gamepads.
#include <QJsonArray>
#include <QLocalSocket>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

class Player : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool music READ music NOTIFY changed)       // a track is loaded, playing or paused
    Q_PROPERTY(bool paused READ paused NOTIFY changed)
    Q_PROPERTY(QString file READ file NOTIFY changed)      // the track's path
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString artist READ artist NOTIFY changed)
    Q_PROPERTY(double position READ position NOTIFY positionChanged) // seconds
    Q_PROPERTY(double duration READ duration NOTIFY positionChanged)

public:
    static Player *instance();
    static Player *create(QQmlEngine *, QJSEngine *);

    static bool available(); // mpv is installed

    bool music() const { return m_music && !m_file.isEmpty(); }
    bool video() const { return m_video; }
    bool paused() const { return m_paused; }
    QString file() const { return m_file; }
    QString title() const;
    QString artist() const { return m_artist; }
    double position() const { return m_position; }
    double duration() const { return m_duration; }

    void playMusic(const QStringList &files, int start);
    void playVideo(const QString &file);
    void videoAction(const QString &a); // the pad while a video plays
    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous(); // the track's start, or the one before in its first seconds
    Q_INVOKABLE void stop();

signals:
    void changed();
    void positionChanged();

private:
    Player();
    bool start(const QStringList &args);
    void connectSocket();
    void read();
    void send(const QJsonArray &command);
    void ended();
    void gameStateChanged();

    QPointer<QProcess> m_proc;
    QLocalSocket m_socket;
    QString m_socketPath;
    QTimer m_retry, m_tick;
    int m_tries = 0;
    QList<QByteArray> m_queue; // commands from before the socket was there
    QStringList m_files;
    int m_index = -1;          // the track in m_files
    bool m_music = false, m_video = false, m_paused = false, m_pausedForGame = false;
    QString m_file, m_title, m_artist;
    double m_position = 0, m_duration = 0;
};
