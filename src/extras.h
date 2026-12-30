#pragma once
// Extras: the selected game's own background picture and sound, as the PSP showed and played them. They come from the
// media folders (fanart, sounds) or out of the game file (gamefile.h), in the background and only once per game: a
// copy is kept in the cache folder. The sound is an mpv of its own, and waits until the selection has rested a moment.
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QTimer>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

class Extras : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QUrl picture READ picture NOTIFY pictureChanged) // empty: none, turned off, or not found yet

public:
    static Extras *instance();
    static Extras *create(QQmlEngine *, QJSEngine *);

    QUrl picture() const { return m_picture; }
    QString playing() const { return m_proc ? m_playing : QString(); }

signals:
    void pictureChanged();

private:
    Extras();
    void update();              // the selection, or whether it may be heard, has changed
    void look();                // into the game file
    void show(const QString &picture, const QString &sound);
    void play();
    void stop();
    bool quiet() const;         // no sound now, whatever is selected

    QString m_path;             // the game all of this is about
    QUrl m_picture;
    QString m_sound, m_playing;
    bool m_heard = false;       // once per selection
    int m_request = 0;
    QTimer m_look, m_wait;
    QPointer<QProcess> m_proc;
};
