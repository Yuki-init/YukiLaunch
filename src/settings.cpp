#include "settings.h"
#include "config.h"
#include "device.h"
#include "input.h"
#include "library.h"
#include "media.h"
#include "nav.h"
#include "panel.h"
#include "romm.h"
#include "store.h"

#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlEngine>
#include <QScreen>

using Choices = QList<QPair<QString, QString>>;
#define S(x) QStringLiteral(x)

// The first menu, in order.
struct TopPage
{
    QString id, label, desc;
};
static const QList<TopPage> &topPages()
{
    static const QList<TopPage> pages = {
        {S("appearance"), S("Appearance"), S("Theme, colors, text size, clock and backgrounds.")},
        {S("screens"), S("Screens"), S("One or two screens, and which one YukiLaunch uses.")},
        {S("controls"), S("Controls"), S("Which button confirms, where A is, and scrolling speed.")},
        {S("library"), S("Games and folders"), S("Where games and artwork are, and which lists to show.")},
        {S("media"), S("Music, videos and photos"), S("Their folders, and how they play.")},
        {S("emulators"), S("Emulators"), S("The emulator each system starts its games with.")},
        {S("store"), S("Game store"), S("Your RomM server, and how its games are downloaded.")},
        {S("about"), S("About"), S("Version, files and resetting the settings.")},
    };
    return pages;
}

QVariantList Settings::pageList()
{
    QVariantList out;
    for (const TopPage &p : topPages())
        out << QVariantMap{{S("id"), p.id}, {S("label"), p.label}, {S("desc"), p.desc}};
    return out;
}

// --- SettingsModel ---

int SettingsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

QVariant SettingsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};
    const SettingRow &r = m_rows[index.row()];
    static const QHash<int, QString> kinds = {
        {SettingRow::Page, S("page")},     {SettingRow::Toggle, S("toggle")}, {SettingRow::Choice, S("choice")},
        {SettingRow::Folder, S("folder")}, {SettingRow::Option, S("option")}, {SettingRow::Action, S("action")},
        {SettingRow::Info, S("info")}};
    switch (role) {
    case LabelRole: return r.label;
    case ValueRole: return r.value;
    case KindRole: return kinds.value(r.kind);
    case OnRole: return r.on;
    case ChangedRole: return r.changed;
    case ChoicesRole: {
        QStringList texts;
        for (const auto &c : r.choices)
            texts << c.second;
        return texts;
    }
    case ChoiceRole:
        for (int i = 0; i < r.choices.size(); ++i)
            if (r.choices[i].second == r.value)
                return i;
        return -1;
    }
    return {};
}

QHash<int, QByteArray> SettingsModel::roleNames() const
{
    return {{LabelRole, "label"}, {ValueRole, "value"}, {KindRole, "kind"}, {OnRole, "on"}, {ChangedRole, "changed"},
            {ChoicesRole, "choices"}, {ChoiceRole, "choice"}};
}

// The same rows with other values are updated in place, so the list keeps its position.
void SettingsModel::setRows(const QList<SettingRow> &rows)
{
    bool same = rows.size() == m_rows.size();
    for (qsizetype i = 0; same && i < rows.size(); ++i)
        same = rows[i].id == m_rows[i].id && rows[i].kind == m_rows[i].kind;
    if (!same) {
        beginResetModel();
        m_rows = rows;
        endResetModel();
        return;
    }
    for (qsizetype i = 0; i < rows.size(); ++i) {
        if (rows[i] == m_rows[i])
            continue;
        m_rows[i] = rows[i];
        emit dataChanged(index(int(i)), index(int(i)));
    }
}

// --- Settings ---

Settings *Settings::instance()
{
    static Settings *s = new Settings;
    return s;
}

Settings *Settings::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
    return instance();
}

Settings::Settings() : m_model(new SettingsModel(this))
{
    // counts, systems and screens can change while the menu is open
    connect(Library::instance(), &Library::changed, this, &Settings::refresh);
    connect(Romm::instance(), &Romm::pairedChanged, this, &Settings::refresh);
    connect(qApp, &QGuiApplication::screenAdded, this, &Settings::refresh);
    connect(qApp, &QGuiApplication::screenRemoved, this, &Settings::refresh, Qt::QueuedConnection);
}

// --- rows ---

static SettingRow info(const QString &label, const QString &value, const QString &desc = {})
{
    SettingRow r;
    r.kind = SettingRow::Info;
    r.id = r.label = label;
    r.value = value;
    r.desc = desc;
    return r;
}

static SettingRow simple(SettingRow::Kind kind, const QString &id, const QString &label, const QString &desc)
{
    SettingRow r;
    r.kind = kind;
    r.id = id;
    r.label = label;
    r.desc = desc;
    return r;
}

