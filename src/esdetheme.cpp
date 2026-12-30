#include "esdetheme.h"
#include "config.h"
#include "esde.h"
#include "library.h"

#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QLocale>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QUrl>
#include <cmath>

EsTheme *EsTheme::instance()
{
    static EsTheme *t = new EsTheme;
    return t;
}

EsTheme *EsTheme::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
    return instance();
}

const QDomDocument &EsTheme::doc(const QString &file)
{
    auto it = m_docs.find(file);
    if (it != m_docs.end())
        return *it;
    QDomDocument d;
    QFile f(file);
    if (f.open(QIODevice::ReadOnly)) {
        const auto r = d.setContent(&f);
        if (!r)
            qWarning("yukilaunch: theme file %s line %lld: %s", qPrintable(file), qlonglong(r.errorLine),
                     qPrintable(r.errorMessage));
    }
    return *m_docs.insert(file, d);
}

static QStringList splitNames(const QString &s)
{
    QStringList out;
    for (const QString &p : s.split(u',', Qt::SkipEmptyParts))
        out << p.trimmed();
    return out;
}

static qreal ratioOf(const QString &name)
{
    // "16:9", "4:3", "16:9_vertical" (portrait)
    const QStringList parts = name.split(u'_');
    const QStringList ab = parts.value(0).split(u':');
    if (ab.size() != 2)
        return 0;
    const qreal a = ab[0].toDouble(), b = ab[1].toDouble();
    if (a <= 0 || b <= 0)
        return 0;
    return parts.value(1) == u"vertical" ? b / a : a / b;
}

void EsTheme::load(const QString &themeSetting, const QString &esdeHome)
{
    m_dir.clear();
    m_cache.clear();
    m_docs.clear();
    m_solidCache.clear();
    m_aspects.clear();
    m_offered.clear();
    m_name.clear();
    if (!themeSetting.startsWith(QStringLiteral("es-de")))
        return;
    const Config *cfg = Config::instance();
    const QHash<QString, QString> es = esde::readSettings(esdeHome);

    m_name = themeSetting.section(u':', 1);
    if (m_name.isEmpty())
        m_name = es.value(QStringLiteral("Theme"), QStringLiteral("linear-es-de"));

    const QStringList roots = esde::themeRoots(esdeHome, cfg->value(QStringLiteral("esde/themes_dir")));
    for (const QString &r : roots) {
        const QString d = QDir::cleanPath(r + u'/' + m_name);
        if (QFileInfo::exists(d + QStringLiteral("/theme.xml"))) {
            m_dir = d;
            break;
        }
    }
    if (m_dir.isEmpty()) {
        qWarning("yukilaunch: ES-DE theme '%s' not found (looked in %s); using the built-in theme",
                 qPrintable(m_name), qPrintable(roots.join(QStringLiteral(", "))));
        return;
    }

    // capabilities.xml: what the theme offers
    QStringList variants, schemes, fontSizes, languages;
    // the text to show for a variant or colour scheme: its English label, else its name
    const auto offer = [this](const char *key, const QDomElement &e) {
        const QString name = e.attribute(QStringLiteral("name"));
        QString label;
        for (QDomElement l = e.firstChildElement(QStringLiteral("label")); !l.isNull(); l = l.nextSiblingElement(QStringLiteral("label")))
            if (label.isEmpty() || l.attribute(QStringLiteral("language")) == u"en_US")
                label = l.text().trimmed();
        m_offered[QLatin1String(key)] << qMakePair(name, label.isEmpty() ? name : label);
    };
    const QDomElement caps = doc(m_dir + QStringLiteral("/capabilities.xml")).documentElement();
    for (QDomElement e = caps.firstChildElement(); !e.isNull(); e = e.nextSiblingElement()) {
        const QString t = e.tagName();
        if (t == u"variant") {
            variants << e.attribute(QStringLiteral("name"));
            offer("esde/variant", e);
        } else if (t == u"colorScheme") {
            schemes << e.attribute(QStringLiteral("name"));
            offer("esde/color_scheme", e);
        }
        else if (t == u"fontSize")
            fontSizes << e.text().trimmed();
        else if (t == u"aspectRatio")
            m_aspects << e.text().trimmed();
        else if (t == u"language")
            languages << e.text().trimmed();
    }
    for (const QString &v : std::as_const(fontSizes))
        m_offered[QStringLiteral("esde/font_size")] << qMakePair(v, v);
    for (const QString &v : std::as_const(m_aspects))
        m_offered[QStringLiteral("esde/aspect_ratio")] << qMakePair(v, v);
    for (const QString &v : std::as_const(languages))
        m_offered[QStringLiteral("esde/language")] << qMakePair(v, v);
    const auto pick = [&](const char *cfgKey, const char *esKey, const QStringList &offered, const QString &fallback) {
        for (const QString &want : {cfg->value(QLatin1String(cfgKey)), es.value(QLatin1String(esKey))})
            if (!want.isEmpty() && offered.contains(want))
                return want;
        return offered.isEmpty() ? fallback : offered.first();
    };
    m_variant = pick("esde/variant", "ThemeVariant", variants, QString());
    m_colorScheme = pick("esde/color_scheme", "ThemeColorScheme", schemes, QString());
    m_fontSize = pick("esde/font_size", "ThemeFontSize", fontSizes, QString());
    QString lang = cfg->value(QStringLiteral("esde/language"), es.value(QStringLiteral("ThemeLanguage")));
    if (lang.isEmpty() || lang == u"automatic")
        lang = QLocale::system().name();
    m_language = languages.contains(lang) ? lang : QStringLiteral("en_US");
    m_aspectSetting = cfg->value(QStringLiteral("esde/aspect_ratio"), es.value(QStringLiteral("ThemeAspectRatio")));
    qInfo("yukilaunch: ES-DE theme %s: variant %s, colours %s, font size %s, language %s", qPrintable(m_dir),
          qPrintable(m_variant), qPrintable(m_colorScheme), qPrintable(m_fontSize), qPrintable(m_language));
}

