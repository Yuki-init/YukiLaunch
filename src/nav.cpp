#include "nav.h"
#include "config.h"
#include "launcher.h"
#include "library.h"
#include "media.h"
#include "panel.h"
#include "player.h"
#include "power.h"
#include "search.h"
#include "settings.h"
#include "store.h"

#include <QDateTime>
#include <QFileInfo>
#include <QQmlEngine>
#include <QRandomGenerator>
#include <QUrl>

static QString mediaUrl(const Game &g, std::initializer_list<const char *> types)
{
    for (const char *t : types) {
        const QString f = g.media.value(QLatin1String(t));
        if (!f.isEmpty())
            return QUrl::fromLocalFile(f).toString();
    }
    return {};
}

static QString letterOf(const QString &name)
{
    for (const QChar c : name) {
        if (c.isLetter())
            return c.toUpper();
        if (c.isDigit())
            return QStringLiteral("#");
    }
    return QStringLiteral("#");
}

// --- SystemModel ---

static QVariantMap rowMap(const QAbstractListModel *m, int row)
{
    QVariantMap out;
    if (row < 0 || row >= m->rowCount())
        return out;
    const QModelIndex i = m->index(row);
    for (auto [role, name] : m->roleNames().asKeyValueRange())
        out.insert(QString::fromLatin1(name), m->data(i, role));
    return out;
}

SystemModel::SystemModel(QObject *parent) : QAbstractListModel(parent)
{
    connect(this, &QAbstractItemModel::modelReset, this, [this] { ++m_revision; emit revisionChanged(); });
    connect(this, &QAbstractItemModel::dataChanged, this, [this] { ++m_revision; emit revisionChanged(); });
}

QVariantMap SystemModel::get(int row) const
{
    return rowMap(this, row);
}

int SystemModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : Library::instance()->systemCount();
}

QVariant SystemModel::data(const QModelIndex &index, int role) const
{
    const Library *lib = Library::instance();
    if (!index.isValid() || index.row() >= lib->systemCount())
        return {};
    const System &s = lib->system(index.row());
    switch (role) {
    case NameRole: return s.def.name;
    case FullNameRole: return s.def.fullName;
    case PlatformRole: return s.def.platform;
    case CountRole: return int(s.games.size());
    case LogoRole: return Config::instance()->systemLogo(s.def.name).toString();
    case IconRole:
        return s.kind == System::Favorites ? QStringLiteral("star")
             : s.kind == System::Recent || s.kind == System::MostPlayed ? QStringLiteral("clock")
             : s.kind == System::Custom    ? QStringLiteral("collection")
                                           : Config::systemIcon(s.def.name);
    case FavoritesRole:
        return int(std::count_if(s.games.begin(), s.games.end(), [lib](int id) { return lib->game(id).favorite; }));
    case MakerRole: return s.maker;
    case KindRole:
        return s.kind == System::Favorites ? QStringLiteral("favorites")
             : s.kind == System::Recent    ? QStringLiteral("recent")
             : s.kind != System::Real      ? QStringLiteral("collection")
                                           : QStringLiteral("system");
    }
    return {};
}

QHash<int, QByteArray> SystemModel::roleNames() const
{
    return {{NameRole, "name"}, {FullNameRole, "fullName"}, {PlatformRole, "platform"},
            {CountRole, "count"}, {LogoRole, "logo"}, {KindRole, "kind"},
            {FavoritesRole, "favorites"}, {IconRole, "icon"}, {MakerRole, "maker"}};
}

// --- GameModel ---

GameModel::GameModel(QObject *parent) : QAbstractListModel(parent)
{
    connect(this, &QAbstractItemModel::modelReset, this, [this] { ++m_revision; emit revisionChanged(); });
    connect(this, &QAbstractItemModel::dataChanged, this, [this] { ++m_revision; emit revisionChanged(); });
}

QVariantMap GameModel::get(int row) const
{
    return rowMap(this, row);
}

int GameModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_ids.size());
}