static SettingRow toggle(const QString &key, const QString &label, bool fallback, const QString &desc)
{
    SettingRow r = simple(SettingRow::Toggle, key, label, desc);
    r.on = Config::instance()->flag(key, fallback);
    r.value = r.on ? S("On") : S("Off");
    r.changed = Config::instance()->isUserSet(key);
    return r;
}

static SettingRow choice(const QString &key, const QString &label, const Choices &choices, const QString &fallback,
                         const QString &desc)
{
    SettingRow r = simple(SettingRow::Choice, key, label, desc);
    r.choices = choices;
    r.fallback = fallback;
    const QString v = Config::instance()->value(key, fallback);
    r.value = v; // a value typed into the file that is not in the list
    for (const auto &c : choices)
        if (c.first == v)
            r.value = c.second;
    r.changed = Config::instance()->isUserSet(key);
    return r;
}

static QString shortPath(const QString &path)
{
    const QString home = QDir::homePath();
    return path == home || path.startsWith(home + u'/') ? u'~' + path.mid(home.size()) : path;
}

static SettingRow folder(const QString &key, const QString &label, const QString &unset, const QString &desc)
{
    SettingRow r = simple(SettingRow::Folder, key, label, desc);
    const QString v = Config::instance()->value(key);
    r.value = v.isEmpty() ? unset : shortPath(v);
    r.fallback = unset;
    r.changed = Config::instance()->isUserSet(key);
    return r;
}

static const QStringList &pictureTypes()
{
    static const QStringList types = {S("*.png"), S("*.jpg"), S("*.jpeg"), S("*.webp"), S("*.svg")};
    return types;
}

static SettingRow pictureFile(const QString &key, const QString &label, const QString &desc)
{
    SettingRow r = folder(key, label, Config::wallpaperOf(Config::instance()->value(S("general/theme")), 1, false).isEmpty() ? S("From the colors") : S("From the preset"), desc);
    r.files = true;
    if (const QString v = Config::instance()->value(key); !v.isEmpty())
        r.value = QFileInfo(v).fileName();
    return r;
}

static Choices sameAsEsde()
{
    return {{S(""), S("Same as ES-DE")}, {S("true"), S("On")}, {S("false"), S("Off")}};
}

// Presets are colour themes with wallpapers: a row of their own, and not among the colours.
static void colorRows(QList<SettingRow> *rows)
{
    const Choices presets = Config::installedPresets();
    const QString now = Config::instance()->value(S("general/theme"), S("auto"));
    bool inUse = false;
    for (const auto &p : presets)
        inUse = inUse || p.first == now;
    if (!presets.isEmpty()) {
        SettingRow r = choice(S("general/theme"), S("Preset"), Choices{{S("auto"), S("None")}} + presets, S("auto"),
                              S("Colors and wallpapers that belong together. Your own are in Themes/Presets in the home folder."));
        if (!inUse)
            r.value = S("None");
        r.changed = r.changed && inUse;
        r.listOnly = true;
        *rows << r;
    }
    Choices colors = {{S("auto"), S("Made for the theme")}, {S("default"), S("Midnight")}};
    for (const auto &t : Config::installedThemes())
        if (!presets.contains(t))
            colors << t;
    SettingRow r = choice(S("general/theme"), S("Colors"), colors, S("auto"), S("Any of them works with every theme."));
    if (inUse) {
        r.value = S("From the preset");
        r.changed = false;
    }
    *rows << r;
}

static Choices screenChoices(const QString &key)
{
    Choices c = {{S(""), S("Automatic")}};
    const QString set = Config::instance()->value(key);
    bool found = set.isEmpty();
    for (const QScreen *s : QGuiApplication::screens()) {
        c << qMakePair(s->name(), S("%1 (%2x%3)").arg(s->name()).arg(s->geometry().width()).arg(s->geometry().height()));
        found = found || s->name() == set;
    }
    if (!found)
        c << qMakePair(set, set + S(" (not connected)"));
    return c;
}

QList<SettingRow> Settings::folderPage(const Frame &f) const
{
    QList<SettingRow> rows;
    const QDir dir(f.dir);
    SettingRow use = simple(SettingRow::Option, S("use"), S("Use this folder"), f.dir);
    if (!f.row.files)
        rows << use;
    rows << simple(SettingRow::Option, S("default"), S("Use the default"), f.row.fallback);
    if (!dir.isRoot())
        rows << simple(SettingRow::Page, S(".."), S("Up one folder"), QFileInfo(f.dir).absolutePath());
    for (const QString &d : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase))
        rows << simple(SettingRow::Page, d, d, dir.absoluteFilePath(d));
    if (f.row.files)
        for (const QString &p : dir.entryList(pictureTypes(), QDir::Files, QDir::Name | QDir::IgnoreCase))
            rows << simple(SettingRow::Option, S("file:") + p, p, dir.absoluteFilePath(p));
    return rows;
}