QString EsTheme::aspectName(qreal aspect) const
{
    if (m_aspects.contains(m_aspectSetting))
        return m_aspectSetting;
    QString best;
    qreal bestDiff = 1e9;
    for (const QString &a : m_aspects) {
        const qreal r = ratioOf(a);
        if (r <= 0)
            continue;
        const qreal diff = std::abs(std::log(r / std::max<qreal>(aspect, 0.01)));
        if (diff < bestDiff) {
            bestDiff = diff;
            best = a;
        }
    }
    return best;
}

bool EsTheme::matches(const QString &tag, const QString &names, const Ctx &c) const
{
    const QStringList n = splitNames(names);
    if (tag == u"variant")
        return n.contains(QStringLiteral("all")) || n.contains(m_variant);
    if (tag == u"colorScheme")
        return n.contains(m_colorScheme);
    if (tag == u"fontSize")
        return n.contains(m_fontSize);
    if (tag == u"language")
        return n.contains(m_language);
    if (tag == u"aspectRatio")
        return n.contains(c.aspect);
    return false;
}

QString EsTheme::expand(const QString &s, const Ctx &c) const
{
    if (!s.contains(u"${"))
        return s;
    static const QRegularExpression re(QStringLiteral("\\$\\{([^}]+)\\}"));
    QString out;
    qsizetype last = 0;
    for (auto it = re.globalMatch(s); it.hasNext();) {
        const auto m = it.next();
        out += s.mid(last, m.capturedStart() - last);
        const QString key = m.captured(1);
        out += m_sysVars.contains(key) ? m_sysVars.value(key) : c.vars.value(key);
        last = m.capturedEnd();
    }
    return out + s.mid(last);
}