QVariant GameModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_ids.size())
        return {};
    const Library *lib = Library::instance();
    const Game &g = lib->game(m_ids[index.row()]);
    switch (role) {
    case IdRole: return m_ids[index.row()];
    case NameRole: return g.name;
    case FavoriteRole: return g.favorite;
    case SystemNameRole: {
        const System *s = lib->realSystem(g.system);
        return s ? s->def.fullName : g.system;
    }
    case CoverRole: return mediaUrl(g, {"covers", "miximages", "screenshots", "titlescreens"});
    case LetterRole: return letterOf(g.name);
    }
    return {};
}

QHash<int, QByteArray> GameModel::roleNames() const
{
    return {{IdRole, "gameId"}, {NameRole, "name"}, {FavoriteRole, "favorite"},
            {SystemNameRole, "systemName"}, {CoverRole, "cover"}, {LetterRole, "letter"}};
}

void GameModel::setIds(const QList<int> &ids)
{
    beginResetModel();
    m_ids = ids;
    endResetModel();
}

// --- Nav ---

Nav *Nav::instance()
{
    static Nav *n = new Nav;
    return n;
}

Nav *Nav::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
    return instance();
}

Nav::Nav() : m_systems(new SystemModel(this)), m_games(new GameModel(this))
{
    connect(Library::instance(), &Library::changed, this, &Nav::sync);
    connect(this, &Nav::systemIndexChanged, this, &Nav::sectionChanged);
    connect(this, &Nav::gameChanged, this, [this] {
        const int id = currentGameId();
        m_gamePath = id >= 0 && id < Library::instance()->gameCount() ? Library::instance()->game(id).path : QString();
    });
    connect(Media::instance(), &Media::kindsChanged, this, [this] {
        m_onMedia = -1; // the sections moved
        emit sectionsChanged();
        emit sectionChanged();
        if (m_menuOpen)
            openMenu();
    });
    m_toastTimer.setSingleShot(true);
    connect(&m_toastTimer, &QTimer::timeout, this, [this] {
        m_toast.clear();
        emit toastChanged();
    });
}

int Nav::currentGameId() const
{
    return m_gameIndex >= 0 && m_gameIndex < m_games->ids().size() ? m_games->ids()[m_gameIndex] : -1;
}

// The library changed (a scan, a favourite, a game played): keep the same system and game, by name and id.
void Nav::sync()
{
    const Library *lib = Library::instance();
    const QString sysName = m_systemName; // the list is the new one already: the index says nothing about the old one
    const int gameId = m_gamePath.isEmpty() ? -1 : lib->idOfPath(m_gamePath); // a scan gives new ids
    m_systems->reset();
    int si = sysName.isEmpty() ? -1 : lib->indexOfSystem(sysName);
    if (si < 0)
        si = std::clamp(sysName.isEmpty() ? lib->groupedFirst() : m_systemIndex, 0, std::max(0, lib->systemCount() - 1)); // start on games, not on tools
    m_systemIndex = si;
    m_systemName = si < lib->systemCount() ? lib->system(si).def.name : QString();
    m_games->setIds(lib->systemCount() ? lib->system(si).games : QList<int>{});
    const qsizetype gi = m_games->ids().indexOf(gameId);
    m_gameIndex = gi >= 0 ? int(gi) : std::clamp(m_gameIndex, 0, std::max(0, gameCount() - 1));
    if (lib->systemCount() == 0 && m_view != u"systems") {
        m_view = QStringLiteral("systems");
        emit viewChanged();
    }
    if (m_cross && lib->systemCount() > 0 && m_view != u"games") {
        m_view = QStringLiteral("games");
        emit viewChanged();
    }
    emit systemIndexChanged();
    emit gameIndexChanged();
    emit gameChanged();
    if (m_menuOpen)
        openMenu(); // its items depend on the game (favourite or not)
}

QVariantMap Nav::system() const
{
    const Library *lib = Library::instance();
    if (m_systemIndex < 0 || m_systemIndex >= lib->systemCount())
        return {};
    const QModelIndex i = m_systems->index(m_systemIndex);
    QVariantMap m;
    for (auto [role, name] : m_systems->roleNames().asKeyValueRange())
        m.insert(QString::fromLatin1(name), m_systems->data(i, role));
    m.insert(QStringLiteral("index"), m_systemIndex);
    return m;
}