QList<SettingRow> Settings::gamePage() const
{
    const Library *lib = Library::instance();
    const int id = lib->idOfPath(m_gamePath);
    if (id < 0)
        return {info(S("This game is gone"), {}, m_gamePath)};
    const Game &g = lib->game(id);
    const System *s = lib->realSystem(g.system);
    QList<SettingRow> rows;
    const auto onOff = [&](const QString &key, const QString &label, bool on, bool changed, const QString &desc) {
        SettingRow r = simple(SettingRow::Toggle, key, label, desc);
        r.on = on;
        r.value = on ? S("On") : S("Off");
        r.changed = changed;
        rows << r;
    };
    if (s && s->def.commands.size() > 1) {
        SettingRow r = simple(SettingRow::Choice, S("game/emulator"), S("Emulator"),
                              S("For this game only. The whole system's is under Settings, Emulators."));
        r.choices << qMakePair(QString(), S("Same as the system: ") + lib->emulatorOf(g, false));
        for (const esde::Command &c : s->def.commands)
            r.choices << qMakePair(c.label, c.label);
        r.value = lib->emulatorOf(g);
        r.changed = !g.emulator.isEmpty();
        r.listOnly = true;
        rows << r;
    }
    if (g.discs.size() > 1) {
        SettingRow r = simple(SettingRow::Choice, S("game/disc"), S("Start with"),
                              g.discs.contains(g.path) ? S("All discs lets RetroArch change them while you play. Other emulators start disc 1.")
                                                       : S("All discs starts the game's own list (.m3u)."));
        r.choices << qMakePair(S("0"), S("All discs"));
        for (int i = 1; i <= g.discs.size(); ++i)
            r.choices << qMakePair(QString::number(i), S("Disc %1").arg(i));
        r.fallback = S("0");
        r.value = r.choices.value(g.disc, r.choices.first()).second;
        r.changed = g.disc > 0;
        rows << r;
    }
    onOff(S("game/favorite"), S("Favorite"), g.favorite, false, S("Lists it under Favorites too."));
    onOff(S("game/hidden"), S("Hide this game"), g.hidden, g.hidden != g.esdeHidden,
          S("Leaves it out of every list. To find it again, turn on Show hidden games under Games and folders."));
    rows << info(S("Played"), g.playCount == 0 ? S("Never") : S("%1 times").arg(g.playCount) + (g.seconds >= 60 ? S(", ") + Library::duration(g.seconds) : QString()));
    if (s)
        rows << info(S("System"), s->def.fullName);
    rows << info(S("File"), QFileInfo(g.path).fileName(), shortPath(g.path));
    return rows;
}

QString Settings::stored(const QString &key, const QString &fallback) const
{
    if (key == u"device/brightness")
        return QString::number(Device::brightness());
    if (!key.startsWith(u"game/"))
        return Config::instance()->value(key, fallback);
    const int id = Library::instance()->idOfPath(m_gamePath);
    if (id >= 0 && key == u"game/disc")
        return QString::number(Library::instance()->game(id).disc);
    return id >= 0 && key == u"game/emulator" ? Library::instance()->game(id).emulator : QString();
}

