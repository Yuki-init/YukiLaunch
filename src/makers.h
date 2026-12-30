#pragma once
// Makers: who made a system and when it came out, to list the systems by manufacturer. The years are ES-DE's
// (its "manufacturer, release year" order), where a machine came out at different times in different places.
#include <QString>

struct Maker
{
    QString name; // empty: not known, or nobody's in particular (game engines, stores)
    int year = 0;
};
Maker makerOf(const QString &system);
