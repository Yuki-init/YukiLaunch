#pragma once
// ES-DE themes: reads an ES-DE theme (theme.xml and its includes, capabilities.xml) and gives each window the
// elements of a view ("system" or "gamelist") for a system, resolved for the chosen variant, colour scheme,
// font size, language and the aspect ratio closest to that window's. QML draws them (EsThemeView.qml).
//
// Selection, first match wins: config [esde] variant/color_scheme/font_size/aspect_ratio/language, then ES-DE's own
// settings (ThemeVariant, ThemeColorScheme, ...), then the theme's first declared value.
// Supported elements: image, video (its static image), text, datetime, rating, textlist, carousel, gamelistinfo,
// badges, helpsystem, clock, systemstatus. Not drawn: grid, animations, video playback.
#include <QAbstractListModel>
#include <QDomDocument>
#include <QHash>
#include <QObject>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

struct EsThemeElement
{
    QString type, name;
    QVariantMap props;
    double z = 0;
    int order = 0;
};

class EsTheme : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool active READ active CONSTANT)
    Q_PROPERTY(QString name READ name CONSTANT)
    Q_PROPERTY(QString variant READ variant CONSTANT)
    Q_PROPERTY(QString colorScheme READ colorScheme CONSTANT)

public:
    static EsTheme *instance();
    static EsTheme *create(QQmlEngine *, QJSEngine *);

    // themeSetting: "es-de" (the theme ES-DE is set to use) or "es-de:<theme folder name>"; anything else unloads it
    void load(const QString &themeSetting, const QString &esdeHome);
    bool active() const { return !m_dir.isEmpty(); }
    QString name() const { return m_name; }
    QString variant() const { return m_variant; }
    QString colorScheme() const { return m_colorScheme; }
    QString dir() const { return m_dir; }
    // What the theme's capabilities.xml offers for a setting (esde/variant, ...): value and text to show.
    QList<QPair<QString, QString>> offered(const QString &key) const { return m_offered.value(key); }

    const QList<EsThemeElement> &elements(const QString &view, const QString &system, qreal aspect);
    // One element's properties for another system: carousel items show each system's own art.
    Q_INVOKABLE QVariantMap elementProps(const QString &view, const QString &system, const QString &type,
                                         const QString &name, qreal aspect);
    Q_INVOKABLE QString aspectName(qreal aspect) const;
    // ES-DE's strftime-style format (%Y-%m-%d) for a date; relative: "3 days ago" style
    Q_INVOKABLE QString formatDate(const QVariant &msecs, const QString &format, bool relative) const;

private:
    EsTheme() = default;
    struct Parsed
    {
        QHash<QString, QList<EsThemeElement>> views;
    };
    struct Ctx
    {
        bool varsPass = true;
        QString aspect;
        QHash<QString, QString> vars;
        Parsed *out = nullptr;
        QHash<QString, int> index; // view|type|name -> position in out->views[view]
        int order = 0;
    };

    const Parsed &parsed(const QString &system, const QString &aspect);
    void walkFile(const QString &file, Ctx &c, int depth);
    void walkChildren(const QDomElement &parent, const QString &file, Ctx &c, int depth);
    void parseView(const QDomElement &view, const QString &viewName, const QString &file, Ctx &c);
    bool matches(const QString &tag, const QString &names, const Ctx &c) const;
    QString expand(const QString &s, const Ctx &c) const;
    QString resolvePath(const QString &value, const QString &file) const;
    void finish(EsThemeElement &e);
    QVariantMap solidInfo(const QString &file);
    const QDomDocument &doc(const QString &file);

    QString m_dir, m_name;
    QString m_variant, m_colorScheme, m_fontSize, m_language, m_aspectSetting;
    QStringList m_aspects;
    QHash<QString, QList<QPair<QString, QString>>> m_offered;
    QHash<QString, QDomDocument> m_docs;
    QHash<QString, Parsed> m_cache;           // system|aspect
    QHash<QString, QVariantMap> m_solidCache; // image file -> {solid: true, color} or {}
    QHash<QString, QString> m_sysVars;        // set while parsing one system
};

// The elements of one view for one window, as a model. When the selected system changes and the theme has the
// same elements for it (the usual case), rows are updated in place instead of rebuilt.
class EsElementModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString view READ view WRITE setView NOTIFY changed)
    Q_PROPERTY(QString system READ system WRITE setSystem NOTIFY changed)
    Q_PROPERTY(qreal aspect READ aspect WRITE setAspect NOTIFY changed)

public:
    enum Role { TypeRole = Qt::UserRole + 1, NameRole, PropsRole };
    using QAbstractListModel::QAbstractListModel;
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString view() const { return m_view; }
    QString system() const { return m_system; }
    qreal aspect() const { return m_aspect; }
    void setView(const QString &v);
    void setSystem(const QString &s);
    void setAspect(qreal a);

signals:
    void changed();

private:
    void refresh();
    QString m_view, m_system;
    qreal m_aspect = 4.0 / 3.0;
    QList<EsThemeElement> m_rows;
};
