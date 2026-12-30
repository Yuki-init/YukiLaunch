#include "config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlEngine>
#include <QSettings>
#include <QStandardPaths>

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
    for (const QString &o : overrides) {
        const qsizetype eq = o.indexOf(u'=');
        if (eq > 0)
            m_values.insert(o.left(eq).trimmed(), o.mid(eq + 1).trimmed());
    }
    loadTheme();
}

void Config::applied(const QString &key)
{
    if (key.isEmpty() || key == u"general/theme" || key == u"general/backdrop") {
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

static QVariantMap readJson(const QString &file)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object().toVariantMap();
}

static QStringList themeRoots()
{
    return {QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/yukilaunch/themes/"),
            QStringLiteral("/usr/share/yukilaunch/themes/")};
}

QList<QPair<QString, QString>> Config::installedThemes()
{
    QMap<QString, QString> out; // by folder: a user's copy wins over the installed one
    for (const QString &root : themeRoots()) {
        for (const QString &d : QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
            const QString file = root + d + QStringLiteral("/theme.json");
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

void Config::loadTheme()
{
    m_iconCache.clear();
    m_theme = readJson(kBuiltin + QStringLiteral("theme/theme.json"));
    m_themeName = value(QStringLiteral("general/theme"), QStringLiteral("default"));
    m_themeDir.clear();
    if (m_themeName != u"default" && !m_themeName.startsWith(QStringLiteral("es-de"))) { // es-de: EsTheme
        QStringList dirs;
        if (QDir::isAbsolutePath(m_themeName))
            dirs << m_themeName;
        for (const QString &root : themeRoots())
            dirs << root + m_themeName;
        for (const QString &d : dirs) {
            if (QFileInfo::exists(d + QStringLiteral("/theme.json"))) {
                m_themeDir = d;
                break;
            }
        }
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

QUrl Config::themeQml(const QString &file) const
{
    if (m_themeDir.isEmpty())
        return {};
    const QString f = m_themeDir + u'/' + file;
    return QFileInfo::exists(f) ? QUrl::fromLocalFile(f) : QUrl();
}