QList<SettingRow> Settings::page(const Frame &f) const
{
    const Config *cfg = Config::instance();
    const Library *lib = Library::instance();
    QList<SettingRow> rows;

    if (f.page.isEmpty() || f.page == u"all") {
        for (const TopPage &p : topPages())
            rows << simple(SettingRow::Page, p.id, p.label, p.desc);

    } else if (f.page == u"choose") {
        const QString v = stored(f.row.id, f.row.fallback);
        const int gid = f.row.id == u"game/emulator" ? lib->idOfPath(m_gamePath) : -1;
        const System *sys = f.row.id.startsWith(u"emulators/") ? lib->realSystem(f.row.id.section(u'/', 1))
                          : gid >= 0 ? lib->realSystem(lib->game(gid).system) : nullptr;
        for (const auto &c : f.row.choices) {
            SettingRow r = simple(SettingRow::Option, c.first, c.second, f.row.desc);
            r.on = c.first == v;
            if (sys)
                for (const esde::Command &cmd : sys->def.commands)
                    if (cmd.label == c.first && !lib->commandAvailable(*sys, cmd))
                        r.value = S("not installed");
            rows << r;
        }

    } else if (f.page == u"folder") {
        rows = folderPage(f);

    } else if (f.page == u"game") {
        rows = gamePage();

    } else if (f.page == u"confirm-reset") {
        rows << simple(SettingRow::Option, S("cancel"), S("Keep my settings"), S("Goes back without changing anything."));
        rows << simple(SettingRow::Option, S("reset"), S("Reset everything"),
                       S("Every setting goes back to this device's default. Favorites and play history stay."));

    } else if (f.page == u"quick") {
        rows << choice(S("general/layout"), S("Theme"), Choices{{S("auto"), S("Automatic")}, {S("yuki"), S("Yuki")}} + Config::installedLayouts(), S("auto"),
                       S("Automatic: Cross on a wide screen, Yuki on a 4:3 or square one, Folio on two."));
        colorRows(&rows);
        rows.last().listOnly = rows.first().listOnly = true; // a look at the list, not a rebuild for each step
        rows << pictureFile(S("general/wallpaper_top"), S("Top wallpaper"), S("Your own picture for the top screen."));
        rows << pictureFile(S("general/wallpaper_bottom"), S("Bottom wallpaper"), S("Your own picture for the touch screen."));
        if (const int now = Device::brightness(); now > 0) {
            SettingRow r = simple(SettingRow::Choice, S("device/brightness"), S("Screen brightness"), S("Of the built-in screens."));
            for (int i = 1; i <= 5; ++i)
                r.choices << qMakePair(QString::number(i), QString::number(i));
            r.value = QString::number(now);
            r.ordered = true;
            rows << r;
        }
        SettingRow tiles = choice(S("general/tile_rows"), S("Rows of tiles"), {{S("1"), S("1")}, {S("2"), S("2")}, {S("3"), S("3")}}, S("2"),
                                  S("More rows show more at once, smaller."));
        tiles.ordered = true;
        rows << tiles;
        rows << toggle(S("general/clock24"), S("24-hour clock"), true, S("Off shows am and pm."));
        rows << simple(SettingRow::Page, S("all"), S("All settings"), S("Screens, controls, games, emulators and more."));

    } else if (f.page == u"appearance") {
        rows << choice(S("general/layout"), S("Theme"), Choices{{S("auto"), S("Automatic")}, {S("yuki"), S("Yuki")}} + Config::installedLayouts(), S("auto"),
                       S("Automatic: Cross on a wide screen, Yuki on a 4:3 or square one, Folio on two. A theme made for one screen is not used on two, nor the other way round."));
        colorRows(&rows);
        Choices sizes;
        for (int p = 70; p <= 160; p += 5)
            sizes << qMakePair(QString::number(p / 100.0), S("%1%").arg(p));
        SettingRow scale = choice(S("general/scale"), S("Text and layout size"), sizes, S("1"), S("Makes everything larger or smaller."));
        scale.value = S("%1%").arg(qRound(cfg->scale() * 100));
        scale.ordered = true;
        rows << scale;
        rows << toggle(S("general/clock24"), S("24-hour clock"), true, S("Off shows am and pm."));
        rows << choice(S("general/backdrop"), S("Game art behind the list"),
                       {{S(""), S("As the theme sets")}, {S("true"), S("On")}, {S("false"), S("Off")}}, {},
                       S("Shows the selected game's screenshot, dimmed, in the background. Off uses a little less memory."));
        rows << toggle(S("general/game_pictures"), S("Background pictures from games"), true,
                       S("Shows the picture that PSP and PS3 games bring along, or a game's fan art, in place of its screenshot."));
        rows << folder(S("general/logos"), S("System logos"), S("From the theme"),
                       S("A folder with a logo for each system, named like snes.svg or snes.png."));

    } else if (f.page == u"screens") {
        const bool two = QGuiApplication::screens().size() > 1;
        Choices layouts = {{S("auto"), S("Automatic")}, {S("single"), S("One screen")}};
        if (two || Nav::instance()->dual() || cfg->value(S("screens/layout")) == u"dual")
            layouts << qMakePair(S("dual"), S("Two screens"));
        rows << choice(S("screens/layout"), S("Layout"), layouts, S("auto"),
                       S("Automatic uses both built-in screens where there are two, and one screen otherwise."));
        rows << toggle(S("screens/prefer_external"), S("Use a TV or monitor when connected"), true,
                       S("Off stays on the built-in screen."));
        rows << choice(S("screens/single"), S("Screen for one-screen layout"), screenChoices(S("screens/single")), {},
                       S("Automatic uses the TV or monitor if one is connected, else the main screen."));
        if (two || Nav::instance()->dual()) {
            rows << choice(S("screens/top"), S("Top screen"), screenChoices(S("screens/top")), {},
                           S("Shows the art and details in the two-screen layout."));
            rows << choice(S("screens/bottom"), S("Bottom screen"), screenChoices(S("screens/bottom")), {},
                           S("Shows the list to touch in the two-screen layout."));
            rows << toggle(S("screens/game_menu"), S("Game menu on the bottom screen"), true,
                           S("While a game plays on the top screen: restore points, pause, reset and quit, to touch."));
            if (cfg->flag(S("screens/game_menu"), true))
                rows << simple(SettingRow::Page, S("two-screens"), S("Games that use both screens"), S("The systems that get the bottom screen to themselves."));
            rows << toggle(S("screens/swap"), S("Swap top and bottom"), false, S("Use this if the two screens are the wrong way round."));
        }

    } else if (f.page == u"two-screens") {
        for (const System &s : lib->realSystems()) {
            if (s.def.name == u"tools")
                continue;
            SettingRow r = toggle(S("two_screens/") + s.def.name, s.def.fullName, GamePanel::usesBothScreens(s.def.name),
                                  S("On: no game menu below while this system's games run."));
            rows << r;
        }

    } else if (f.page == u"controls") {
        rows << choice(S("input/swap_ab"), S("Confirm with"), {{S("false"), S("A")}, {S("true"), S("B")}}, S("false"),
                       S("The other one goes back."));
        rows << choice(S("input/labels"), S("Where the A button is"),
                       {{S("nintendo"), S("On the right (Nintendo)")}, {S("xbox"), S("At the bottom (Xbox)")}},
                       S("nintendo"), S("Set this to match the letters on your controller."));
        SettingRow speed = choice(S("input/repeat"), S("Scrolling speed"),
                                  {{S("slow"), S("Slow")}, {S("normal"), S("Normal")}, {S("fast"), S("Fast")}}, S("normal"),
                                  S("How fast lists move while a direction is held."));
        speed.ordered = true;
        rows << speed;

    } else if (f.page == u"library") {
        rows << folder(S("library/rom_dir"), S("Games folder"), S("Same as ES-DE"),
                       S("Has one folder per system, such as snes. Now: ") + shortPath(lib->romDirectory()));
        rows << folder(S("library/media_dir"), S("Artwork folder"), S("Same as ES-DE"),
                       S("Covers and screenshots, as ES-DE's scraper saves them. Now: ") + shortPath(lib->mediaDirectory()));
        rows << folder(S("esde/home"), S("ES-DE data folder"), S("Automatic"),
                       S("Has ES-DE's settings and game lists. YukiLaunch only reads it. Now: ") + shortPath(lib->esdeHome()));
        rows << choice(S("library/systems"), S("Order of the systems"), {{S("maker"), S("Manufacturer")}, {S("name"), S("Name")}}, S("maker"),
                       S("Manufacturer puts each maker's systems together, the oldest first. L and R jump from one maker to the next."));
        rows << choice(S("library/sort"), S("Sort games by"),
                       {{S("name"), S("Name")}, {S("played"), S("Last played")}, {S("time"), S("Play time")},
                        {S("rating"), S("Rating")}, {S("newest"), S("Newest first")}, {S("oldest"), S("Oldest first")}},
                       S("name"), S("Newest and oldest go by the year a game came out."));
        rows << choice(S("library/favorites_first"), S("Favorites first"), sameAsEsde(), {}, S("Lists favorites above a system's other games."));
        rows << choice(S("library/show_hidden"), S("Show hidden games"), sameAsEsde(), {}, S("Games hidden here (Start, Game options) or in ES-DE."));
        rows << toggle(S("library/group_discs"), S("Show multi-disc games once"), true, S("Off lists every disc by itself. Your files stay as they are either way."));
        rows << toggle(S("library/apps_first"), S("Tools, ports and emulators first"), true, S("Keeps them together at the start of the systems. Off lists them by name."));
        rows << toggle(S("library/show_favorites"), S("Favorites list"), true, S("Shows all your favorites together, next to the systems."));
        rows << toggle(S("library/show_recent"), S("Recently played list"), true, S("Shows the games you played last, next to the systems."));
        rows << toggle(S("library/show_most_played"), S("Most played list"), false, S("Shows the games you spent the most time in."));
        rows << toggle(S("library/show_collections"), S("ES-DE collections"), true, S("Shows the custom collections that are switched on in ES-DE."));
        SettingRow count = choice(S("library/recent_count"), S("Recently played: how many"),
                                  {{S("10"), S("10")}, {S("25"), S("25")}, {S("50"), S("50")}, {S("100"), S("100")}}, S("50"),
                                  S("The most games the recently played list shows."));
        count.ordered = true;
        rows << count;
        rows << simple(SettingRow::Action, S("reload"), S("Reload games"), S("Looks for new and removed games."));

    } else if (f.page == u"media") {
        const QString now = S("Now: ");
        rows << folder(S("media/music_dir"), S("Music folder"), S("Your Music folder"),
                       S("Music shows in the menu once there is some. ") + now + shortPath(Media::folder(S("music"))));
        rows << folder(S("media/video_dir"), S("Videos folder"), S("Your Videos folder"),
                       S("Videos show in the menu once there are some. ") + now + shortPath(Media::folder(S("video"))));
        rows << folder(S("media/photo_dir"), S("Photos folder"), S("Your Pictures folder"),
                       S("Photos show in the menu once there are some. ") + now + shortPath(Media::folder(S("photo"))));
        rows << toggle(S("media/music_in_games"), S("Music during games"), false, S("Off pauses the music while a game runs."));
        rows << choice(S("media/game_sounds"), S("Sounds from games"), {{S("off"), S("Off")}, {S("once"), S("Once")}, {S("repeat"), S("Repeat")}}, S("once"),
                       S("Plays the sound that some PSP and PS3 games bring along while the game is selected. Needs mpv."));
        SettingRow slide = choice(S("media/slide_seconds"), S("Slideshow speed"),
                                  {{S("3"), S("3 seconds")}, {S("5"), S("5 seconds")}, {S("10"), S("10 seconds")}, {S("30"), S("30 seconds")}},
                                  S("5"), S("How long a slideshow shows each photo."));
        slide.ordered = true;
        rows << slide;

    } else if (f.page == u"emulators") {
        for (const System &s : lib->realSystems()) {
            if (s.def.commands.size() < 2)
                continue;
            QString automatic = s.def.commands.first().label;
            for (const esde::Command &c : s.def.commands)
                if (c.label == s.altLabel)
                    automatic = c.label;
            Choices c = {{QString(), S("Automatic: ") + automatic}};
            for (const esde::Command &cmd : s.def.commands)
                c << qMakePair(cmd.label, cmd.label);
            SettingRow r = choice(S("emulators/") + s.def.name, s.def.fullName, c, {},
                                  S("Automatic follows ES-DE. A game with its own emulator keeps it."));
            if (!r.changed || cfg->value(r.id).isEmpty())
                r.value = automatic;
            r.listOnly = true;
            rows << r;
        }
        if (rows.isEmpty())
            rows << info(S("Nothing to choose"), {}, S("None of the systems with games offers more than one emulator."));

    } else if (f.page == u"store") {
        const Romm *romm = Romm::instance();
        if (romm->paired()) {
            rows << info(S("Connected to"), romm->serverText(), S("The games on it are under Start, Game store."));
            rows << simple(SettingRow::Action, S("romm-open"), S("Open the game store"), S("Browse and download."));
            rows << simple(SettingRow::Action, S("romm-leave"), S("Disconnect"), S("This device forgets the server. Downloaded games stay."));
        } else {
            rows << simple(SettingRow::Action, S("romm-open"), S("Connect to RomM"), S("For the games of your own RomM server (5.0 or newer). You approve this device in its web page."));
        }
        rows << toggle(S("romm/during_games"), S("Download during games"), true, S("Off waits until the game ends."));
        rows << toggle(S("romm/menu"), S("Show in the Start menu"), true, S("Off leaves the store here only."));

    } else if (f.page == u"about") {
        rows << info(S("YukiLaunch"), S(YUKI_VERSION), S("A game launcher for TekNix handhelds."));
        rows << info(S("Library"), S("%1 games, %2 systems").arg(lib->visibleCount()).arg(lib->realSystems().size()), shortPath(lib->romDirectory()));
        rows << info(S("Controller"), Input::instance()->gamepad() ? S("Connected") : S("None"));
        rows << info(S("Settings file"), {}, shortPath(Config::userFile()));
        rows << simple(SettingRow::Page, S("confirm-reset"), S("Reset all settings"), S("Back to this device's defaults. Asks first."));
    }
    return rows;
}

