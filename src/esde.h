#pragma once
// ES-DE compatibility: reads ES-DE's own files, so a device moving from ES-DE keeps its systems, launch commands,
// scraped metadata and downloaded media. Nothing here writes to ES-DE's files.
//   systems     <resources>/systems/linux/es_systems.xml + <home>/custom_systems/es_systems.xml (custom wins by name)
//   find rules  <resources>/systems/linux/es_find_rules.xml + <home>/custom_systems/es_find_rules.xml
//   settings    <home>/settings/es_settings.xml: ROMDirectory, MediaDirectory, ShowHiddenGames, FavoritesFirst
//   gamelists   <home>/gamelists/<system>/gamelist.xml (or <rom dir>/<system>/gamelist.xml, the legacy place)
//   media       <media dir>/<system>/<type>/<rom path without extension>.<png|jpg|...>
// <home> is $ESDE_APPDATA_DIR or ~/ES-DE; <resources> is /usr/share/es-de/resources (built-in fallback rules if absent).
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

namespace esde {

struct Command
{
    QString label;
    QString command;
};

struct SystemDef
{
    QString name, fullName, path, platform, theme;
    QStringList extensions;
    QList<Command> commands;
};

struct FindRules
{
    QHash<QString, QStringList> systemPath, staticPath, corePath;
};

struct Paths
{
    QString home, romDir, mediaDir;
    bool showHidden = true;
    bool favoritesFirst = true;
};

struct GamelistEntry
{
    QString name, desc, developer, publisher, genre, players, releaseDate, altEmulator;
    double rating = -1;
    bool favorite = false, hidden = false;
    int playCount = 0;
    qint64 lastPlayed = 0; // ms since epoch
};

struct Gamelist
{
    QString altEmulator; // <alternativeEmulator><label>: the system's chosen command
    QHash<QString, GamelistEntry> games; // by absolute, cleaned path
};

struct LaunchSpec
{
    QString program;
    QStringList args;
    QString workDir;
    QString rom;   // the file it starts: the game's, or a list of its discs
    int discs = 0; // how many that list has
};

QString expandHome(const QString &path);
// es_settings.xml as name -> value
QHash<QString, QString> readSettings(const QString &home);
// Where an ES-DE theme can be installed, first match wins.
QStringList themeRoots(const QString &home, const QString &extra);
Paths paths(const QString &homeOverride, const QString &romOverride, const QString &mediaOverride);
QList<SystemDef> loadSystems(const QString &home, QStringList *sources);
FindRules loadFindRules(const QString &home);
Gamelist loadGamelist(const QString &file, const QString &systemDir);
QString findEmulator(const FindRules &rules, const QString &name);

// Turns an ES-DE command template into a program and arguments, without a shell: the template is split into words
// first and each word expanded, so paths with spaces or quotes need no escaping.
bool buildCommand(const QString &tmpl, const QString &rom, const QString &romDir, const FindRules &rules,
                  LaunchSpec *out, QString *error);

} // namespace esde
