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

void Config::loadIni(const QString &file)
{
    if (!QFileInfo::exists(file))
        return;
    QSettings s(file, QSettings::IniFormat);
    for (const QString &k : s.allKeys())
        m_values.insert(k, s.value(k).toString());
}

void Config::load(const QStringList &overrides)
{
    loadIni(QStringLiteral("/etc/yukilaunch/config.ini"));
    loadIni(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
            + QStringLiteral("/yukilaunch/config.ini"));
    for (const QString &o : overrides) {
        const qsizetype eq = o.indexOf(u'=');
        if (eq > 0)
            m_values.insert(o.left(eq).trimmed(), o.mid(eq + 1).trimmed());
    }
    loadTheme();
}

void Config::setUserValue(const QString &key, const QString &value)
{
    const QString file = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                         + QStringLiteral("/yukilaunch/config.ini");
    QDir().mkpath(QFileInfo(file).absolutePath());
    QSettings s(file, QSettings::IniFormat);
    s.setValue(key, value);
    s.sync();
    m_values.insert(key, value);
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

void Config::loadTheme()
{
    m_theme = readJson(kBuiltin + QStringLiteral("theme/theme.json"));
    m_themeName = value(QStringLiteral("general/theme"), QStringLiteral("default"));
    m_themeDir.clear();
    if (m_themeName != u"default" && !m_themeName.startsWith(QStringLiteral("es-de"))) { // es-de: EsTheme
        QStringList dirs;
        if (QDir::isAbsolutePath(m_themeName))
            dirs << m_themeName;
        dirs << QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/yukilaunch/themes/") + m_themeName
             << QStringLiteral("/usr/share/yukilaunch/themes/") + m_themeName;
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