// --- state ---

const SettingRow *Settings::current() const
{
    return m_index >= 0 && m_index < m_model->rows().size() ? &m_model->rows()[m_index] : nullptr;
}

QString Settings::title() const
{
    if (m_stack.isEmpty())
        return {};
    const Frame &f = m_stack.last();
    if (f.page == u"choose")
        return f.row.label;
    if (f.page == u"folder")
        return shortPath(f.dir);
    if (f.page == u"quick")
        return S("Quick settings");
    if (f.page == u"confirm-reset")
        return S("Reset all settings?");
    if (f.page == u"two-screens")
        return S("Games that use both screens");
    if (f.page == u"game") {
        const int id = Library::instance()->idOfPath(m_gamePath);
        return id < 0 ? S("Game options") : Library::instance()->game(id).name;
    }
    for (const TopPage &p : topPages())
        if (p.id == f.page)
            return p.label;
    return S("Settings");
}

QString Settings::label() const
{
    const SettingRow *r = current();
    return r ? r->label : QString();
}

QString Settings::description() const
{
    const SettingRow *r = current();
    return r ? r->desc : QString();
}

QString Settings::acceptHint() const
{
    const SettingRow *r = current();
    if (!r || r->kind == SettingRow::Info)
        return {};
    switch (r->kind) {
    case SettingRow::Toggle: return r->on ? S("Turn off") : S("Turn on");
    case SettingRow::Choice:
    case SettingRow::Folder: return S("Change");
    case SettingRow::Page: return S("Open");
    default: return S("Select");
    }
}