QString EsTheme::resolvePath(const QString &value, const QString &file) const
{
    if (value.isEmpty())
        return value;
    QString v = esde::expandHome(value);
    if (!QDir::isAbsolutePath(v))
        v = QFileInfo(file).absolutePath() + u'/' + v;
    return QDir::cleanPath(v);
}

void EsTheme::walkFile(const QString &file, Ctx &c, int depth)
{
    if (depth > 16 || !QFileInfo::exists(file))
        return;
    walkChildren(doc(file).documentElement(), file, c, depth);
}

void EsTheme::walkChildren(const QDomElement &parent, const QString &file, Ctx &c, int depth)
{
    for (QDomElement e = parent.firstChildElement(); !e.isNull(); e = e.nextSiblingElement()) {
        const QString tag = e.tagName();
        if (tag == u"include") {
            walkFile(resolvePath(expand(e.text().trimmed(), c), file), c, depth + 1);
        } else if (tag == u"variables") {
            if (c.varsPass)
                for (QDomElement v = e.firstChildElement(); !v.isNull(); v = v.nextSiblingElement())
                    c.vars.insert(v.tagName(), expand(v.text().trimmed(), c));
        } else if (tag == u"variant" || tag == u"colorScheme" || tag == u"fontSize" || tag == u"language"
                   || tag == u"aspectRatio") {
            if (matches(tag, e.attribute(QStringLiteral("name")), c))
                walkChildren(e, file, c, depth);
        } else if (tag == u"view") {
            if (!c.varsPass)
                for (const QString &v : splitNames(e.attribute(QStringLiteral("name"))))
                    parseView(e, v, file, c);
        }
    }
}

static bool isPathProp(const QString &p)
{
    static const QStringList paths = {QStringLiteral("path"), QStringLiteral("default"), QStringLiteral("fontPath"),
                                      QStringLiteral("staticImage"), QStringLiteral("defaultImage"),
                                      QStringLiteral("filledPath"), QStringLiteral("unfilledPath"),
                                      QStringLiteral("customBadgeIcon"), QStringLiteral("customControllerIcon")};
    return paths.contains(p);
}

void EsTheme::parseView(const QDomElement &view, const QString &viewName, const QString &file, Ctx &c)
{
    QList<EsThemeElement> &list = c.out->views[viewName];
    for (QDomElement el = view.firstChildElement(); !el.isNull(); el = el.nextSiblingElement()) {
        for (const QString &name : splitNames(el.attribute(QStringLiteral("name")))) {
            const QString key = viewName + u'|' + el.tagName() + u'|' + name;
            int idx = c.index.value(key, -1);
            if (idx < 0) {
                EsThemeElement n;
                n.type = el.tagName();
                n.name = name;
                n.order = c.order++;
                idx = int(list.size());
                list << n;
                c.index.insert(key, idx);
            }
            QVariantMap &props = list[idx].props;
            for (QDomElement p = el.firstChildElement(); !p.isNull(); p = p.nextSiblingElement()) {
                QString pname = p.tagName();
                QString value = expand(p.text().trimmed(), c);
                if (isPathProp(pname)) {
                    value = resolvePath(value, file);
                    if (pname == u"customBadgeIcon")
                        pname += u'_' + p.attribute(QStringLiteral("badge"));
                    else if (pname == u"customControllerIcon")
                        pname += u'_' + p.attribute(QStringLiteral("controller"));
                    // keep only files that exist: a missing system art file falls back to the text
                    value = QFileInfo(value).isFile() ? QUrl::fromLocalFile(value).toString() : QString();
                    props.insert(pname + QStringLiteral("File"), value.isEmpty() ? QString() : QUrl(value).toLocalFile());
                }
                props.insert(pname, value);
            }
        }
    }
}

