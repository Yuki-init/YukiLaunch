#include "esde.h"

#include <QDateTime>
#include <QDir>
#include <QDomDocument>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

namespace esde {

QString expandHome(const QString &path)
{
    if (path == u"~")
        return QDir::homePath();
    if (path.startsWith(QStringLiteral("~/")))
        return QDir::homePath() + path.mid(1);
    return path;
}

// ES-DE's XML files are not always one document: es_settings.xml is a list of elements with no root, and a
// gamelist.xml can hold <alternativeEmulator> next to <gameList>. Wrap them in one root before parsing.
static QDomElement readWrapped(const QString &file, QDomDocument &doc)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QByteArray d = f.readAll();
    if (d.startsWith("\xEF\xBB\xBF"))
        d.remove(0, 3);
    const qsizetype s = d.indexOf("<?xml");
    if (s >= 0) {
        const qsizetype e = d.indexOf("?>", s);
        if (e >= 0)
            d.remove(s, e + 2 - s);
    }
    const auto result = doc.setContent(QByteArray("<yukiroot>") + d + QByteArray("</yukiroot>"));
    if (!result) {
        qWarning("yukilaunch: %s line %lld: %s", qPrintable(file), qlonglong(result.errorLine),
                 qPrintable(result.errorMessage));
        return {};
    }
    return doc.documentElement();
}

static QString childText(const QDomElement &e, const char *name)
{
    return e.firstChildElement(QLatin1String(name)).text().trimmed();
}

static QStringList resourceDirs()
{
    QStringList out;
    const QString env = qEnvironmentVariable("ESDE_RESOURCES_DIR");
    if (!env.isEmpty())
        out << env;
    out << QStringLiteral("/usr/share/es-de/resources") << QStringLiteral("/usr/local/share/es-de/resources")
        << QStringLiteral("/opt/es-de/resources");
    return out;
}

static QString bundledFile(const QString &name)
{
    // ES-DE on ARM Linux uses its linuxarm files (other emulator names and cores), else linux
#if defined(Q_PROCESSOR_ARM)
    const QStringList platforms = {QStringLiteral("linuxarm"), QStringLiteral("linux")};
#else
    const QStringList platforms = {QStringLiteral("linux")};
#endif
    for (const QString &d : resourceDirs()) {
        for (const QString &pl : platforms) {
            const QString f = d + QStringLiteral("/systems/") + pl + u'/' + name;
            if (QFileInfo::exists(f))
                return f;
        }
    }
    return {};
}

QHash<QString, QString> readSettings(const QString &home)
{
    QHash<QString, QString> out;
    QDomDocument doc;
    const QDomElement root = readWrapped(home + QStringLiteral("/settings/es_settings.xml"), doc);
    for (QDomElement e = root.firstChildElement(); !e.isNull(); e = e.nextSiblingElement())
        out.insert(e.attribute(QStringLiteral("name")), e.attribute(QStringLiteral("value")));
    return out;
}

QStringList themeRoots(const QString &home, const QString &extra)
{
    QStringList roots;
    if (!extra.isEmpty())
        roots << expandHome(extra);
    roots << home + QStringLiteral("/themes");
    const QString res = qEnvironmentVariable("ESDE_RESOURCES_DIR");
    if (!res.isEmpty())
        roots << res + QStringLiteral("/../themes");
    return roots << QStringLiteral("/usr/share/es-de/themes") << QStringLiteral("/usr/local/share/es-de/themes");
}