bool Settings::resettable() const
{
    const SettingRow *r = current();
    return r && r->changed;
}

void Settings::refresh()
{
    if (m_stack.isEmpty())
        return;
    m_model->setRows(page(m_stack.last()));
    m_index = std::clamp(m_index, 0, std::max(0, int(m_model->rows().size()) - 1));
    emit indexChanged(); // also when it is the same: a model reset loses the view's current item
    emit changed();
}

void Settings::setIndex(int i)
{
    i = std::clamp(i, 0, std::max(0, int(m_model->rows().size()) - 1));
    if (i == m_index)
        return;
    m_index = i;
    emit indexChanged();
    emit changed();
}

void Settings::push(const Frame &f)
{
    if (!m_stack.isEmpty())
        m_stack.last().index = m_index;
    m_stack << f;
    m_index = f.index;
    refresh();
}

void Settings::open(const QString &page, bool direct)
{
    const bool was = isOpen();
    m_stack = {Frame{}};
    m_index = 0;
    for (int i = 0; i < topPages().size(); ++i) {
        if (topPages()[i].id == page) {
            m_stack.last().index = i;
            if (direct)
                m_stack.clear();
            m_stack << Frame{page, {}, {}, 0};
            break;
        }
    }
    refresh();
    if (!was)
        emit openChanged();
}

