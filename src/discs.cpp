#include "discs.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>

namespace discs {

static const QRegularExpression &tagRe()
{
    static const QRegularExpression re(
        QStringLiteral("[\\s_.-]*[(\\[]\\s*(?:disc|disk|cd|dvd)[\\s_.-]*(\\d{1,2}|[a-d])(?:\\s*of\\s*\\d{1,2})?\\s*[)\\]]"),
        QRegularExpression::CaseInsensitiveOption);
    return re;
}

QString withoutTag(const QString &name)
{
    return QString(name).remove(tagRe()).trimmed();
}

QString launchFile(const QString &path)
{
    const QFileInfo fi(path);
    const QString inner = path + u'/' + fi.fileName();
    return fi.isDir() && QFileInfo(inner).isFile() ? inner : path;
}

QStringList fromList(const QString &m3u)
{
    QStringList out;
    const QString file = launchFile(m3u);
    QFile f(file);
    if (!file.endsWith(u".m3u", Qt::CaseInsensitive) || !QFileInfo(file).isFile() || !f.open(QIODevice::ReadOnly))
        return out;
    const QDir dir = QFileInfo(file).absoluteDir();
    for (const QString &l : QString::fromUtf8(f.read(65536)).split(u'\n')) {
        const QString line = l.section(u'|', 0, 0).trimmed(); // some cores take "file|label"
        if (!line.isEmpty() && !line.startsWith(u'#'))
            out << QDir::cleanPath(dir.absoluteFilePath(line));
    }
    return out;
}

// The data files a disc's sheet (.cue, .gdi, .ccd ...) stands for.
static QStringList tracks(const QString &sheet)
{
    static const QStringList sheets{QStringLiteral("cue"), QStringLiteral("gdi"), QStringLiteral("ccd"), QStringLiteral("toc"), QStringLiteral("mds")};
    const QFileInfo fi(sheet);
    const QString ext = fi.suffix().toLower();
    if (!sheets.contains(ext))
        return {};
    QStringList out;
    const QString stem = fi.absolutePath() + u'/' + fi.completeBaseName();
    for (const char *e : {".bin", ".img", ".iso", ".mdf", ".sub", ".BIN", ".IMG", ".ISO", ".MDF", ".SUB"})
        out << stem + QLatin1String(e);
    QFile f(sheet);
    if ((ext == u"cue" || ext == u"gdi") && f.open(QIODevice::ReadOnly)) {
        static const QRegularExpression cue(QStringLiteral("^\\s*FILE\\s+(?:\"([^\"]+)\"|(\\S+))"), QRegularExpression::MultilineOption | QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression gdi(QStringLiteral("^\\s*\\d+\\s+\\d+\\s+\\d+\\s+\\d+\\s+(?:\"([^\"]+)\"|(\\S+))"), QRegularExpression::MultilineOption);
        const QString text = QString::fromUtf8(f.read(262144));
        for (auto it = (ext == u"cue" ? cue : gdi).globalMatch(text); it.hasNext();) {
            const auto m = it.next();
            out << QDir::cleanPath(fi.absoluteDir().absoluteFilePath(m.captured(1) + m.captured(2)));
        }
    }
    return out;
}

Groups group(const QStringList &files, const QStringList &lists, const QString &dir)
{
    Groups g;
    const auto cover = [&g](const QString &disc) {
        g.covered.insert(disc);
        for (const QString &t : tracks(disc))
            g.covered.insert(t);
    };
    for (const QString &list : lists)
        for (const QString &d : fromList(list))
            cover(d);

    // by the path with every "(Disc n)" taken out, the discs can be in a folder each
    QMap<QString, QMap<int, QStringList>> found;
    const QDir base(dir);
    for (const QString &f : files) {
        const QFileInfo fi(f);
        const QString ext = fi.suffix().toLower();
        // an archive starts on its own (RetroArch unpacks it), but cores do not look into one from a list
        if (g.covered.contains(f) || ext == u"zip" || ext == u"7z" || ext == u"m3u" || fi.isDir())
            continue;
        const QString rel = base.relativeFilePath(f);
        int n = 0;
        bool same = true;
        for (auto it = tagRe().globalMatch(rel); it.hasNext();) {
            const QString d = it.next().captured(1).toLower();
            const int i = d[0].isDigit() ? d.toInt() : d[0].unicode() - 'a' + 1;
            same = same && (n == 0 || i == n);
            n = i;
        }
        if (n > 0 && same)
            found[QString(rel).remove(tagRe())][n] << f;
    }
    // sheets before the data files that belong to them
    QStringList keys = found.keys();
    std::stable_partition(keys.begin(), keys.end(), [&](const QString &k) { return !tracks(base.absoluteFilePath(k)).isEmpty(); });
    for (const QString &k : std::as_const(keys)) {
        QStringList all;
        bool whole = found[k].size() > 1 && found[k].firstKey() == 1; // without disc 1 it is no game to start
        for (const QStringList &d : std::as_const(found[k])) {
            whole = whole && d.size() == 1 && !g.covered.contains(d.first());
            all << d.first();
        }
        if (!whole)
            continue;
        for (const QString &d : std::as_const(all))
            cover(d);
        g.covered.remove(all.first());
        g.byFirst.insert(all.first(), all);
    }
    return g;
}

bool takesList(const esde::LaunchSpec &spec)
{
    if (!QFileInfo(spec.program).fileName().startsWith(u"retroarch", Qt::CaseInsensitive))
        return false;
    // saves kept next to the content would be looked for next to the list instead
    QFile cfg(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/retroarch/retroarch.cfg"));
    static const QRegularExpression inContent(QStringLiteral("^\\s*save(files|states)_in_content_dir\\s*=\\s*\"?true"), QRegularExpression::MultilineOption);
    if (cfg.open(QIODevice::ReadOnly) && inContent.match(QString::fromUtf8(cfg.readAll())).hasMatch())
        return false;
    // the core's description says what it reads; without one, .m3u being among the system's files has to do
    const int i = int(spec.args.indexOf(QStringLiteral("-L")));
    const QFileInfo core(i >= 0 ? spec.args.value(i + 1) : QString());
    static const QRegularExpression exts(QStringLiteral("^\\s*supported_extensions\\s*=\\s*\"([^\"]*)\""), QRegularExpression::MultilineOption);
    for (const QString &d : {QStringLiteral("/usr/share/libretro/info"), core.absolutePath(), core.absolutePath() + QStringLiteral("/../info"),
                             QDir::homePath() + QStringLiteral("/.config/retroarch/cores")}) {
        QFile info(d + u'/' + core.completeBaseName() + QStringLiteral(".info"));
        if (!info.open(QIODevice::ReadOnly))
            continue;
        const auto m = exts.match(QString::fromUtf8(info.readAll()));
        return !m.hasMatch() || m.captured(1).split(u'|').contains(QStringLiteral("m3u"), Qt::CaseInsensitive);
    }
    return true;
}

QString writeList(const QString &system, const QStringList &discs)
{
    const QFileInfo first(discs.first());
    // the folder has the name of the discs' own: RetroArch can sort saves by it
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/yukilaunch/discs/")
                      + system + u'/' + first.absoluteDir().dirName();
    if (!QDir().mkpath(dir))
        return {};
    // relative: some cores (Genesis Plus GX) put the list's folder in front of whatever a line says
    const QDir from(QFileInfo(dir).canonicalFilePath());
    QByteArray text;
    for (const QString &d : discs) {
        const QFileInfo fi(d);
        text += from.relativeFilePath(QFileInfo(fi.absolutePath()).canonicalFilePath() + u'/' + fi.fileName()).toUtf8() + '\n';
    }
    const QString path = from.filePath(first.completeBaseName() + QStringLiteral(".m3u"));
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(text) == text.size() && f.commit() ? path : QString();
}

} // namespace discs
