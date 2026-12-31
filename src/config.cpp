#include "config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlEngine>
#include <QSettings>
#include <QStandardPaths>
#include <cmath>

static const QString kBuiltin = QStringLiteral(":/qt/qml/Yuki/");

Config *Config::instance()
{
    static Config *c = new Config;
    return c;
}

Config *Config::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
    return instance();
}

QString Config::userFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/yukilaunch/config.ini");
}

// QSettings reads and writes the keys of a [general] section without a section name.
static QString iniKey(const QString &key)
{
    return key.startsWith(QStringLiteral("general/")) ? key.mid(8) : key;
}

void Config::loadIni(const QString &file, QHash<QString, QString> *into)
{
    if (!QFileInfo::exists(file))
        return;
    QSettings s(file, QSettings::IniFormat);
    for (const QString &k : s.allKeys()) {
        const QVariant v = s.value(k);
        if (k == u"input/labels" && v.toString() == u"auto") // an earlier version's default
            continue;
        // an unquoted value with commas arrives as a list
        const QString text = v.typeId() == QMetaType::QStringList ? v.toStringList().join(u',') : v.toString();
        into->insert(k.contains(u'/') ? k : QStringLiteral("general/") + k, text);
    }
}

void Config::load(const QStringList &overrides)
{
    loadIni(QStringLiteral("/etc/yukilaunch/config.ini"), &m_base);
    QHash<QString, QString> user;
    loadIni(userFile(), &user);
    m_values = m_base;
    m_values.insert(user);
    m_user = QSet<QString>(user.keyBegin(), user.keyEnd());
    QHash<QString, QString> cli;
    for (const QString &o : overrides) {
        const qsizetype eq = o.indexOf(u'=');
        if (eq > 0)
            cli.insert(o.left(eq).trimmed(), o.mid(eq + 1).trimmed());
    }
    m_values.insert(cli);
    loadTheme();
}

void Config::applied(const QString &key)
{
    if (key.isEmpty() || key == u"general/theme" || key == u"general/layout" || key == u"general/backdrop") {
        loadTheme();
        emit themeChanged();
    }
    emit valueChanged(key);
}

bool Config::setUserValue(const QString &key, const QString &value)
{
    QDir().mkpath(QFileInfo(userFile()).absolutePath());
    QSettings s(userFile(), QSettings::IniFormat);
    s.setValue(iniKey(key), value);
    s.sync();
    m_values.insert(key, value);
    m_user.insert(key);
    applied(key);
    return s.status() == QSettings::NoError;
}

bool Config::resetUserValue(const QString &key)
{
    QSettings s(userFile(), QSettings::IniFormat);
    s.remove(iniKey(key));
    s.sync();
    if (m_base.contains(key))
        m_values.insert(key, m_base.value(key));
    else
        m_values.remove(key);
    m_user.remove(key);
    applied(key);
    return s.status() == QSettings::NoError;
}

bool Config::resetAll()
{
    QSettings s(userFile(), QSettings::IniFormat);
    s.clear();
    s.sync();
    m_values = m_base;
    m_user.clear();
    applied({});
    return s.status() == QSettings::NoError;
}

QString Config::value(const QString &key, const QString &fallback) const
{
    const QString v = m_values.value(key);
    return v.isEmpty() ? fallback : v;
}

bool Config::flag(const QString &key, bool fallback) const
{
    const QString v = m_values.value(key).toLower();
    if (v.isEmpty())
        return fallback;
    return v == u"1" || v == u"true" || v == u"yes" || v == u"on";
}

qreal Config::scale() const
{
    bool ok = false;
    const qreal s = value(QStringLiteral("general/scale")).toDouble(&ok);
    return ok && s > 0.25 && s < 4 ? s : 1.0;
}

QUrl Config::picture(const QString &key) const
{
    QString f = value(key);
    if (f.startsWith(u"~/"))
        f = QDir::homePath() + f.mid(1);
    return !f.isEmpty() && QFileInfo(f).isFile() ? QUrl::fromLocalFile(f) : QUrl();
}