Paths paths(const QString &homeOverride, const QString &romOverride, const QString &mediaOverride)
{
    Paths p;
    p.home = !homeOverride.isEmpty() ? homeOverride : qEnvironmentVariable("ESDE_APPDATA_DIR");
    if (p.home.isEmpty())
        p.home = QDir::homePath() + QStringLiteral("/ES-DE");
    p.home = QDir::cleanPath(QDir(expandHome(p.home)).absolutePath());

    QDomDocument doc;
    const QDomElement root = readWrapped(p.home + QStringLiteral("/settings/es_settings.xml"), doc);
    QString rom, media;
    for (QDomElement e = root.firstChildElement(); !e.isNull(); e = e.nextSiblingElement()) {
        const QString name = e.attribute(QStringLiteral("name")), value = e.attribute(QStringLiteral("value"));
        if (name == u"ROMDirectory")
            rom = value;
        else if (name == u"MediaDirectory")
            media = value;
        else if (name == u"ShowHiddenGames")
            p.showHidden = value != u"false";
        else if (name == u"FavoritesFirst")
            p.favoritesFirst = value != u"false";
    }
    if (!romOverride.isEmpty())
        rom = romOverride;
    if (!mediaOverride.isEmpty())
        media = mediaOverride;
    p.romDir = rom.isEmpty() ? QDir::homePath() + QStringLiteral("/ROMs") : expandHome(rom);
    p.mediaDir = media.isEmpty() ? p.home + QStringLiteral("/downloaded_media") : expandHome(media);
    p.romDir = QDir::cleanPath(QDir(p.romDir).absolutePath());
    p.mediaDir = QDir::cleanPath(QDir(p.mediaDir).absolutePath());
    return p;
}

static void parseSystems(const QString &file, QHash<QString, SystemDef> &into, QStringList &order)
{
    QDomDocument doc;
    const QDomElement root = readWrapped(file, doc);
    const QDomElement list = root.firstChildElement(QStringLiteral("systemList"));
    for (QDomElement s = list.firstChildElement(QStringLiteral("system")); !s.isNull();
         s = s.nextSiblingElement(QStringLiteral("system"))) {
        SystemDef d;
        d.name = childText(s, "name");
        if (d.name.isEmpty())
            continue;
        d.fullName = childText(s, "fullname");
        if (d.fullName.isEmpty())
            d.fullName = d.name;
        d.path = childText(s, "path");
        d.platform = childText(s, "platform");
        d.theme = childText(s, "theme");
        d.extensions = childText(s, "extension").split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        for (QDomElement c = s.firstChildElement(QStringLiteral("command")); !c.isNull();
             c = c.nextSiblingElement(QStringLiteral("command")))
            d.commands << Command{c.attribute(QStringLiteral("label")), c.text().trimmed()};
        if (!into.contains(d.name))
            order << d.name;
        into.insert(d.name, d);
    }
}

QList<SystemDef> loadSystems(const QString &home, QStringList *sources)
{
    QHash<QString, SystemDef> defs;
    QStringList order;
    const QString bundled = bundledFile(QStringLiteral("es_systems.xml"));
    const QString custom = home + QStringLiteral("/custom_systems/es_systems.xml");
    if (!bundled.isEmpty()) {
        parseSystems(bundled, defs, order);
        if (sources)
            *sources << bundled;
    }
    if (QFileInfo::exists(custom)) {
        parseSystems(custom, defs, order); // replaces bundled systems of the same name
        if (sources)
            *sources << custom;
    }
    QList<SystemDef> out;
    for (const QString &n : std::as_const(order))
        out << defs.value(n);
    return out;
}

static void parseRules(const QString &file, FindRules &into)
{
    QDomDocument doc;
    const QDomElement list = readWrapped(file, doc).firstChildElement(QStringLiteral("ruleList"));
    for (QDomElement e = list.firstChildElement(); !e.isNull(); e = e.nextSiblingElement()) {
        const bool core = e.tagName() == u"core";
        if (!core && e.tagName() != u"emulator")
            continue;
        const QString name = e.attribute(QStringLiteral("name"));
        QStringList sys, stat, cores;
        for (QDomElement r = e.firstChildElement(QStringLiteral("rule")); !r.isNull();
             r = r.nextSiblingElement(QStringLiteral("rule"))) {
            const QString type = r.attribute(QStringLiteral("type"));
            for (QDomElement en = r.firstChildElement(QStringLiteral("entry")); !en.isNull();
                 en = en.nextSiblingElement(QStringLiteral("entry"))) {
                const QString v = en.text().trimmed();
                if (type == u"systempath")
                    sys << v;
                else if (type == u"staticpath")
                    stat << v;
                else if (type == u"corepath")
                    cores << v;
            }
        }
        // A rule from a later file (the user's custom file) replaces the earlier one for that name.
        if (core) {
            into.corePath.insert(name, cores);
        } else {
            into.systemPath.insert(name, sys);
            into.staticPath.insert(name, stat);
        }
    }
}

