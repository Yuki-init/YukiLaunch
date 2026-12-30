#pragma once
// Discs: games on several discs. An .m3u lists its discs, which then need no entries of their own; discs without one
// are recognised by their names ("Game (Disc 1).chd", "Game (Disc 2).chd"). Nothing is written to the ROM folders:
// the list RetroArch gets for the latter is made in YukiLaunch's own data folder at launch.
#include "esde.h"

#include <QHash>
#include <QSet>

namespace discs {

// The file that starts a game: a folder named like a file ("Game.m3u/Game.m3u") stands for the file in it, as in ES-DE.
QString launchFile(const QString &path);
// The discs an .m3u lists, as absolute paths; empty for any other file.
QStringList fromList(const QString &m3u);

struct Groups
{
    QHash<QString, QStringList> byFirst; // disc 1 -> all discs, in order
    QSet<QString> covered;               // files that need no entry of their own
};
// lists: the .m3u files among files whose discs are to be left out.
Groups group(const QStringList &files, const QStringList &lists, const QString &dir);
// A name without "(Disc 1)".
QString withoutTag(const QString &name);

// Whether this command can be given a list: RetroArch, with a core that reads them and saves kept in its own folders.
bool takesList(const esde::LaunchSpec &spec);
// Writes the list, named like disc 1, since RetroArch names saves after the file it starts. Empty if it fails.
QString writeList(const QString &system, const QStringList &discs);

} // namespace discs