static QVariantMap readJson(const QString &file)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object().toVariantMap();
}

// kind: "themes" or "layouts"
static QStringList dataRoots(const QString &kind)
{
    QStringList roots = {QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/yukilaunch/") + kind + u'/',
                         QStringLiteral("/usr/share/yukilaunch/") + kind + u'/'};
    if (kind == u"themes") // where one's own are easy to find and copy to
        roots.prepend(QDir::homePath() + QStringLiteral("/Themes/Presets/"));
    return roots;
}

// The folders of a kind that hold a certain file, with the name that file gives.
static QList<QPair<QString, QString>> installed(const QString &kind, const QString &json)
{
    QMap<QString, QString> out; // by folder: a user's copy wins over the installed one
    for (const QString &root : dataRoots(kind)) {
        for (const QString &d : QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
            const QString file = root + d + u'/' + json;
            if (out.contains(d) || !QFileInfo::exists(file))
                continue;
            const QString name = readJson(file).value(QStringLiteral("name")).toString();
            out.insert(d, name.isEmpty() ? d : name);
        }
    }
    QList<QPair<QString, QString>> list;
    for (auto it = out.cbegin(); it != out.cend(); ++it)
        list << qMakePair(it.key(), it.value());
    return list;
}

QList<QPair<QString, QString>> Config::installedThemes()
{
    return installed(QStringLiteral("themes"), QStringLiteral("theme.json"));
}

QString Config::themeFolder(const QString &name)
{
    if (name.isEmpty() || name == u"default")
        return {};
    QStringList dirs;
    if (QDir::isAbsolutePath(name))
        dirs << name;
    for (const QString &root : dataRoots(QStringLiteral("themes")))
        dirs << root + name;
    for (const QString &d : dirs)
        if (QFileInfo::exists(d + QStringLiteral("/theme.json")))
            return d;
    return {};
}

static QString wallpaperIn(const QString &dir, qreal aspect, bool bottom)
{
    if (dir.isEmpty())
        return {};
    static const QList<QPair<QString, qreal>> shapes = {{QStringLiteral("16x9"), 16 / 9.0}, {QStringLiteral("4x3"), 4 / 3.0}, {QStringLiteral("1x1"), 1}};
    QString best;
    qreal off = 1e9;
    for (const auto &[name, shape] : shapes) {
        for (const QString &end : {QStringLiteral("-bottom"), QString()}) {
            if (!end.isEmpty() && !bottom)
                continue;
            for (const char *type : {".webp", ".png", ".jpg", ".jpeg"}) {
                const QString f = dir + u'/' + name + end + QLatin1String(type);
                // how much of the picture is cut off, and any made for the lower screen before all others
                const qreal o = std::abs(std::log(shape / std::max(0.1, aspect))) + (bottom && end.isEmpty() ? 100 : 0);
                if (o < off && QFileInfo::exists(f)) {
                    off = o;
                    best = f;
                }
            }
        }
    }
    return best;
}

QString Config::wallpaperOf(const QString &theme, qreal aspect, bool bottom)
{
    return wallpaperIn(themeFolder(theme), aspect, bottom);
}

QUrl Config::themeWallpaper(qreal aspect, bool bottom) const
{
    const QString f = wallpaperIn(m_themeDir, aspect, bottom);
    return f.isEmpty() ? QUrl() : QUrl::fromLocalFile(f);
}

QList<QPair<QString, QString>> Config::installedPresets()
{
    QList<QPair<QString, QString>> list;
    for (const auto &t : installedThemes())
        if (!wallpaperOf(t.first, 1, false).isEmpty())
            list << t;
    std::sort(list.begin(), list.end(), [](const auto &a, const auto &b) { return a.second.localeAwareCompare(b.second) < 0; });
    return list;
}

QList<QPair<QString, QString>> Config::installedLayouts()
{
    return installed(QStringLiteral("layouts"), QStringLiteral("layout.json"));
}