FindRules loadFindRules(const QString &home)
{
    FindRules r;
    const QString bundled = bundledFile(QStringLiteral("es_find_rules.xml"));
    parseRules(bundled.isEmpty() ? QStringLiteral(":/qt/qml/Yuki/resources/es_find_rules.xml") : bundled, r);
    const QString custom = home + QStringLiteral("/custom_systems/es_find_rules.xml");
    if (QFileInfo::exists(custom))
        parseRules(custom, r);
    return r;
}

static qint64 parseEsTime(const QString &s)
{
    if (s.isEmpty() || s.startsWith(u"19700101"))
        return 0;
    const QDateTime t = QDateTime::fromString(s, QStringLiteral("yyyyMMdd'T'HHmmss"));
    return t.isValid() ? t.toMSecsSinceEpoch() : 0;
}

Gamelist loadGamelist(const QString &file, const QString &systemDir)
{
    Gamelist gl;
    QDomDocument doc;
    const QDomElement root = readWrapped(file, doc);
    if (root.isNull())
        return gl;
    gl.altEmulator = root.firstChildElement(QStringLiteral("alternativeEmulator")).firstChildElement(QStringLiteral("label")).text().trimmed();
    const QDomElement list = root.firstChildElement(QStringLiteral("gameList"));
    for (QDomElement g = list.firstChildElement(QStringLiteral("game")); !g.isNull();
         g = g.nextSiblingElement(QStringLiteral("game"))) {
        QString path = childText(g, "path");
        if (path.isEmpty())
            continue;
        if (path.startsWith(QStringLiteral("./")))
            path = systemDir + path.mid(1);
        else if (path.startsWith(QStringLiteral("%ROMPATH%")))
            continue; // only seen in collections, which are not read
        else if (!QDir::isAbsolutePath(path))
            path = systemDir + u'/' + path;
        GamelistEntry e;
        e.name = childText(g, "name");
        e.desc = childText(g, "desc");
        e.developer = childText(g, "developer");
        e.publisher = childText(g, "publisher");
        e.genre = childText(g, "genre");
        e.players = childText(g, "players");
        e.releaseDate = childText(g, "releasedate");
        e.altEmulator = childText(g, "altemulator");
        bool ok = false;
        const double rating = childText(g, "rating").toDouble(&ok);
        if (ok)
            e.rating = rating;
        e.favorite = childText(g, "favorite") == u"true";
        e.hidden = childText(g, "hidden") == u"true";
        e.playCount = childText(g, "playcount").toInt();
        e.lastPlayed = parseEsTime(childText(g, "lastplayed"));
        gl.games.insert(QDir::cleanPath(path), e);
    }
    return gl;
}

QString findEmulator(const FindRules &rules, const QString &name)
{
    for (const QString &e : rules.systemPath.value(name)) {
        const QString p = QStandardPaths::findExecutable(e);
        if (!p.isEmpty())
            return p;
    }
    for (QString e : rules.staticPath.value(name)) {
        e = expandHome(e);
        e.replace(QStringLiteral("%ESPATH%"), QStringLiteral("/usr/bin"));
        if (e.contains(u'*')) {
            // a wildcard in the file name, as ES-DE allows for AppImages: the first match, sorted by name
            const QFileInfo fi(e);
            const QStringList hits = QDir(fi.path()).entryList({fi.fileName()}, QDir::Files, QDir::Name);
            for (const QString &h : hits) {
                const QFileInfo hit(fi.path() + u'/' + h);
                if (hit.isExecutable())
                    return hit.absoluteFilePath();
            }
        } else if (QFileInfo(e).isExecutable()) {
            return e;
        }
    }
    if (name == u"OS-SHELL")
        return QStringLiteral("/bin/sh");
    return {};
}

