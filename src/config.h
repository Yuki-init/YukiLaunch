#pragma once
// Settings: /etc/yukilaunch/config.ini (the board's defaults), then ~/.config/yukilaunch/config.ini (the user's),
// then --set section/key=value on the command line. Also the theme: theme.json, assets and QML overrides.
#include <QHash>
#include <QObject>
#include <QUrl>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

class Config : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(qreal scale READ scale CONSTANT)
    Q_PROPERTY(QVariantMap theme READ theme CONSTANT)
    Q_PROPERTY(QString themeName READ themeName CONSTANT)

public:
    static Config *instance();
    static Config *create(QQmlEngine *, QJSEngine *);

    void load(const QStringList &overrides);

    QString value(const QString &key, const QString &fallback = {}) const;
    bool flag(const QString &key, bool fallback) const;
    // A setting the user changed in YukiLaunch: saved to ~/.config/yukilaunch/config.ini and used at once.
    void setUserValue(const QString &key, const QString &value);

    qreal scale() const;
    QVariantMap theme() const { return m_theme; }
    QString themeName() const { return m_themeName; }

    // A theme asset, e.g. "icons/star.svg": the theme's own file if it has one, else the built-in one.
    Q_INVOKABLE QUrl asset(const QString &relative) const;
    // A built-in or theme SVG icon with currentColor replaced by the given colour, as a data URL:
    // one vector file, any colour, rendered sharp at any size.
    Q_INVOKABLE QUrl icon(const QString &name, const QString &color) const;
    // A system's logo: <logos dir or theme>/systems/<name>.svg|png, or an empty URL (cards then show the name).
    Q_INVOKABLE QUrl systemLogo(const QString &system) const;
    // A QML file the theme overrides (Single.qml, Top.qml, Bottom.qml), or an empty URL.
    QUrl themeQml(const QString &file) const;

private:
    Config() = default;
    void loadIni(const QString &file);
    void loadTheme();

    QHash<QString, QString> m_values;
    QVariantMap m_theme;
    QString m_themeName;
    QString m_themeDir; // empty for the built-in theme
    mutable QHash<QString, QUrl> m_iconCache;
};