static QString esColor(const QString &v)
{
    QString h = v.trimmed();
    if (h.startsWith(u'#'))
        h.remove(0, 1);
    if (h.size() == 6)
        return u'#' + h;
    if (h.size() == 8) // RRGGBBAA -> #AARRGGBB
        return u'#' + h.mid(6, 2) + h.left(6);
    return QStringLiteral("#ffffff");
}

QVariantMap EsTheme::solidInfo(const QString &file)
{
    auto it = m_solidCache.constFind(file);
    if (it != m_solidCache.constEnd())
        return *it;
    QVariantMap out;
    QImageReader r(file);
    const QSize s = r.size();
    if (s.isValid() && s.width() * s.height() <= 64 * 64 && !file.endsWith(u".svg", Qt::CaseInsensitive)) {
        const QImage img = r.read().convertToFormat(QImage::Format_ARGB32);
        bool uniform = !img.isNull();
        const QRgb first = uniform ? img.pixel(0, 0) : 0;
        for (int y = 0; uniform && y < img.height(); ++y)
            for (int x = 0; uniform && x < img.width(); ++x)
                uniform = img.pixel(x, y) == first;
        if (uniform)
            out.insert(QStringLiteral("rgba"), QColor::fromRgba(first));
    }
    m_solidCache.insert(file, out);
    return out;
}

void EsTheme::finish(EsThemeElement &e)
{
    static const QStringList pairs = {QStringLiteral("pos"), QStringLiteral("size"), QStringLiteral("origin"),
                                      QStringLiteral("maxSize"), QStringLiteral("itemSize"),
                                      QStringLiteral("selectedItemMargins"), QStringLiteral("folderLinkPos"),
                                      QStringLiteral("folderLinkSize"), QStringLiteral("controllerPos"),
                                      QStringLiteral("rotationOrigin"), QStringLiteral("cropSize")};
    QVariantMap typed;
    for (auto it = e.props.begin(); it != e.props.end(); ++it) {
        const QString k = it.key();
        const QString v = it.value().toString();
        if (k.endsWith(u"File")) {
            typed.insert(k, v);
        } else if (pairs.contains(k)) {
            const QStringList xy = v.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
            typed.insert(k, QVariantList{xy.value(0).toDouble(), xy.value(1).toDouble()});
        } else if (k == u"color" || k == u"colorEnd" || k.endsWith(u"Color") || k.endsWith(u"ColorEnd")
                   || k.endsWith(u"ColorDimmed")) {
            typed.insert(k, esColor(v));
        } else if (isPathProp(k) || k.startsWith(u"customBadgeIcon_") || k.startsWith(u"customControllerIcon_")) {
            typed.insert(k, v);
        } else if (v == u"true" || v == u"false") {
            typed.insert(k, v == u"true");
        } else {
            bool ok = false;
            const double d = v.toDouble(&ok);
            typed.insert(k, ok ? QVariant(d) : QVariant(v));
        }
    }
    // a tile of one colour (pixel.png and friends) is drawn as a rectangle: no texture, no tiling
    if (e.type == u"image" && !typed.value(QStringLiteral("pathFile")).toString().isEmpty()) {
        const QVariantMap s = solidInfo(typed.value(QStringLiteral("pathFile")).toString());
        if (s.contains(QStringLiteral("rgba"))) {
            QColor px = s.value(QStringLiteral("rgba")).value<QColor>();
            const QColor tint(typed.value(QStringLiteral("color"), QStringLiteral("#ffffff")).toString());
            const QColor out = QColor::fromRgbF(px.redF() * tint.redF(), px.greenF() * tint.greenF(),
                                                px.blueF() * tint.blueF(), px.alphaF() * tint.alphaF());
            typed.insert(QStringLiteral("solid"), out.name(QColor::HexArgb));
        }
    }
    static const QHash<QString, double> zDefault = {
        {QStringLiteral("image"), 30}, {QStringLiteral("video"), 30}, {QStringLiteral("animation"), 35},
        {QStringLiteral("badges"), 35}, {QStringLiteral("text"), 40}, {QStringLiteral("datetime"), 40},
        {QStringLiteral("gamelistinfo"), 45}, {QStringLiteral("rating"), 45}, {QStringLiteral("carousel"), 50},
        {QStringLiteral("grid"), 50}, {QStringLiteral("textlist"), 50}, {QStringLiteral("helpsystem"), 1000},
        {QStringLiteral("clock"), 1000}, {QStringLiteral("systemstatus"), 1000}};
    e.z = typed.contains(QStringLiteral("zIndex")) ? typed.value(QStringLiteral("zIndex")).toDouble() : zDefault.value(e.type, 30);
    e.props = typed;
}

