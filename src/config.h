#pragma once
// Settings: /etc/yukilaunch/config.ini (the board's defaults), then ~/.config/yukilaunch/config.ini (the user's),
// then --set section/key=value on the command line. Also the theme: theme.json, assets and QML overrides.
// The settings menu (settings.*) writes the user's file; valueChanged tells the rest to apply the new value at once.
#include <QHash>
#include <QObject>
#include <QSet>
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
    Q_PROPERTY(QVariantMap theme READ theme NOTIFY themeChanged)
    Q_PROPERTY(QString themeName READ themeName NOTIFY themeChanged)
    // For layouts that use them: the user's picture for each of two screens, and how many rows of tiles
    Q_PROPERTY(QUrl wallpaperTop READ wallpaperTop NOTIFY valueChanged)
    Q_PROPERTY(QUrl wallpaperBottom READ wallpaperBottom NOTIFY valueChanged)
    Q_PROPERTY(int tileRows READ tileRows NOTIFY valueChanged)
    Q_PROPERTY(bool store READ store NOTIFY valueChanged) // whether to offer the game store: Nav.run("store")

public:
    static Config *instance();
    static Config *create(QQmlEngine *, QJSEngine *);

    void load(const QStringList &overrides);

    QString value(const QString &key, const QString &fallback = {}) const;
    bool flag(const QString &key, bool fallback) const;
    // A setting the user changed in YukiLaunch: saved to ~/.config/yukilaunch/config.ini and used at once.
    // False if the file could not be written (the value still applies until YukiLaunch quits).
    bool setUserValue(const QString &key, const QString &value);
    bool isUserSet(const QString &key) const { return m_user.contains(key); }
    // Back to the board's default (/etc) or the built-in one.
    bool resetUserValue(const QString &key);
    bool resetAll();
    static QString userFile();
    // Installed YukiLaunch themes: folders with a theme.json, and the name it gives.
    static QList<QPair<QString, QString>> installedThemes();
    // Those of them that bring wallpapers: presets, also looked for in ~/Themes/Presets.
    static QList<QPair<QString, QString>> installedPresets();
    // A theme's wallpaper for a screen this many times as wide as high: its 16x9, 4x3 or 1x1 picture, the nearest it
    // has. For the lower of two screens, one ending in -bottom goes before the others.
    static QString wallpaperOf(const QString &theme, qreal aspect, bool bottom);
    Q_INVOKABLE QUrl themeWallpaper(qreal aspect, bool bottom = false) const;
    // Installed layouts: folders in layouts/ with a layout.json, and the name it gives.
    static QList<QPair<QString, QString>> installedLayouts();
    // general/layout: "yuki", an installed layout, or "auto" (the default), which goes by the screens: this gives the one
    // it stands for
    QString layout() const;
    // The screens in use: two, or one this many times as wide as high
    void setScreens(bool dual, qreal aspect);

    qreal scale() const;
    QUrl wallpaperTop() const { return picture(QStringLiteral("general/wallpaper_top")); }
    QUrl wallpaperBottom() const { return picture(QStringLiteral("general/wallpaper_bottom")); }
    bool store() const { return flag(QStringLiteral("romm/menu"), true); }
    int tileRows() const { return qBound(1, value(QStringLiteral("general/tile_rows"), QStringLiteral("2")).toInt(), 3); }
    QVariantMap theme() const { return m_theme; }
    QString themeName() const { return m_themeName; }

    // A theme asset, e.g. "icons/star.svg": the theme's own file if it has one, else the built-in one.
    Q_INVOKABLE QUrl asset(const QString &relative) const;
    // A built-in or theme SVG icon with currentColor replaced by the given colour, as a data URL:
    // one vector file, any colour, rendered sharp at any size.
    Q_INVOKABLE QUrl icon(const QString &name, const QString &color) const;
    // A system's logo: <logos dir or theme>/systems/<name>.svg|png, or an empty URL (cards then show the name).
    Q_INVOKABLE QUrl systemLogo(const QString &system) const;
    // The kind of machine a system is, as an icon name: cartridge, disc, handheld, arcade, computer, phone, tools
    // or gamepad (anything else).
    static QString systemIcon(const QString &system);
    // A QML file the layout or the theme brings (Single.qml, Top.qml, Bottom.qml), or an empty URL.
    QUrl themeQml(const QString &file) const;
    QString layoutDir() const; // empty for the built-in one

signals:
    void themeChanged();
    void valueChanged(const QString &key); // an empty key: every setting may have changed

private:
    Config() = default;
    void loadIni(const QString &file, QHash<QString, QString> *into);
    void applied(const QString &key);
    void loadTheme();
    static QString themeFolder(const QString &name); // empty: not installed
    QUrl picture(const QString &key) const; // empty if it is not set or gone

    QHash<QString, QString> m_values; // what applies now
    QHash<QString, QString> m_base;   // the board's defaults
    QSet<QString> m_user;             // keys set in the user's file
    QVariantMap m_theme;
    QString m_themeName;
    bool m_dual = false;
    qreal m_aspect = 0; // not known yet
    QString m_themeDir; // empty for the built-in theme
    mutable QHash<QString, QUrl> m_iconCache;
};