QVariantMap Nav::game() const
{
    const int id = currentGameId();
    if (id < 0)
        return {};
    const Library *lib = Library::instance();
    const Game &g = lib->game(id);
    const System *s = lib->realSystem(g.system);
    QVariantMap media;
    for (auto it = g.media.begin(); it != g.media.end(); ++it)
        media.insert(it.key(), QUrl::fromLocalFile(it.value()).toString());
    QString last;
    if (g.lastPlayed > 0)
        last = QDateTime::fromMSecsSinceEpoch(g.lastPlayed).toString(QStringLiteral("d MMM yyyy"));
    return {
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), g.name},
        {QStringLiteral("desc"), g.desc},
        {QStringLiteral("developer"), g.developer},
        {QStringLiteral("publisher"), g.publisher},
        {QStringLiteral("genre"), g.genre},
        {QStringLiteral("players"), g.players},
        {QStringLiteral("discs"), int(g.discs.size())},
        {QStringLiteral("year"), g.year},
        {QStringLiteral("rating"), g.rating},
        {QStringLiteral("favorite"), g.favorite},
        {QStringLiteral("playCount"), g.playCount},
        {QStringLiteral("playTime"), Library::duration(g.seconds)},
        {QStringLiteral("lastPlayed"), last},
        {QStringLiteral("altEmulator"), g.altEmulator},
        {QStringLiteral("system"), g.system},
        {QStringLiteral("systemName"), s ? s->def.fullName : g.system},
        {QStringLiteral("file"), QFileInfo(g.path).fileName()},
        {QStringLiteral("media"), media},
        {QStringLiteral("hero"), mediaUrl(g, {"miximages", "screenshots", "covers", "titlescreens"})},
        {QStringLiteral("cover"), mediaUrl(g, {"covers", "3dboxes", "miximages", "screenshots"})},
        {QStringLiteral("shot"), mediaUrl(g, {"screenshots", "titlescreens", "fanart"})},
        {QStringLiteral("marquee"), mediaUrl(g, {"marquees"})},
    };
}

void Nav::setDual(bool d)
{
    if (d == m_dual)
        return;
    m_dual = d;
    emit dualChanged();
}

// The first system of the next group (tools, lists, a manufacturer); back goes to the start of this one first.
void Nav::jumpGroup(int dir)
{
    const Library *lib = Library::instance();
    const int n = lib->systemCount();
    if (n == 0)
        return;
    const auto start = [&](int i) {
        while (i > 0 && lib->system(i - 1).group == lib->system(i).group)
            --i;
        return i;
    };
    int i = m_systemIndex;
    if (dir < 0) {
        i = start(i) < i ? start(i) : start((i + n - 1) % n);
    } else {
        const int group = lib->system(i).group;
        while (i < n && lib->system(i).group == group)
            ++i;
    }
    setSystem(i, true);
}

void Nav::setSystem(int index, bool keepView)
{
    const Library *lib = Library::instance();
    const int n = lib->systemCount();
    if (n == 0)
        return;
    index = ((index % n) + n) % n;
    if (const int id = currentGameId(); id >= 0 && m_systemIndex < n)
        m_lastGame.insert(lib->system(m_systemIndex).def.name, lib->game(id).path);
    m_systemIndex = index;
    m_systemName = Library::instance()->system(index).def.name;
    const System &s = lib->system(index);
    m_games->setIds(s.games);
    const qsizetype gi = m_games->ids().indexOf(lib->idOfPath(m_lastGame.value(s.def.name)));
    m_gameIndex = gi >= 0 ? int(gi) : 0;
    emit systemIndexChanged();
    emit gameIndexChanged();
    emit gameChanged();
    if (!keepView && m_view != u"systems") {
        m_view = QStringLiteral("systems");
        emit viewChanged();
    }
}

void Nav::setGame(int index)
{
    const int n = gameCount();
    if (n == 0)
        return;
    index = std::clamp(index, 0, n - 1);
    if (index == m_gameIndex)
        return;
    m_gameIndex = index;
    emit gameIndexChanged();
    emit gameChanged();
}

void Nav::moveGame(int delta, bool wrap)
{
    const int n = gameCount();
    if (n == 0)
        return;
    int i = m_gameIndex + delta;
    if (wrap && std::abs(delta) == 1)
        i = ((i % n) + n) % n;
    setGame(std::clamp(i, 0, n - 1));
}