const EsTheme::Parsed &EsTheme::parsed(const QString &system, const QString &aspect)
{
    const QString key = system + u'|' + aspect;
    auto it = m_cache.constFind(key);
    if (it != m_cache.constEnd())
        return *it;

    // system variables, as ES-DE: collections use the auto-* theme folders
    const Library *lib = Library::instance();
    const int i = lib->indexOfSystem(system);
    QString name = system, full = system, theme = system;
    QString kind = QStringLiteral("system");
    if (i >= 0) {
        const System &s = lib->system(i);
        full = s.def.fullName;
        theme = s.def.theme.isEmpty() ? s.def.name : s.def.theme;
        if (s.kind == System::Favorites) {
            theme = QStringLiteral("auto-favorites");
            kind = QStringLiteral("auto");
        } else if (s.kind == System::Recent) {
            theme = QStringLiteral("auto-lastplayed");
            kind = QStringLiteral("auto");
        }
    }
    m_sysVars = {
        {QStringLiteral("system.name"), name},
        {QStringLiteral("system.fullName"), full},
        {QStringLiteral("system.theme"), theme},
        {QStringLiteral("system.name.autoCollections"), kind == u"auto" ? name : QString()},
        {QStringLiteral("system.fullName.autoCollections"), kind == u"auto" ? full : QString()},
        {QStringLiteral("system.theme.autoCollections"), kind == u"auto" ? theme : QString()},
        {QStringLiteral("system.name.customCollections"), QString()},
        {QStringLiteral("system.fullName.customCollections"), QString()},
        {QStringLiteral("system.theme.customCollections"), QString()},
        {QStringLiteral("system.name.noCollections"), kind == u"system" ? name : QString()},
        {QStringLiteral("system.fullName.noCollections"), kind == u"system" ? full : QString()},
        {QStringLiteral("system.theme.noCollections"), kind == u"system" ? theme : QString()},
    };

    Parsed out;
    QString file = m_dir + u'/' + theme + QStringLiteral("/theme.xml"); // a system's own folder, as slate-es-de
    if (!QFileInfo::exists(file))
        file = m_dir + QStringLiteral("/theme.xml");
    Ctx c;
    c.aspect = aspect;
    c.out = &out;
    walkFile(file, c, 0);   // variables
    c.varsPass = false;
    walkFile(file, c, 0);   // views
    for (auto v = out.views.begin(); v != out.views.end(); ++v) {
        for (EsThemeElement &e : *v)
            finish(e);
        std::stable_sort(v->begin(), v->end(), [](const EsThemeElement &a, const EsThemeElement &b) {
            return a.z != b.z ? a.z < b.z : a.order < b.order;
        });
    }
    return *m_cache.insert(key, out);
}

const QList<EsThemeElement> &EsTheme::elements(const QString &view, const QString &system, qreal aspect)
{
    static const QList<EsThemeElement> none;
    if (!active())
        return none;
    const Parsed &p = parsed(system, aspectName(aspect));
    auto it = p.views.constFind(view);
    return it == p.views.constEnd() ? none : *it;
}

QVariantMap EsTheme::elementProps(const QString &view, const QString &system, const QString &type,
                                  const QString &name, qreal aspect)
{
    for (const EsThemeElement &e : elements(view, system, aspect))
        if (e.type == type && e.name == name)
            return e.props;
    return {};
}