void Config::loadTheme()
{
    m_iconCache.clear();
    m_theme = readJson(kBuiltin + QStringLiteral("theme/theme.json"));
    const QString layoutFolder = layoutDir();
    const QVariantMap layoutJson = layoutFolder.isEmpty() ? QVariantMap() : readJson(layoutFolder + QStringLiteral("/layout.json"));
    m_themeName = value(QStringLiteral("general/theme"), QStringLiteral("auto"));
    if (m_themeName == u"auto") { // the colours the layout was made with, if they are installed
        const QString own = layoutFolder.isEmpty() ? QStringLiteral("basic-black") : layoutJson.value(QStringLiteral("colors")).toString();
        m_themeName = themeFolder(own).isEmpty() ? QStringLiteral("default") : own;
    }
    m_themeDir.clear();
    if (m_themeName != u"default") {
        m_themeDir = themeFolder(m_themeName);
        if (m_themeDir.isEmpty())
            qWarning("yukilaunch: theme '%s' not found, using the built-in one", qPrintable(m_themeName));
    }
    if (!m_themeDir.isEmpty()) {
        // Shallow merge, except colours, which merge key by key: a theme can change just the accent.
        const QVariantMap user = readJson(m_themeDir + QStringLiteral("/theme.json"));
        for (auto it = user.begin(); it != user.end(); ++it) {
            if (it.key() == u"colors") {
                QVariantMap colors = m_theme.value(QStringLiteral("colors")).toMap();
                const QVariantMap uc = it.value().toMap();
                for (auto c = uc.begin(); c != uc.end(); ++c)
                    colors.insert(c.key(), c.value());
                m_theme.insert(QStringLiteral("colors"), colors);
            } else {
                m_theme.insert(it.key(), it.value());
            }
        }
    }
    if (const QVariant b = layoutJson.value(QStringLiteral("backdrop")); b.isValid()) // a layout with its own idea of it
        m_theme.insert(QStringLiteral("backdrop"), b);
    // general/backdrop: the user's choice over the theme's
    m_theme.insert(QStringLiteral("backdrop"), flag(QStringLiteral("general/backdrop"),
                                                    m_theme.value(QStringLiteral("backdrop")).toBool()));
}

QUrl Config::asset(const QString &relative) const
{
    if (!m_themeDir.isEmpty()) {
        const QString f = m_themeDir + u'/' + relative;
        if (QFileInfo::exists(f))
            return QUrl::fromLocalFile(f);
    }
    return QUrl(QStringLiteral("qrc:/qt/qml/Yuki/assets/") + relative);
}

QUrl Config::icon(const QString &name, const QString &color) const
{
    const QString key = name + u'|' + color;
    auto it = m_iconCache.constFind(key);
    if (it != m_iconCache.constEnd())
        return *it;
    QString file = kBuiltin + QStringLiteral("assets/icons/") + name + QStringLiteral(".svg");
    if (!m_themeDir.isEmpty()) {
        const QString t = m_themeDir + QStringLiteral("/icons/") + name + QStringLiteral(".svg");
        if (QFileInfo::exists(t))
            file = t;
    }
    QFile f(file);
    QUrl url;
    if (f.open(QIODevice::ReadOnly)) {
        QByteArray svg = f.readAll();
        svg.replace("currentColor", color.toUtf8());
        url = QUrl(QStringLiteral("data:image/svg+xml;base64,") + QString::fromLatin1(svg.toBase64()));
    }
    m_iconCache.insert(key, url);
    return url;
}

QUrl Config::systemLogo(const QString &system) const
{
    QStringList dirs;
    const QString logos = value(QStringLiteral("general/logos"));
    if (!logos.isEmpty())
        dirs << QDir::cleanPath(logos.startsWith(u'~') ? QDir::homePath() + logos.mid(1) : logos);
    if (!m_themeDir.isEmpty())
        dirs << m_themeDir + QStringLiteral("/systems");
    for (const QString &d : dirs) {
        for (const char *ext : {".svg", ".png", ".webp", ".jpg"}) {
            const QString f = d + u'/' + system + QLatin1String(ext);
            if (QFileInfo::exists(f))
                return QUrl::fromLocalFile(f);
        }
    }
    return {};
}