bool buildCommand(const QString &tmpl, const QString &rom, const QString &romDir, const FindRules &rules,
                  LaunchSpec *out, QString *error)
{
    static const QRegularExpression emuRe(QStringLiteral("%EMULATOR_([A-Za-z0-9_.\\-]+)%"));
    static const QRegularExpression coreRe(QStringLiteral("%CORE_([A-Za-z0-9_.\\-]+)%"));
    const QFileInfo fi(rom);
    QString emuDir, startDir;
    QStringList argv;

    for (QString t : QProcess::splitCommand(tmpl)) {
        if (t.startsWith(QStringLiteral("%STARTDIR%="))) {
            startDir = t.mid(11);
            continue;
        }
        // ES-DE switches that only mean something inside ES-DE
        if (t == u"%RUNINBACKGROUND%" || t == u"%HIDEWINDOW%" || t == u"%ESCAPESPECIALS%" || t == u"%ENABLESHORTCUTS%"
            || t.startsWith(QStringLiteral("%INJECT%")) || t.startsWith(QStringLiteral("%PRECOMMAND_")))
            continue;

        for (auto m = emuRe.match(t); m.hasMatch(); m = emuRe.match(t)) {
            const QString path = findEmulator(rules, m.captured(1));
            if (path.isEmpty()) {
                *error = QStringLiteral("Emulator not found: %1").arg(m.captured(1));
                return false;
            }
            if (emuDir.isEmpty())
                emuDir = QFileInfo(path).absolutePath();
            t.replace(m.capturedStart(), m.capturedLength(), path);
        }

        if (const auto m = coreRe.match(t); m.hasMatch()) {
            // The first core directory in which this word names a file that exists.
            QString chosen;
            for (const QString &dir : rules.corePath.value(m.captured(1))) {
                QString cand = t;
                cand.replace(m.captured(0), expandHome(dir));
                if (QFileInfo::exists(cand)) {
                    chosen = cand;
                    break;
                }
            }
            if (chosen.isEmpty()) {
                QString want = t;
                want.remove(m.captured(0));
                *error = QStringLiteral("Core not found: %1").arg(QFileInfo(want).fileName());
                return false;
            }
            t = chosen;
        }

        t.replace(QStringLiteral("%ROMRAW%"), rom)
            .replace(QStringLiteral("%ROM%"), rom)
            .replace(QStringLiteral("%ROMPATHRAW%"), romDir)
            .replace(QStringLiteral("%ROMPATH%"), romDir)
            .replace(QStringLiteral("%BASENAME%"), fi.completeBaseName())
            .replace(QStringLiteral("%FILENAME%"), fi.fileName())
            .replace(QStringLiteral("%GAMEDIR%"), fi.absolutePath())
            .replace(QStringLiteral("%EMUDIR%"), emuDir)
            .replace(QStringLiteral("%ESPATH%"), QStringLiteral("/usr/bin"));
        argv << t;
    }
    if (argv.isEmpty()) {
        *error = QStringLiteral("Empty launch command");
        return false;
    }
    if (startDir == u"%EMUDIR%")
        startDir = emuDir;
    else if (startDir == u"%GAMEDIR%")
        startDir = fi.absolutePath();
    else if (startDir == u"%GAMEENTRYDIR%")
        startDir = fi.isDir() ? fi.absoluteFilePath() : fi.absolutePath();
    out->workDir = expandHome(startDir);
    out->program = argv.takeFirst();
    out->args = argv;
    return true;
}

} // namespace esde