void Nav::jumpLetter(int dir)
{
    const int n = gameCount();
    if (n == 0)
        return;
    const auto L = [&](int i) { return m_games->data(m_games->index(i), GameModel::LetterRole).toString(); };
    const QString cur = L(m_gameIndex);
    int i = m_gameIndex;
    if (dir > 0) {
        while (i < n - 1 && L(i) == cur)
            ++i;
    } else {
        // to the start of this letter's group, or if already there, to the start of the previous one
        while (i > 0 && L(i - 1) == cur)
            --i;
        if (i == m_gameIndex && i > 0) {
            const QString prev = L(--i);
            while (i > 0 && L(i - 1) == prev)
                --i;
        }
    }
    setGame(i);
}

void Nav::selectSystem(int index)
{
    setToolbarIndex(-1);
    if (index != m_systemIndex)
        setSystem(index, true);
}

void Nav::openSystem(int index)
{
    if (Library::instance()->systemCount() == 0)
        return;
    selectSystem(index);
    if (m_view != u"games") {
        m_view = QStringLiteral("games");
        emit viewChanged();
    }
}

void Nav::selectGame(int index)
{
    setToolbarIndex(-1);
    setGame(index);
}

void Nav::launchGame(int index)
{
    setGame(index);
    const int id = currentGameId();
    if (id >= 0)
        Launcher::instance()->launch(id);
}

void Nav::action(const QString &a)
{
    if (a.startsWith(u"panel:")) // --actions; else its buttons are touched
        return GamePanel::instance()->press(a.mid(6));
    if (Player::instance()->video())
        return Player::instance()->videoAction(a);
    if (Launcher::instance()->busy())
        return;

    if (Settings::instance()->isOpen())
        return Settings::instance()->action(a);
    if (!m_menuOpen && (Media::instance()->isOpen() || !Media::instance()->photo().isEmpty()))
        return Media::instance()->action(a);
    if (Search::instance()->isOpen())
        return Search::instance()->action(a);
    if (Store::instance()->isOpen())
        return Store::instance()->action(a);
    if (m_menuOpen) {
        const int n = int(m_menuItems.size());
        if (a == u"up" || a == u"left")
            m_menuIndex = (m_menuIndex + n - 1) % n;
        else if (a == u"down" || a == u"right")
            m_menuIndex = (m_menuIndex + 1) % n;
        else if (a == u"accept")
            return activateMenu(m_menuIndex);
        else if (a == u"back" && m_powerMenu)
            return showPowerMenu(false);
        else if (a == u"back" || a == u"menu")
            return closeMenu();
        emit menuChanged();
        return;
    }
    if (a == u"menu")
        return openMenu();

    if (m_cross)
        return crossAction(a);
    if (m_tileRows > 0 && tileAction(a))
        return;
    if (m_pageRows > 0 && (m_toolbarIndex >= 0 ? rowAction(a) : pageAction(a)))
        return;
    if (!m_toolbar.isEmpty() && !m_tileRows && (m_view == u"systems" || m_gameHorizontal) && rowAction(a))
        return;
    if (m_view == u"systems") {
        const int c = std::max(1, m_systemColumns);
        if (a == u"left" || a == u"prevSystem" || (c == 1 && a == u"up"))
            setSystem(m_systemIndex - 1, true);
        else if (a == u"right" || a == u"nextSystem" || (c == 1 && a == u"down"))
            setSystem(m_systemIndex + 1, true);
        else if (a == u"up")
            setSystem(std::max(0, m_systemIndex - c), true);
        else if (a == u"down")
            setSystem(std::min(Library::instance()->systemCount() - 1, m_systemIndex + c), true);
        else if (a == u"pageUp" || a == u"pageDown")
            jumpGroup(a == u"pageUp" ? -1 : 1);
        else if (a == u"accept")
            openSystem(m_systemIndex);
        return;
    }

    // games
    const int c = std::max(1, m_gameColumns);
    if (m_gameHorizontal && (a == u"left" || a == u"right" || a == u"up" || a == u"down")) {
        if (a == u"left")
            moveGame(-1, true);
        else if (a == u"right")
            moveGame(1, true);
        else
            jumpLetter(a == u"up" ? -1 : 1);
        return;
    }
    if (a == u"up")
        moveGame(-c, c == 1);
    else if (a == u"down")
        moveGame(c, c == 1);
    else if (a == u"left")
        c > 1 ? moveGame(-1, false) : jumpLetter(-1);
    else if (a == u"right")
        c > 1 ? moveGame(1, false) : jumpLetter(1);
    else if (a == u"pageUp")
        moveGame(-std::max(1, m_pageSize), false);
    else if (a == u"pageDown")
        moveGame(std::max(1, m_pageSize), false);
    else if (a == u"prevSystem")
        setSystem(m_systemIndex - 1, true);
    else if (a == u"nextSystem")
        setSystem(m_systemIndex + 1, true);
    else if (a == u"accept")
        launchGame(m_gameIndex);
    else if (a == u"back" || a == u"systems") {
        m_view = QStringLiteral("systems");
        emit viewChanged();
    } else if (a == u"favorite") {
        toggleFavorite();
    }
}