void Settings::openGame(const QString &path)
{
    const bool was = isOpen();
    m_gamePath = path;
    m_stack = {Frame{S("game"), {}, {}, 0}};
    m_index = 0;
    refresh();
    if (!was)
        emit openChanged();
}

void Settings::openQuick()
{
    const bool was = isOpen();
    m_stack = {Frame{S("quick"), {}, {}, 0}};
    m_index = 0;
    refresh();
    if (!was)
        emit openChanged();
}

QUrl Settings::preview() const
{
    const SettingRow *r = current();
    if (!r || m_stack.isEmpty())
        return {};
    if (m_stack.last().page == u"choose" && m_stack.last().row.id == u"general/theme") {
        const QString f = Config::wallpaperOf(r->id, 4 / 3.0, false);
        return f.isEmpty() ? QUrl() : QUrl::fromLocalFile(f);
    }
    if (r->kind == SettingRow::Option && r->id.startsWith(u"file:"))
        return QUrl::fromLocalFile(r->desc);
    if (r->files && QFileInfo(esde::expandHome(Config::instance()->value(r->id))).isFile())
        return QUrl::fromLocalFile(esde::expandHome(Config::instance()->value(r->id)));
    return {};
}

void Settings::choose(int index, int choice)
{
    if (!isOpen() || index < 0 || index >= m_model->rows().size())
        return;
    const SettingRow r = m_model->rows()[index];
    setIndex(index);
    if (r.kind == SettingRow::Toggle)
        set(r.id, choice > 0 ? S("true") : S("false"));
    else if (choice >= 0 && choice < r.choices.size())
        set(r.id, r.choices[choice].first);
}

void Settings::close()
{
    if (!isOpen())
        return;
    m_stack.clear();
    emit openChanged();
}

void Settings::back()
{
    if (m_stack.size() <= 1)
        return close();
    m_stack.removeLast();
    m_index = m_stack.last().index;
    refresh();
}

// --- input ---

void Settings::set(const QString &key, const QString &value)
{
    if (key.startsWith(u"game/")) {
        Library *lib = Library::instance();
        const int id = lib->idOfPath(m_gamePath);
        if (key == u"game/emulator")
            lib->setEmulator(id, value);
        else if (key == u"game/disc")
            lib->setDisc(id, value.toInt());
        else if (key == u"game/favorite")
            lib->setFavorite(id, value == u"true");
        else if (key == u"game/hidden")
            lib->setHidden(id, value == u"true");
        return refresh();
    }
    if (key == u"device/brightness") {
        Device::setBrightness(value.toInt());
        return refresh();
    }
    if (key == u"general/theme" && !Config::wallpaperOf(value, 1, false).isEmpty()) // a preset comes with its own
        for (const QString &w : {S("general/wallpaper_top"), S("general/wallpaper_bottom")})
            if (Config::instance()->isUserSet(w))
                Config::instance()->resetUserValue(w);
    if (!Config::instance()->setUserValue(key, value))
        Nav::instance()->showToast(S("Couldn't save to %1").arg(shortPath(Config::userFile())));
    refresh();
}

void Settings::reset(const QString &key)
{
    if (key == u"game/emulator")
        return set(key, {});
    if (key == u"game/disc")
        return set(key, S("0"));
    if (key == u"game/hidden") {
        const int id = Library::instance()->idOfPath(m_gamePath);
        return set(key, id >= 0 && Library::instance()->game(id).esdeHidden ? S("true") : S("false"));
    }
    if (!Config::instance()->resetUserValue(key))
        Nav::instance()->showToast(S("Couldn't save to %1").arg(shortPath(Config::userFile())));
    refresh();
}