QString Config::systemIcon(const QString &system)
{
    static const QHash<QString, QString> kinds = [] {
        QHash<QString, QString> h;
        const auto add = [&h](const char *icon, const char *names) {
            for (const QString &n : QString::fromLatin1(names).split(u' '))
                h.insert(n, QString::fromLatin1(icon));
        };
        add("cartridge", "nes famicom fds snes snesna sfc satellaview sufami n64 n64dd genesis megadrive megadrivejp "
                         "mastersystem mark3 sg-1000 sega32x sega32xjp sega32xna atari2600 atari5200 atari7800 atarixe "
                         "atarijaguar tg16 pcengine supergrafx colecovision intellivision vectrex channelf odyssey2 "
                         "videopac astrocde arcadia crvision scv vsmile pv1000 supracan multivision");
        add("disc", "psx ps2 ps3 ps4 gc wii wiiu dreamcast saturn saturnjp segacd megacd megacdjp xbox xbox360 "
                    "tg-cd pcenginecd pcfx neogeocd neogeocdjp 3do atarijaguarcd amigacd32 cdimono1 cdtv");
        add("handheld", "gb gbc gba nds n3ds psp psvita gamegear atarilynx ngp ngpc wonderswan wonderswancolor "
                        "virtualboy pokemini gameandwatch supervision megaduck gamecom gmaster lcdgames switch pico8 "
                        "tic80 wasm4 arduboy");
        add("arcade", "arcade mame mame-advmame fbneo fba cps cps1 cps2 cps3 neogeo naomi naomi2 naomigd atomiswave model2 "
                      "model3 triforce daphne hypseus stv chihiro consolearcade namco2x6");
        add("computer", "pc dos windows windows3x windows9x steam lutris epic gog amiga amiga600 amiga1200 c64 c16 vic20 plus4 pet amstradcpc "
                        "zxspectrum zx81 zxnext atarist msx msx1 msx2 msxturbor x1 x68000 pc88 pc98 fmtowns apple2 apple2gs "
                        "macintosh bbcmicro acornelectron archimedes dragon32 coco oric samcoupe to8 moto ti99 trs-80 "
                        "adam scummvm mess");
        add("phone", "android androidapps androidgames emulators j2me symbian ngage palm");
        add("tools", "tools desktop");
        return h;
    }();
    return kinds.value(system.toLower(), QStringLiteral("gamepad"));
}

QString Config::layout() const
{
    const QString l = value(QStringLiteral("general/layout"), QStringLiteral("auto"));
    if (l != u"auto")
        return l;
    // Cross has its list, picture and text side by side, which takes a screen of 16:10 or wider
    return m_dual ? QStringLiteral("folio") : m_aspect >= 1.59 ? QStringLiteral("cross") : QStringLiteral("yuki");
}

void Config::setScreens(bool dual, qreal aspect)
{
    const QString before = layout();
    m_dual = dual;
    m_aspect = aspect;
    if (layout() == before)
        return;
    loadTheme(); // the colours that the other layout names
    emit themeChanged();
}

QString Config::layoutDir() const
{
    const QString l = layout();
    if (l == u"yuki")
        return {};
    for (const QString &root : dataRoots(QStringLiteral("layouts")))
        if (QFileInfo::exists(root + l + QStringLiteral("/layout.json")))
            return root + l;
    return {};
}

QUrl Config::themeQml(const QString &file) const
{
    for (const QString &d : {layoutDir(), m_themeDir})
        if (!d.isEmpty() && QFileInfo::exists(d + u'/' + file))
            return QUrl::fromLocalFile(d + u'/' + file);
    return {};
}