void Nav::resetLayout()
{
    setCross(false);
    m_tileRows = m_pageRows = 0;
    m_toolbar.clear();
    m_toolbarBelow = false;
    setToolbarIndex(-1);
    emit layoutChanged();
}

void Nav::setToolbarIndex(int i)
{
    if (i == m_toolbarIndex)
        return;
    m_toolbarIndex = i;
    emit toolbarIndexChanged();
}

// Directions among tiles in columns, and in the shortcuts above them. False: not one of those.
bool Nav::tileAction(const QString &a)
{
    if (m_toolbarIndex >= 0) {
        const int n = int(m_toolbar.size());
        if (a == u"left" || a == u"right")
            setToolbarIndex(std::clamp(m_toolbarIndex + (a == u"left" ? -1 : 1), 0, std::max(0, n - 1)));
        else if (a == u"down" || a == u"back")
            setToolbarIndex(-1);
        else if (a == u"accept")
            run(m_toolbar.value(m_toolbarIndex));
        else if (a != u"up" && a != u"favorite") {
            setToolbarIndex(-1);
            return false;
        }
        return true;
    }
    const bool games = m_view == u"games";
    const int n = games ? gameCount() : Library::instance()->systemCount();
    const int i = games ? m_gameIndex : m_systemIndex, r = m_tileRows;
    int to = i;
    if (a == u"up") {
        if (i % r == 0 && !m_toolbar.isEmpty())
            setToolbarIndex(0);
        else if (i % r > 0)
            to = i - 1;
    } else if (a == u"down") {
        if (i % r < r - 1 && i + 1 < n)
            to = i + 1;
    } else if (a == u"left") {
        if (i >= r)
            to = i - r;
    } else if (a == u"right") {
        if (i + r < n)
            to = i + r;
        else if (i / r < (n - 1) / r) // the last column is shorter
            to = n - 1;
    } else {
        return false;
    }
    if (to != i)
        games ? setGame(to) : setSystem(to, true);
    return true;
}

// One row of systems or games with the shortcuts under or over it, and the shortcuts under pages of tiles.
// False: not one of its directions.
bool Nav::rowAction(const QString &a)
{
    const int n = int(m_toolbar.size());
    const QLatin1String to(m_toolbarBelow ? "down" : "up"), from(m_toolbarBelow ? "up" : "down");
    if (m_toolbarIndex < 0) {
        if (a == to && n > 0)
            setToolbarIndex(0);
        else if (m_view == u"games" && (a == u"pageUp" || a == u"pageDown")) // up and down are taken
            jumpLetter(a == u"pageUp" ? -1 : 1);
        else
            return a == u"down" || a == u"up";
        return true;
    }
    if (n == 0) {
        setToolbarIndex(-1);
        return false;
    }
    if (a == u"left" || a == u"right")
        setToolbarIndex((m_toolbarIndex + (a == u"left" ? n - 1 : 1)) % n);
    else if (a == from || a == u"back")
        setToolbarIndex(-1);
    else if (a == u"accept")
        run(m_toolbar.value(m_toolbarIndex));
    else if (a != to && a != u"favorite") {
        setToolbarIndex(-1);
        return false;
    }
    return true;
}