void Settings::step(int dir)
{
    const SettingRow *r = current();
    if (!r)
        return;
    if (r->kind == SettingRow::Toggle)
        return set(r->id, r->on ? S("false") : S("true"));
    if (r->kind != SettingRow::Choice || r->choices.isEmpty())
        return;
    if (r->listOnly)
        return activate(m_index);
    const QString v = stored(r->id, r->fallback);
    const int n = int(r->choices.size());
    int i = -1;
    for (int c = 0; c < n; ++c)
        if (r->choices[c].first == v)
            i = c;
    if (i < 0 && r->ordered) { // a number typed into the file: start from the nearest
        const double want = v.toDouble();
        double best = 1e9;
        for (int c = 0; c < n; ++c)
            if (const double d = std::abs(r->choices[c].first.toDouble() - want); d < best) {
                best = d;
                i = c;
            }
    }
    const int next = r->ordered ? std::clamp(i + dir, 0, n - 1) : i < 0 ? 0 : (i + dir + n) % n;
    if (next != i)
        set(r->id, r->choices[next].first);
}

void Settings::activate(int index)
{
    if (!isOpen() || index < 0 || index >= m_model->rows().size())
        return;
    setIndex(index);
    const SettingRow r = m_model->rows()[index]; // a copy: the rows change below
    const Frame f = m_stack.last();

    if (f.page == u"choose") {
        back();
        return set(f.row.id, r.id);
    }
    if (f.page == u"folder") {
        if (r.kind == SettingRow::Page) { // the browser moves; back still returns to the setting
            m_stack.last().dir = QDir::cleanPath(r.desc);
            const QString from = r.id == u".." ? QFileInfo(f.dir).fileName() : QString();
            m_index = 0;
            refresh();
            for (int i = 0; i < m_model->rows().size(); ++i) // going up: on the folder it came from
                if (!from.isEmpty() && m_model->rows()[i].kind == SettingRow::Page && m_model->rows()[i].id == from)
                    setIndex(i);
            return;
        }
        back();
        return set(f.row.id, r.id == u"use" ? f.dir : r.id.startsWith(u"file:") ? r.desc : QString());
    }
    if (f.page == u"confirm-reset") {
        back();
        if (r.id == u"reset") {
            const bool ok = Config::instance()->resetAll();
            refresh();
            Nav::instance()->showToast(ok ? S("Settings reset") : S("Couldn't save to %1").arg(shortPath(Config::userFile())));
        }
        return;
    }

    switch (r.kind) {
    case SettingRow::Page:
        push(Frame{r.id, {}, {}, 0});
        break;
    case SettingRow::Toggle:
        step(1);
        break;
    case SettingRow::Choice: {
        const QString v = stored(r.id, r.fallback);
        int at = 0;
        for (int i = 0; i < r.choices.size(); ++i)
            if (r.choices[i].first == v)
                at = i;
        push(Frame{S("choose"), r, {}, at});
        break;
    }
    case SettingRow::Folder: {
        QString dir = Config::instance()->value(r.id);
        if (dir.isEmpty()) {
            const Library *lib = Library::instance();
            dir = r.id == u"library/rom_dir" ? lib->romDirectory() : r.id == u"library/media_dir" ? lib->mediaDirectory()
                : r.id == u"esde/home" ? lib->esdeHome()
                : r.id.startsWith(u"media/") ? Media::folder(r.id.mid(6).chopped(4)) : QDir::homePath();
        }
        dir = esde::expandHome(dir);
        if (r.files)
            dir = QFileInfo(dir).isFile() ? QFileInfo(dir).absolutePath() : Media::folder(S("photo"));
        push(Frame{S("folder"), r, QFileInfo(dir).isDir() ? QDir::cleanPath(dir) : QDir::homePath(), 0});
        break;
    }
    case SettingRow::Action:
        if (r.id == u"reload") {
            Nav::instance()->showToast(S("Reloading games…"));
            Library::instance()->reload();
        } else if (r.id == u"romm-open") {
            close();
            Store::instance()->open();
        } else if (r.id == u"romm-leave") {
            Romm::instance()->unpair();
        }
        break;
    default:
        break;
    }
}

void Settings::action(const QString &a)
{
    const int n = int(m_model->rows().size());
    if (a == u"up")
        setIndex(m_index > 0 ? m_index - 1 : n - 1);
    else if (a == u"down")
        setIndex(m_index < n - 1 ? m_index + 1 : 0);
    else if (a == u"pageUp")
        setIndex(m_index - std::max(1, m_pageSize));
    else if (a == u"pageDown")
        setIndex(m_index + std::max(1, m_pageSize));
    else if (a == u"left" || a == u"right")
        step(a == u"left" ? -1 : 1);
    else if (a == u"accept")
        activate(m_index);
    else if (a == u"back")
        back();
    else if (a == u"menu")
        close();
    else if (a == u"favorite") {
        if (const SettingRow *r = current(); r && r->changed)
            reset(QString(r->id));
    } else if ((a == u"prevSystem" || a == u"nextSystem") && m_stack.size() <= 2) { // the next page, without going back
        for (int i = 0; i < topPages().size(); ++i) {
            if (topPages()[i].id == m_stack.last().page) {
                const int count = int(topPages().size());
                open(topPages()[(i + (a == u"nextSystem" ? 1 : count - 1)) % count].id, m_stack.size() == 1);
                break;
            }
        }
    }
}
