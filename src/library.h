#pragma once
// Library: systems and games, scanned on a worker thread from the ROM folders and ES-DE's data, plus the two
// collections (Favorites, Recently played) and YukiLaunch's own state (~/.local/share/yukilaunch/state.json:
// favourites and play history; ES-DE's gamelists are never written).
#include "esde.h"

#include <QFutureWatcher>
#include <QHash>
#include <QObject>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

struct Game
{
    QString path;  // absolute
    QString stem;  // path from the system folder, without extension: the key for media
    QString system; // name of the real system
    QString name, desc, developer, publisher, genre, players, year, altEmulator;
    qint64 released = 0; // ms since epoch
    double rating = -1;
    bool favorite = false, esdeFavorite = false;
    bool hidden = false, esdeHidden = false;
    QStringList discs; // of a game on several: from its .m3u, or found by name (path is then disc 1)
    int disc = 0;      // the one to start with; 0: the list of them where the emulator takes one, else the first
    QString emulator; // the command label picked in YukiLaunch, over altEmulator
    int playCount = 0, esdePlayCount = 0;
    qint64 lastPlayed = 0, esdeLastPlayed = 0;
    qint64 seconds = 0; // played, from YukiLaunch
    QHash<QString, QString> media; // type (covers, screenshots, ...) -> absolute file
};

struct System
{
    enum Kind { Real, Favorites, Recent, MostPlayed, Custom };
    Kind kind = Real;
    esde::SystemDef def;
    QString dir;
    QString altLabel;
    QString maker; // empty: a list, tools and the like, or not known
    int group = 0; // neighbours with the same number belong together
    QList<int> games; // ids into Library's game list, in display order
};

struct ScanResult;

class Library : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(int systemCount READ systemCount NOTIFY changed)
    Q_PROPERTY(QString romDirectory READ romDirectory NOTIFY changed)
    Q_PROPERTY(QString esdeHome READ esdeHome NOTIFY changed)

public:
    static Library *instance();
    static Library *create(QQmlEngine *, QJSEngine *);

    void setOverrides(const QString &home, const QString &romDir, const QString &mediaDir);
    Q_INVOKABLE void reload();
    // --esde-home, else the esde/home setting (empty: esde::paths decides)
    QString homeSetting() const;

    bool loading() const { return m_loading; }
    int systemCount() const { return int(m_systems.size()); }
    QString romDirectory() const { return m_paths.romDir; }
    QString esdeHome() const { return m_paths.home; }
    QString mediaDirectory() const { return m_paths.mediaDir; }

    const System &system(int i) const { return m_systems.at(i); }
    int indexOfSystem(const QString &name) const;
    int groupedFirst() const { return m_first; } // how many of tools, ports and emulators lead the list
    const System *realSystem(const QString &name) const;
    const QList<System> &realSystems() const { return m_real; }
    // Every system ES-DE defines, with its folder, also those without games. No games in these.
    const QList<System> &knownSystems() const { return m_known; }
    const System *knownSystem(const QString &name) const;
    int idUnder(const QString &path) const; // the game with this path, or the first one in this folder; -1: none
    // Whether a system's launch command has its emulator (and core) installed.
    bool commandAvailable(const System &s, const esde::Command &c) const;
    const Game &game(int id) const { return m_games.at(id); }
    int gameCount() const { return int(m_games.size()); } // hidden ones too: ids are below this
    int visibleCount() const { return m_visible; }
    int idOfPath(const QString &path) const; // -1: not in the library

    void setFavorite(int id, bool on);
    void setHidden(int id, bool on);
    void setDisc(int id, int disc);
    void setEmulator(int id, const QString &label); // empty: as ES-DE and the system have it
    bool showsHidden() const { return m_paths.showHidden; }
    // The label of the command a game starts with; own: its own choice counts too, not only its system's.
    QString emulatorOf(const Game &g, bool own = true) const;
    void markPlayed(int id);
    void addPlayTime(const QString &path, qint64 seconds);
    static QString duration(qint64 seconds); // "3 h 20 min", empty under a minute
    bool launchSpec(int id, esde::LaunchSpec *out, QString *error) const;

signals:
    void loadingChanged();
    void changed();   // systems or game order changed: views re-sync by name and id
    void loaded();    // a scan finished

private:
    Library();
    void settingChanged(const QString &key);
    void apply(ScanResult &&r);
    void rebuild();   // sort systems, rebuild collections
    void loadState();
    void saveState() const;

    QString m_homeOverride, m_romOverride, m_mediaOverride;
    esde::Paths m_paths;
    esde::FindRules m_rules;
    QList<System> m_real, m_known;
    QList<QPair<QString, QStringList>> m_collections; // ES-DE's custom ones: name, paths
    QList<System> m_systems; // collections first, then real systems
    QList<Game> m_games;
    bool m_loading = false;
    bool m_reloadQueued = false;
    QFutureWatcher<ScanResult> *m_watcher = nullptr;

    int m_visible = 0;
    int m_first = 0;

    // by path, where the user changed them here
    QHash<QString, bool> m_favState, m_hideState;
    QHash<QString, QString> m_emuState;
    QHash<QString, int> m_discState;
    struct Played { int count = 0; qint64 last = 0, seconds = 0; };
    QHash<QString, Played> m_playState;              // by path
};