// Directions on pages of tiles. False: not one of those.
bool Nav::pageAction(const QString &a)
{
    const bool games = m_view == u"games";
    const int n = games ? gameCount() : Library::instance()->systemCount();
    const int c = std::max(1, games ? m_gameColumns : m_systemColumns), per = c * m_pageRows;
    const int i = games ? m_gameIndex : m_systemIndex, column = i % c, row = i % per / c;
    const int page = i / per, last = std::max(0, (n - 1) / per);
    int to = i;
    if (a == u"up") {
        to = row > 0 ? i - c : i;
    } else if (a == u"down") {
        // a row that is not full: to its last tile
        to = row < m_pageRows - 1 && i / c < (n - 1) / c ? i + c : i;
        if (to == i && m_toolbarBelow && !m_toolbar.isEmpty())
            setToolbarIndex(0);
    } else if (a == u"left") {
        to = column > 0 ? i - 1 : page > 0 ? i - per + c - 1 : i;
    } else if (a == u"right") {
        to = column < c - 1 && i + 1 < n ? i + 1 : page < last ? (page + 1) * per + row * c : i;
    } else if (a == u"pageUp") {
        to = page > 0 ? i - per : i;
    } else if (a == u"pageDown") {
        to = page < last ? i + per : i;
    } else {
        return false;
    }
    to = std::min(to, n - 1);
    if (to >= 0 && to != i)
        games ? setGame(to) : setSystem(to, true);
    return true;
}

void Nav::openList(const QString &which)
{
    const Library *lib = Library::instance();
    for (int i = 0; i < lib->systemCount(); ++i) {
        const System &s = lib->system(i);
        if ((which == u"favorites" && s.kind == System::Favorites) || (which == u"recent" && s.kind == System::Recent)
            || (which == u"tools" && s.kind == System::Real && s.def.name == u"tools")) {
            openSystem(i);
            return;
        }
    }
    showToast(which == u"favorites" ? QStringLiteral("No favorites yet")
            : which == u"recent"    ? QStringLiteral("Nothing played yet") : QStringLiteral("No tools installed"));
}

void Nav::setCross(bool c)
{
    if (c == m_cross)
        return;
    m_cross = c;
    m_onSettings = false;
    m_onMedia = -1;
    if (c)
        openSystem(m_systemIndex); // the games are always in view
    emit layoutChanged();
    emit sectionChanged();
}

QVariantList Nav::settingsPages() const
{
    return Settings::pageList();
}

int Nav::firstSystem() const
{
    return 1 + int(Media::instance()->kinds().size());
}

void Nav::selectSection(int section)
{
    const int n = firstSystem() + Library::instance()->systemCount();
    section = ((section % n) + n) % n;
    m_onSettings = section == 0;
    m_onMedia = section > 0 && section < firstSystem() ? section - 1 : -1;
    if (m_onMedia >= 0)
        Media::instance()->browse(Media::instance()->kindIds().at(m_onMedia));
    else if (section > 0)
        selectSystem(section - firstSystem());
    emit sectionChanged();
}

void Nav::activateSettingsRow(int row)
{
    const QVariantList pages = settingsPages();
    if (row < 0 || row >= pages.size())
        return;
    m_settingsRow = row;
    emit sectionChanged();
    Settings::instance()->open(pages[row].toMap().value(QStringLiteral("id")).toString(), true);
}

void Nav::crossAction(const QString &a)
{
    if (a == u"left")
        return selectSection(section() - 1);
    if (a == u"right")
        return selectSection(section() + 1);
    if (a == u"systems") // there and back
        return selectSection(m_onSettings ? firstSystem() + m_systemIndex : 0);
    if (m_onSettings) {
        const int n = int(settingsPages().size());
        if (a == u"up" || a == u"down") {
            m_settingsRow = (m_settingsRow + (a == u"up" ? n - 1 : 1)) % n;
            emit sectionChanged();
        } else if (a == u"accept") {
            activateSettingsRow(m_settingsRow);
        } else if (a == u"back") {
            selectSection(firstSystem() + m_systemIndex);
        }
        return;
    }
    if (m_onMedia >= 0) {
        if (a == u"back" && Media::instance()->atTop())
            return selectSection(firstSystem() + m_systemIndex);
        return Media::instance()->action(a);
    }
    if (a == u"up" || a == u"down")
        moveGame(a == u"up" ? -1 : 1, true);
    else if (a == u"pageUp" || a == u"pageDown")
        moveGame(a == u"pageUp" ? -std::max(1, m_pageSize) : std::max(1, m_pageSize), false);
    else if (a == u"prevSystem" || a == u"nextSystem")
        jumpLetter(a == u"prevSystem" ? -1 : 1);
    else if (a == u"accept")
        launchGame(m_gameIndex);
    else if (a == u"favorite")
        toggleFavorite();
}

