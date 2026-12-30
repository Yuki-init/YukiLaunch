#pragma once
// Game files: the background picture (PIC1.PNG) and the sound (SND0.AT3) that Sony put into PSP and PS3 games, read
// straight out of an .iso, .cso, .chd or .pbp, or a PS3 game's folder. Only the few blocks that hold them are read.
#include <QByteArray>
#include <QString>

namespace gamefile {

struct Extras
{
    QByteArray picture; // PNG
    QByteArray sound;   // a RIFF file with ATRAC3
};
// Whether games of this system can have any, going by the name alone.
bool canHave(const QString &system, const QString &path);
Extras read(const QString &path); // empty for what is not there, or not readable

} // namespace gamefile