QString EsTheme::formatDate(const QVariant &msecs, const QString &format, bool relative) const
{
    const qint64 ms = msecs.toLongLong();
    if (ms <= 0)
        return {};
    const QDateTime t = QDateTime::fromMSecsSinceEpoch(ms);
    if (relative) {
        const qint64 days = t.date().daysTo(QDate::currentDate());
        if (days <= 0)
            return QStringLiteral("today");
        if (days == 1)
            return QStringLiteral("yesterday");
        if (days < 30)
            return QStringLiteral("%1 days ago").arg(days);
        if (days < 365)
            return QStringLiteral("%1 months ago").arg(days / 30);
        return QStringLiteral("%1 years ago").arg(days / 365);
    }
    static const QHash<QChar, QString> map = {
        {u'Y', QStringLiteral("yyyy")}, {u'y', QStringLiteral("yy")}, {u'm', QStringLiteral("MM")},
        {u'd', QStringLiteral("dd")},   {u'e', QStringLiteral("d")},  {u'H', QStringLiteral("HH")},
        {u'I', QStringLiteral("hh")},   {u'M', QStringLiteral("mm")}, {u'S', QStringLiteral("ss")},
        {u'b', QStringLiteral("MMM")},  {u'B', QStringLiteral("MMMM")}, {u'a', QStringLiteral("ddd")},
        {u'A', QStringLiteral("dddd")}, {u'p', QStringLiteral("AP")},
    };
    const QString fmt = format.isEmpty() ? QStringLiteral("%Y-%m-%d") : format;
    QString out;
    for (qsizetype i = 0; i < fmt.size(); ++i) {
        if (fmt[i] == u'%' && i + 1 < fmt.size()) {
            const QChar c = fmt[++i];
            out += map.contains(c) ? QLocale::c().toString(t, map.value(c)) : QString(c);
        } else {
            out += fmt[i];
        }
    }
    return out;
}

// --- EsElementModel ---

int EsElementModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

QVariant EsElementModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};
    const EsThemeElement &e = m_rows[index.row()];
    switch (role) {
    case TypeRole: return e.type;
    case NameRole: return e.name;
    case PropsRole: return e.props;
    }
    return {};
}

QHash<int, QByteArray> EsElementModel::roleNames() const
{
    return {{TypeRole, "type"}, {NameRole, "name"}, {PropsRole, "props"}};
}

void EsElementModel::setView(const QString &v)
{
    if (v == m_view)
        return;
    m_view = v;
    refresh();
    emit changed();
}

void EsElementModel::setSystem(const QString &s)
{
    if (s == m_system)
        return;
    m_system = s;
    refresh();
    emit changed();
}

void EsElementModel::setAspect(qreal a)
{
    if (qFuzzyCompare(a, m_aspect))
        return;
    m_aspect = a;
    refresh();
    emit changed();
}

void EsElementModel::refresh()
{
    QList<EsThemeElement> rows;
    if (!m_view.isEmpty() && !m_system.isEmpty())
        for (const EsThemeElement &e : EsTheme::instance()->elements(m_view, m_system, m_aspect))
            if (e.props.value(QStringLiteral("visible"), true).toBool())
                rows << e;
    bool sameShape = rows.size() == m_rows.size();
    for (qsizetype i = 0; sameShape && i < rows.size(); ++i)
        sameShape = rows[i].type == m_rows[i].type && rows[i].name == m_rows[i].name;
    if (!sameShape) {
        beginResetModel();
        m_rows = rows;
        endResetModel();
        return;
    }
    for (qsizetype i = 0; i < rows.size(); ++i) {
        if (rows[i].props != m_rows[i].props) {
            m_rows[i] = rows[i];
            emit dataChanged(index(int(i)), index(int(i)), {PropsRole});
        }
    }
}