void Nav::toggleFavorite()
{
    const int id = currentGameId();
    if (id < 0)
        return;
    const bool on = !Library::instance()->game(id).favorite;
    Library::instance()->setFavorite(id, on);
    showToast(on ? QStringLiteral("Added to favorites") : QStringLiteral("Removed from favorites"));
}

void Nav::openMenu()
{
    const QString keep = m_menuOpen && m_menuIndex < m_menuItems.size()
                           ? m_menuItems[m_menuIndex].toMap().value(QStringLiteral("id")).toString() : QString();
    m_menuItems.clear();
    const auto add = [this](const char *id, const QString &text) {
        m_menuItems << QVariantMap{{QStringLiteral("id"), QLatin1String(id)}, {QStringLiteral("text"), text}};
    };
    if (m_powerMenu) {
        if (power::canSleep())
            add("suspend", QStringLiteral("Sleep"));
        add("reboot", QStringLiteral("Restart the device"));
        add("poweroff", QStringLiteral("Turn off"));
        add("back", QStringLiteral("Back"));
    } else {
        addMainEntries(add);
    }
    m_menuIndex = 0;
    for (int i = 0; i < m_menuItems.size(); ++i)
        if (m_menuItems[i].toMap().value(QStringLiteral("id")) == keep)
            m_menuIndex = i;
    m_menuOpen = true;
    emit menuChanged();
}

void Nav::addMainEntries(const std::function<void(const char *, const QString &)> &add)
{
    const int id = currentGameId();
    if (m_view == u"games" && !m_onSettings && m_onMedia < 0 && id >= 0)
        add("favorite", Library::instance()->game(id).favorite ? QStringLiteral("Remove from favorites")
                                                               : QStringLiteral("Add to favorites"));
    if (m_view == u"games" && !m_onSettings && m_onMedia < 0 && id >= 0)
        add("options", QStringLiteral("Game options"));
    if (Player::instance()->music()) {
        add("pause", Player::instance()->paused() ? QStringLiteral("Play music") : QStringLiteral("Pause music"));
        add("next", QStringLiteral("Next track"));
        add("stop", QStringLiteral("Stop music"));
    }
    if (m_onMedia < 0)
        for (const QVariant &k : Media::instance()->kinds())
            m_menuItems << QVariantMap{{QStringLiteral("id"), QString(QStringLiteral("media:") + k.toMap().value(QStringLiteral("id")).toString())},
                                       {QStringLiteral("text"), k.toMap().value(QStringLiteral("label"))}};
    if (m_dual)
        add("swap", QStringLiteral("Swap screens"));
    if (Library::instance()->visibleCount() > 0) {
        add("search", QStringLiteral("Find a game"));
        add("surprise", QStringLiteral("Surprise me"));
    }
    if (Config::instance()->flag(QStringLiteral("romm/menu"), true))
        add("store", QStringLiteral("Game store"));
    add("settings", QStringLiteral("Settings"));
    add("reload", QStringLiteral("Reload games"));
    add("restart", QStringLiteral("Restart YukiLaunch"));
    add("power", QStringLiteral("Power"));
    add("close", QStringLiteral("Close"));
}

// The power entries take the place of the others, and back again: two steps, so that no single press turns it off.
void Nav::showPowerMenu(bool on)
{
    m_powerMenu = on;
    openMenu();
    if (!on)
        for (int i = 0; i < m_menuItems.size(); ++i)
            if (m_menuItems[i].toMap().value(QStringLiteral("id")) == QStringLiteral("power"))
                m_menuIndex = i;
    emit menuChanged();
}

void Nav::closeMenu()
{
    m_powerMenu = false;
    m_menuOpen = false;
    emit menuChanged();
}

void Nav::activateMenu(int index)
{
    if (index < 0 || index >= m_menuItems.size())
        return;
    const QString id = m_menuItems[index].toMap().value(QStringLiteral("id")).toString();
    if (id == u"power" || id == u"back")
        return showPowerMenu(id == u"power");
    closeMenu();
    run(id);
}

void Nav::run(const QString &id)
{
    if (id == u"suspend" || id == u"reboot" || id == u"poweroff") {
        if (id != u"suspend")
            showToast(id == u"reboot" ? QStringLiteral("Restarting…") : QStringLiteral("Turning off…"));
        return power::run(id);
    }
    if (id == u"favorite") {
        action(QStringLiteral("favorite"));
    } else if (id == u"options") {
        if (const int g = currentGameId(); g >= 0)
            Settings::instance()->openGame(Library::instance()->game(g).path);
    } else if (id == u"power") {
        showPowerMenu(true);
    } else if (id == u"settings") {
        Settings::instance()->open();
    } else if (id == u"quick") {
        Settings::instance()->openQuick();
    } else if (id.startsWith(u"list:")) {
        setToolbarIndex(-1);
        openList(id.section(u':', 1));
    } else if (id == u"bigger" || id == u"smaller") {
        const int now = Config::instance()->tileRows(), rows = qBound(1, now + (id == u"bigger" ? -1 : 1), 3);
        if (rows != now)
            Config::instance()->setUserValue(QStringLiteral("general/tile_rows"), QString::number(rows));
    } else if (id.startsWith(u"media:")) {
        const QString kind = id.section(u':', 1);
        if (m_cross)
            selectSection(1 + int(Media::instance()->kindIds().indexOf(kind)));
        else
            Media::instance()->openPage(kind);
    } else if (id == u"pause") {
        Player::instance()->togglePause();
    } else if (id == u"next") {
        Player::instance()->next();
    } else if (id == u"stop") {
        Player::instance()->stop();
    } else if (id == u"search") {
        Search::instance()->open();
    } else if (id == u"store") {
        Store::instance()->open();
    } else if (id == u"surprise") {
        surprise();
    } else if (id == u"swap") {
        emit swapScreensRequested();
    } else if (id == u"reload") {
        showToast(QStringLiteral("Reloading games…"));
        Library::instance()->reload();
    } else if (id == u"restart") {
        emit restartRequested();
    }
}

void Nav::showGame(int id)
{
    const Library *lib = Library::instance();
    if (id < 0 || id >= lib->gameCount())
        return;
    const int si = lib->indexOfSystem(lib->game(id).system);
    if (si < 0)
        return;
    if (m_cross)
        selectSection(firstSystem() + si); // also off the settings and media
    openSystem(si);
    setGame(int(m_games->ids().indexOf(id)));
}

void Nav::surprise()
{
    const Library *lib = Library::instance();
    QList<int> ids;
    if (m_view == u"games" && !m_onSettings && m_onMedia < 0) {
        ids = m_games->ids();
    } else {
        for (const System &s : lib->realSystems())
            if (Config::systemIcon(s.def.name) != u"tools") // scripts, not games
                ids << s.games;
    }
    ids.removeAll(currentGameId());
    if (ids.isEmpty())
        return;
    const int id = ids[QRandomGenerator::global()->bounded(int(ids.size()))];
    if (m_view == u"games" && !m_onSettings && m_onMedia < 0)
        setGame(int(m_games->ids().indexOf(id)));
    else
        showGame(id);
    showToast(QStringLiteral("How about this one?"));
}

void Nav::showToast(const QString &text)
{
    m_toast = text;
    emit toastChanged();
    m_toastTimer.start(2600);
}

void Nav::start(const QString &view, const QString &system, int game)
{
    const Library *lib = Library::instance();
    if (!system.isEmpty()) {
        const int i = lib->indexOfSystem(system);
        if (i >= 0)
            setSystem(i, true);
    }
    if (game >= 0)
        setGame(game);
    if (view.startsWith(u"media:"))
        m_cross ? selectSection(1 + int(Media::instance()->kindIds().indexOf(view.section(u':', 1)))) : Media::instance()->openPage(view.section(u':', 1));
    else if (view == u"games")
        openSystem(m_systemIndex);
    else if (view == u"search")
        Search::instance()->open();
    else if (view == u"store")
        Store::instance()->open();
    else if (view.startsWith(u"settings"))
        Settings::instance()->open(view.section(u':', 1));
}
