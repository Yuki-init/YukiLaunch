#include "store.h"
#include "config.h"
#include "launcher.h"
#include "library.h"
#include "nav.h"
#include "romm.h"
#include "search.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QLocale>
#include <QNetworkReply>
#include <QQmlEngine>
#include <algorithm>

#ifdef YUKI_HAVE_QR
#include <qrencode.h>
#endif

#define S(x) QStringLiteral(x)

static constexpr int kPage = 60; // games asked for at once

// --- StoreModel ---

static QString sizeText(qint64 bytes)
{
    return bytes <= 0 ? QString() : QLocale::c().formattedDataSize(bytes, bytes < (1 << 20) ? 0 : 1, QLocale::DataSizeTraditionalFormat);
}

static QString imageUrl(const QString &path)
{
    if (!path.startsWith(u'/') || path.startsWith(u"//"))
        return {};
    QUrl u = Romm::instance()->url({});
    const qsizetype q = path.indexOf(u'?');
    u.setPath(u.path() + (q < 0 ? path : path.left(q)));
    if (q >= 0) // when it was changed last, so that an old copy is not used
        u.setQuery(QString::fromLatin1(QUrl::toPercentEncoding(path.mid(q + 1), "=&")));
    return u.toString(QUrl::FullyEncoded);
}

QVariant StoreModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_roms.size())
        return {};
    const Rom &r = m_roms[index.row()];
    if (r.id == 0)
        return role == ProgressRole ? QVariant(0.0) : QVariant(QString());
    switch (role) {
    case NameRole: return r.name;
    case SubRole: {
        QStringList parts{r.regions, sizeText(r.size)};
        if (const System *s = Library::instance()->knownSystem(r.system); s && property("mixed").toBool())
            parts << s->def.fullName;
        parts.removeAll(QString());
        return parts.join(S("  ·  "));
    }
    case CoverRole: return imageUrl(r.thumb.isEmpty() ? r.cover : r.thumb);
    case StatusRole: return Store::status(r);
    case ProgressRole: return Store::progress(r);
    }
    return {};
}

QHash<int, QByteArray> StoreModel::roleNames() const
{
    return {{NameRole, "name"}, {SubRole, "sub"}, {CoverRole, "cover"}, {StatusRole, "status"}, {ProgressRole, "progress"}};
}

void StoreModel::setCount(int n)
{
    beginResetModel();
    m_roms = QList<Rom>(n);
    endResetModel();
}

void StoreModel::setRoms(const QList<Rom> &roms)
{
    beginResetModel();
    m_roms = roms;
    endResetModel();
}

void StoreModel::put(int row, const Rom &rom)
{
    if (row < 0 || row >= m_roms.size())
        return;
    m_roms[row] = rom;
    emit dataChanged(index(row), index(row));
}

void StoreModel::touch(int romId)
{
    if (romId == 0) {
        if (!m_roms.isEmpty())
            emit dataChanged(index(0), index(int(m_roms.size()) - 1), {StatusRole, ProgressRole});
        return;
    }
    for (int i = 0; i < m_roms.size(); ++i)
        if (m_roms[i].id == romId)
            emit dataChanged(index(i), index(i), {StatusRole, ProgressRole});
}

// --- Store ---

Store *Store::instance()
{
    static Store *s = new Store;
    return s;
}

Store *Store::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
    return instance();
}

Store::Store() : m_model(new StoreModel(this))
{
    connect(this, &Store::changed, this, &Store::hintsChanged);
    connect(this, &Store::gameChanged, this, &Store::hintsChanged);
    connect(this, &Store::indexChanged, this, &Store::gameChanged);
    Romm *romm = Romm::instance();
    connect(romm, &Romm::pairingChanged, this, [this, romm] {
        if (!m_open || romm->userCode().isEmpty())
            return;
        m_busy = false;
        go(S("pair"));
    });
    connect(romm, &Romm::pairedChanged, this, [this, romm] {
        drop();
        m_platforms.clear();
        if (!m_open)
            return;
        if (romm->paired()) {
            m_homeIndex = 0;
            go(S("home"));
            loadPlaces();
        } else { // revoked, or disconnected in the settings
            m_text = romm->serverText();
            go(S("address"));
            Nav::instance()->showToast(S("This device is no longer connected to RomM"));
        }
    });
    connect(romm, &Romm::failed, this, [this](const QString &error) {
        if (!m_open)
            return;
        m_busy = false;
        go(S("address"));
        setError(error);
    });
    Downloads *d = Downloads::instance();
    connect(d, &Downloads::changed, this, [this] {
        if (!m_open)
            return;
        if (m_page == u"games" && m_place.kind == u"downloads")
            showDownloaded();
        else
            m_model->touch();
        if (m_page == u"home")
            rebuildPlaces();
        emit gameChanged();
    });
    connect(d, &Downloads::progressed, this, [this](int id) {
        if (!m_open)
            return;
        m_model->touch(id);
        if (const Rom *r = m_model->at(m_index); r && r->id == id)
            emit gameChanged();
    });
    // New games go into the library when nobody is playing
    connect(d, &Downloads::installed, this, [this](const QString &, const QString &name) {
        Nav::instance()->showToast(S("%1 is ready to play").arg(name));
        m_rescan = true;
        rescan();
    });
    connect(d, &Downloads::failed, this, [](const QString &name, const QString &) {
        Nav::instance()->showToast(S("%1 couldn't be downloaded").arg(name));
    });
    connect(Launcher::instance(), &Launcher::stateChanged, this, &Store::rescan);
    connect(Library::instance(), &Library::changed, this, [this] {
        if (!m_open)
            return;
        m_model->touch();
        emit gameChanged();
    });
}

void Store::rescan()
{
    if (!m_rescan || Launcher::instance()->busy())
        return;
    m_rescan = false;
    Library::instance()->reload();
}

void Store::open()
{
    if (m_open)
        return;
    m_open = true;
    m_question.clear();
    m_error.clear();
    m_busy = false;
    m_homeIndex = 0;
    if (Romm::instance()->paired()) {
        go(S("home"));
        loadPlaces();
    } else {
        m_text = Romm::instance()->serverText();
        go(S("address"));
    }
    emit openChanged();
}

void Store::close()
{
    if (!m_open)
        return;
    drop();
    Romm::instance()->cancel();
    m_open = false;
    m_busy = false;
    m_model->setCount(0);
    emit openChanged();
}

void Store::drop()
{
    const auto replies = m_loading;
    m_loading.clear();
    for (const QPointer<QNetworkReply> &r : replies) {
        if (r) {
            r->setProperty("dropped", true);
            r->abort();
        }
    }
}

void Store::go(const QString &page)
{
    m_page = page;
    m_error.clear();
    m_question.clear();
    m_keyboard = false;
    m_key = page == u"address" ? int(keys().size()) - 1 : 0;
    if (page == u"address" && m_text.isEmpty())
        m_key = 0;
    if (page == u"home")
        m_index = m_homeIndex;
    emit changed();
    emit indexChanged();
}

void Store::setError(const QString &error)
{
    m_error = error;
    emit changed();
}

QString Store::title() const
{
    if (m_page == u"address")
        return S("Connect to RomM");
    if (m_page == u"pair")
        return S("Approve this device");
    if (m_page == u"search")
        return S("Find a game to download");
    if (m_page == u"games")
        return m_search.isEmpty() ? m_place.label : S("\u201c%1\u201d").arg(m_search);
    return S("Game store");
}

QString Store::note() const
{
    if (m_page == u"address")
        return S("The address of your own RomM server, as in the browser. For example 192.168.1.20:8080");
    if (m_page == u"pair" && Romm::instance()->server().scheme() == u"http")
        return S("This connection is not encrypted (http). Fine at home, not over the internet.");
    if (m_page == u"home" && !m_offline.isEmpty())
        return m_offline;
    if (m_page == u"home" && m_hidden > 0)
        return m_hidden == 1 ? S("1 more platform on the server has no system on this device.")
                             : S("%1 more platforms on the server have no system on this device.").arg(m_hidden);
    return {};
}

// --- typing ---

// Six across: letters and digits, then a row of wide or special keys.
QStringList Store::keys() const
{
    if (m_page != u"address" && m_page != u"search")
        return {};
    QStringList k = Search::instance()->keys().mid(0, 36);
    if (m_page == u"address")
        return k << S(".") << S(":") << S("/") << S("-") << S("delete") << S("done");
    return k << S("space") << S("delete") << S("done");
}

void Store::setText(const QString &t)
{
    if (t == m_text || t.size() > 200)
        return;
    m_text = t;
    m_error.clear();
    emit changed();
}

void Store::keyboard(const QString &text)
{
    if (m_page == u"address" ? text == u" " : text == u" " && (m_text.isEmpty() || m_text.endsWith(u' ')))
        return;
    m_keyboard = true;
    setText(m_text + text);
}

void Store::erase()
{
    setText(m_text.chopped(m_text.isEmpty() ? 0 : 1));
}

void Store::press(int key)
{
    const QStringList k = keys();
    if (key < 0 || key >= k.size() || m_busy)
        return;
    m_key = key;
    emit indexChanged();
    if (k[key] == u"delete")
        erase();
    else if (k[key] == u"done")
        enter();
    else if (k[key] != u"space")
        setText(m_text + k[key]);
    else if (!m_text.isEmpty() && !m_text.endsWith(u' '))
        setText(m_text + u' ');
}

void Store::enter()
{
    const QString t = m_text.trimmed();
    if (t.isEmpty())
        return;
    if (m_page == u"address") {
        m_busy = true;
        setError({});
        Romm::instance()->connectTo(t);
        return;
    }
    Place p;
    p.kind = S("search");
    for (const Place &x : std::as_const(m_platforms))
        p.platforms << x.platforms;
    openGames(p, t, false);
}

// --- pairing ---

QString Store::code() const
{
    return Romm::instance()->userCode();
}

QString Store::approveAt() const
{
    const QString s = Romm::instance()->approveUrl().toString(QUrl::RemoveQuery);
    return s.startsWith(u"https://") ? s.mid(8) : s;
}

QUrl Store::qr() const
{
#ifdef YUKI_HAVE_QR
    const QByteArray text = Romm::instance()->approveUrl().toEncoded();
    if (text.isEmpty())
        return {};
    QRcode *q = QRcode_encodeString(text.constData(), 0, QR_ECLEVEL_L, QR_MODE_8, 1);
    if (!q)
        return {};
    const int n = q->width, edge = 3;
    QString d;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            if (q->data[y * n + x] & 1)
                d += S("M%1 %2h1v1h-1z").arg(x + edge).arg(y + edge);
    QRcode_free(q);
    const QString svg = S("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 %1 %1'><path fill='#fff' d='M0 0h%1v%1H0z'/>"
                          "<path fill='#000' shape-rendering='crispEdges' d='%2'/></svg>").arg(n + 2 * edge).arg(d);
    return QUrl(S("data:image/svg+xml;base64,") + QString::fromLatin1(svg.toUtf8().toBase64()));
#else
    return {};
#endif
}

// --- platforms ---

QString Store::systemFor(const QString &slug, const QString &folder, const QStringList &systems)
{
    // RomM's names that are not ES-DE's; the first one there is counts
    static const QHash<QString, QStringList> others = {
        {S("genesis"), {S("megadrive"), S("genesis")}}, {S("sms"), {S("mastersystem")}}, {S("segacd"), {S("megacd"), S("segacd")}},
        {S("sega32"), {S("sega32x")}}, {S("dc"), {S("dreamcast")}}, {S("sg1000"), {S("sg-1000")}},
        {S("sfam"), {S("sfc"), S("snes")}}, {S("famicom"), {S("famicom"), S("nes")}}, {S("ngc"), {S("gc")}},
        {S("3ds"), {S("n3ds")}}, {S("new-nintendo-3ds"), {S("n3ds")}}, {S("64dd"), {S("n64dd")}},
        {S("nintendo-dsi"), {S("nds")}}, {S("g-and-w"), {S("gameandwatch")}}, {S("pokemon-mini"), {S("pokemini")}},
        {S("sufami-turbo"), {S("sufami")}}, {S("tg16"), {S("pcengine"), S("tg16")}}, {S("turbografx-cd"), {S("pcenginecd"), S("tg-cd")}},
        {S("pc-fx"), {S("pcfx")}}, {S("neo-geo-pocket"), {S("ngp")}}, {S("neo-geo-pocket-color"), {S("ngpc")}},
        {S("neo-geo-cd"), {S("neogeocd"), S("neogeocdjp")}}, {S("neogeoaes"), {S("neogeo")}}, {S("neogeomvs"), {S("neogeo")}},
        {S("wonderswan"), {S("wonderswan")}}, {S("wonderswan-color"), {S("wonderswancolor")}}, {S("lynx"), {S("atarilynx")}},
        {S("jaguar"), {S("atarijaguar")}}, {S("atari-jaguar-cd"), {S("atarijaguarcd")}}, {S("atari-st"), {S("atarist")}},
        {S("atari8bit"), {S("atari800")}}, {S("atari-xegs"), {S("atarixe")}}, {S("acpc"), {S("amstradcpc")}},
        {S("amstrad-gx4000"), {S("gx4000")}}, {S("zxs"), {S("zxspectrum")}}, {S("vic-20"), {S("vic20")}}, {S("c-plus-4"), {S("plus4")}},
        {S("amiga-cd32"), {S("amigacd32")}}, {S("commodore-cdtv"), {S("cdtv")}}, {S("sharp-x68000"), {S("x68000")}},
        {S("pc-8800-series"), {S("pc88")}}, {S("pc-9800-series"), {S("pc98")}}, {S("fm-towns"), {S("fmtowns")}}, {S("fm-7"), {S("fm7")}},
        {S("msx"), {S("msx"), S("msx1")}}, {S("msx2plus"), {S("msx2")}}, {S("msx-turbo"), {S("msxturbor")}},
        {S("colecovision"), {S("colecovision"), S("coleco")}}, {S("odyssey-2"), {S("odyssey2"), S("videopac")}},
        {S("videopac-g7400"), {S("videopac")}}, {S("fairchild-channel-f"), {S("channelf")}}, {S("arcadia-2001"), {S("arcadia")}},
        {S("astrocade"), {S("astrocde")}}, {S("philips-cd-i"), {S("cdimono1")}}, {S("mega-duck-slash-cougar-boy"), {S("megaduck")}},
        {S("game-dot-com"), {S("gamecom")}}, {S("epoch-super-cassette-vision"), {S("scv")}}, {S("appleii"), {S("apple2")}},
        {S("apple-iigs"), {S("apple2gs")}}, {S("mac"), {S("macintosh")}}, {S("bbcmicro"), {S("bbcmicro")}}, {S("acorn-electron"), {S("electron")}},
        {S("acorn-archimedes"), {S("archimedes")}}, {S("trs-80-color-computer"), {S("coco")}}, {S("dragon-32-slash-64"), {S("dragon32")}},
        {S("sam-coupe"), {S("samcoupe")}}, {S("ti-99"), {S("ti99")}}, {S("thomson-mo5"), {S("to8"), S("moto")}}, {S("oric"), {S("oric")}},
        {S("tic-80"), {S("tic80")}}, {S("wasm-4"), {S("wasm4")}}, {S("rpg-maker"), {S("easyrpg")}},
        {S("mame"), {S("mame"), S("arcade")}}, {S("arcade"), {S("arcade"), S("mame"), S("fbneo")}}, {S("fbneo"), {S("fbneo"), S("arcade")}},
        {S("model2"), {S("model2")}}, {S("super-acan"), {S("supracan")}}, {S("win"), {S("windows")}}, {S("win3x"), {S("windows3x")}},
        {S("win9x"), {S("windows9x")}}, {S("j2me"), {S("j2me")}}, {S("palm-os"), {S("palm")}}, {S("tomy-tutor"), {S("tutor")}},
    };
    if (const QString f = folder.toLower(); systems.contains(f))
        return f;
    if (others.contains(slug))
        for (const QString &n : others.value(slug))
            if (systems.contains(n))
                return n;
    return systems.contains(slug) ? slug : QString();
}

void Store::loadPlaces()
{
    m_busy = m_platforms.isEmpty();
    m_error.clear();
    m_offline.clear();
    rebuildPlaces();
    QNetworkReply *r = Romm::instance()->get(S("/api/platforms"), {}, this, [this](const QJsonDocument &doc, const QString &error, int status) {
        m_loading.remove(-1);
        m_busy = false;
        if (status == 401)
            return; // pairedChanged has it
        if (!error.isEmpty()) {
            m_offline = error;
            rebuildPlaces();
            if (m_page == u"home" && m_all.isEmpty())
                setError(error);
            return;
        }
        QStringList systems;
        for (const System &s : Library::instance()->knownSystems())
            systems << s.def.name;
        m_platforms.clear();
        m_systemOf.clear();
        m_hidden = 0;
        for (const QJsonValue &v : doc.array()) {
            const QJsonObject o = v.toObject();
            const int games = o.value(S("rom_count")).toInt(), id = o.value(S("id")).toInt();
            if (games == 0)
                continue;
            const QString name = systemFor(o.value(S("slug")).toString(), o.value(S("fs_slug")).toString(), systems);
            if (name.isEmpty()) {
                ++m_hidden;
                continue;
            }
            m_systemOf.insert(id, name);
            Place p;
            p.kind = S("platform");
            p.system = name;
            p.platforms = {id};
            p.count = games;
            p.icon = Config::systemIcon(name);
            p.label = o.value(S("display_name")).toString();
            if (p.label.isEmpty())
                p.label = o.value(S("name")).toString();
            m_platforms << p;
        }
        std::sort(m_platforms.begin(), m_platforms.end(), [](const Place &a, const Place &b) { return a.label.compare(b.label, Qt::CaseInsensitive) < 0; });
        rebuildPlaces();
    });
    m_loading.insert(-1, r);
}

void Store::rebuildPlaces()
{
    const Place was = m_all.value(m_homeIndex);
    m_all.clear();
    Place everything;
    everything.count = 0;
    for (const Place &p : std::as_const(m_platforms)) {
        everything.platforms << p.platforms;
        everything.count += p.count;
    }
    if (!m_platforms.isEmpty()) {
        Place p = everything;
        p.kind = S("search"), p.label = S("Find a game"), p.icon = S("search"), p.count = -1;
        m_all << p;
        p.kind = S("latest"), p.label = S("Newest on the server"), p.icon = S("clock");
        m_all << p;
        p = everything;
        p.kind = S("all"), p.label = S("All games"), p.icon = S("collection");
        m_all << p;
    }
    const Downloads *d = Downloads::instance();
    const int n = m_busy ? 0 : int(d->items().size() + d->records().size());
    if (n > 0 && !m_offline.isEmpty() && m_platforms.isEmpty()) {
        Place p; // what is here can be played and deleted without the server
        p.kind = S("retry"), p.label = S("Try to reach RomM again"), p.icon = S("reset");
        m_all << p;
    }
    if (n > 0) {
        Place p;
        p.kind = S("downloads"), p.label = S("Downloads"), p.icon = S("save"), p.count = n;
        m_all << p;
    }
    m_all << m_platforms;
    m_places.clear();
    for (const Place &p : std::as_const(m_all))
        m_places << QVariantMap{{S("name"), p.label}, {S("icon"), p.icon}, {S("count"), p.count}};
    m_homeIndex = std::clamp(m_homeIndex, 0, std::max(0, int(m_all.size()) - 1));
    for (int i = 0; i < m_all.size(); ++i) // the downloads come and go above the platforms
        if (m_all[i].kind == was.kind && (was.kind != u"platform" || m_all[i].platforms == was.platforms))
            m_homeIndex = i;
    if (m_page == u"home") {
        m_index = m_homeIndex;
        emit indexChanged();
    }
    emit changed();
}

void Store::openPlace(int row)
{
    if (row < 0 || row >= m_all.size())
        return;
    m_homeIndex = row;
    const Place p = m_all[row];
    if (p.kind == u"retry") {
        m_homeIndex = 0;
        return loadPlaces();
    }
    if (p.kind == u"search") {
        m_text.clear();
        return go(S("search"));
    }
    openGames(p, {}, p.kind == u"latest");
}

// --- games ---

void Store::openGames(const Place &p, const QString &search, bool latest)
{
    drop();
    m_place = p;
    m_search = search;
    m_latest = latest;
    m_letters.clear();
    m_model->setProperty("mixed", p.kind != u"platform");
    m_model->setCount(0);
    m_index = 0;
    go(S("games"));
    if (p.kind == u"downloads")
        return showDownloaded();
    m_busy = true;
    emit changed();
    loadPage(0);
}

void Store::loadPage(int first)
{
    if (m_loading.contains(first))
        return;
    QUrlQuery q;
    for (int id : std::as_const(m_place.platforms))
        q.addQueryItem(S("platform_ids"), QString::number(id));
    q.addQueryItem(S("limit"), QString::number(kPage));
    q.addQueryItem(S("offset"), QString::number(first));
    if (!m_search.isEmpty())
        q.addQueryItem(S("search_term"), QString::fromLatin1(QUrl::toPercentEncoding(m_search)));
    // a search goes by how well it matches, unless an order is given
    if (m_search.isEmpty()) {
        q.addQueryItem(S("order_by"), m_latest ? S("created_at") : S("name"));
        q.addQueryItem(S("order_dir"), m_latest ? S("desc") : S("asc"));
    }
    q.addQueryItem(S("with_char_index"), first == 0 ? S("true") : S("false"));
    q.addQueryItem(S("with_rom_id_index"), S("false"));
    q.addQueryItem(S("with_filter_values"), S("false")); // RomM 5.0
    q.addQueryItem(S("with_provider_metadata"), S("false"));
    QNetworkReply *r = Romm::instance()->get(S("/api/roms"), q, this, [this, first](const QJsonDocument &doc, const QString &error, int status) {
        m_loading.remove(first);
        if (status == 401)
            return;
        m_busy = false;
        const QJsonObject o = doc.object();
        if (!error.isEmpty()) {
            if (count() == 0)
                return setError(error);
            Nav::instance()->showToast(error);
            return emit changed();
        }
        const QJsonArray items = o.value(S("items")).toArray();
        if (first == 0) {
            m_model->setCount(std::max(o.value(S("total")).toInt(), int(items.size())));
            const QJsonObject letters = o.value(S("char_index")).toObject();
            for (const QJsonValue &v : letters)
                m_letters << v.toInt();
            std::sort(m_letters.begin(), m_letters.end());
        }
        for (int i = 0; i < items.size(); ++i) {
            const QJsonObject g = items[i].toObject();
            m_model->put(first + i, Rom::fromApi(g, m_systemOf.value(g.value(S("platform_id")).toInt())));
        }
        if (count() == 0)
            m_error = m_search.isEmpty() ? S("No games here.") : S("No game has that in its name.");
        emit changed();
        emit indexChanged();
        loadAround(m_index); // the selection may have moved on
    });
    m_loading.insert(first, r);
}

void Store::loadAround(int row)
{
    if (m_place.kind == u"downloads" || count() == 0)
        return;
    const int reach = std::max(8, m_pageSize * 2);
    for (int r : {row, row - reach, row + reach}) {
        r = std::clamp(r, 0, count() - 1);
        const int first = r / kPage * kPage;
        if (!m_model->at(r) && !m_loading.contains(first) && m_loading.size() < 4)
            loadPage(first);
    }
}

void Store::showDownloaded()
{
    const Downloads *d = Downloads::instance();
    QList<Rom> roms;
    for (const Downloads::Item &i : d->items())
        roms << i.rom;
    QList<Downloads::Record> done = d->records().values();
    std::sort(done.begin(), done.end(), [](const auto &a, const auto &b) { return a.when > b.when; });
    for (const Downloads::Record &r : std::as_const(done))
        roms << r.rom;
    bool same = roms.size() == count();
    for (int i = 0; same && i < roms.size(); ++i)
        same = m_model->at(i) && m_model->at(i)->id == roms[i].id;
    if (same) {
        m_model->touch();
    } else {
        m_model->setRoms(roms);
        m_index = std::clamp(m_index, 0, std::max(0, count() - 1));
    }
    m_error = roms.isEmpty() ? S("Nothing downloaded yet.") : QString();
    emit changed();
    emit indexChanged();
}

QString Store::path(const Rom &rom)
{
    for (const Downloads::Record &r : Downloads::instance()->records()) // downloaded to where the folder was then
        if (r.rom.id == rom.id && QFileInfo::exists(r.path))
            return r.path;
    const System *s = Library::instance()->knownSystem(rom.system);
    return s && !rom.fsName.isEmpty() && !rom.fsName.contains(u'/') && !rom.fsName.startsWith(u'.') ? s->dir + u'/' + rom.fsName : QString();
}

QString Store::unavailable(const Rom &rom)
{
    const System *s = Library::instance()->knownSystem(rom.system);
    if (!s)
        return S("This device has no system for it.");
    if (rom.missing)
        return S("The server doesn't have the file.");
    if (path(rom).isEmpty())
        return S("RomM gives this game a file name that can't be used.");
    const auto known = [&](const QString &name) {
        return std::any_of(s->def.extensions.begin(), s->def.extensions.end(), [&](const QString &e) { return name.endsWith(e); });
    };
    if (!rom.folder && !known(rom.fsName))
        return S("%1 can't start .%2 files.").arg(s->def.fullName, QFileInfo(rom.fsName).suffix());
    return {};
}

QString Store::status(const Rom &rom)
{
    if (const Downloads::Item *i = Downloads::instance()->item(rom.id))
        return i->state == Downloads::Failed ? S("failed") : i->state == Downloads::Active ? S("downloading") : S("queued");
    if (const QString p = path(rom); !p.isEmpty() && QFileInfo::exists(p))
        return S("library");
    return unavailable(rom).isEmpty() ? S("none") : S("unavailable");
}

double Store::progress(const Rom &rom)
{
    const Downloads::Item *i = Downloads::instance()->item(rom.id);
    return i && i->total > 0 ? std::min(1.0, double(i->done) / double(i->total)) : 0;
}

QVariantMap Store::game() const
{
    const Rom *r = m_page == u"games" ? m_model->at(m_index) : nullptr;
    if (!r)
        return {};
    const QString st = status(*r);
    const System *s = Library::instance()->knownSystem(r->system);
    const Downloads::Item *i = Downloads::instance()->item(r->id);
    QString text;
    if (st == u"library")
        text = S("On this device");
    else if (st == u"unavailable")
        text = unavailable(*r);
    else if (st == u"failed" && i)
        text = i->error;
    else if (st == u"queued")
        text = S("Waiting");
    else if (st == u"downloading" && i)
        text = S("%1 of %2").arg(i->done > 0 ? sizeText(i->done) : S("0"), sizeText(i->total));
    else if (s && std::none_of(s->def.commands.begin(), s->def.commands.end(), [&](const esde::Command &c) { return Library::instance()->commandAvailable(*s, c); }))
        text = S("No emulator for this system is installed.");
    return {{S("id"), r->id}, {S("name"), r->name}, {S("desc"), r->desc}, {S("developer"), r->developer}, {S("genre"), r->genre},
            {S("players"), r->players}, {S("year"), r->year}, {S("rating"), r->rating}, {S("regions"), r->regions},
            {S("size"), sizeText(i && i->total > 0 ? i->total : r->size)}, {S("systemName"), s ? s->def.fullName : QString()},
            {S("file"), r->fsName}, {S("cover"), imageUrl(r->cover)}, {S("status"), st}, {S("statusText"), text}, {S("progress"), progress(*r)}};
}

void Store::act()
{
    const Rom *r = m_model->at(m_index);
    if (!r)
        return;
    const QString st = status(*r);
    if (st == u"none") {
        const System *s = Library::instance()->knownSystem(r->system);
        Downloads::instance()->add(*r, s->dir);
    } else if (st == u"failed") {
        Downloads::instance()->retry(r->id);
    } else if (st == u"library") {
        const int id = Library::instance()->idUnder(path(*r));
        if (id < 0)
            return Nav::instance()->showToast(Library::instance()->loading() ? S("One moment, reading the games") : S("YukiLaunch can't start this file"));
        close();
        Nav::instance()->showGame(id); // back from the game, its own list is where the user is
        Launcher::instance()->launch(id);
    }
}

void Store::other()
{
    const Rom *r = m_model->at(m_index);
    if (!r)
        return;
    const QString st = status(*r);
    if (st == u"queued" || st == u"downloading" || st == u"failed") {
        Downloads::instance()->cancel(r->id);
    } else if (st == u"library" && Downloads::instance()->records().contains(path(*r))) {
        m_question = S("Delete %1 from this device? Saves stay, and it can be downloaded again.").arg(r->name);
        emit changed();
    }
}

QVariantList Store::hints() const
{
    QVariantList out;
    const auto add = [&](const QString &key, const QString &text) { out << QVariantMap{{S("key"), key}, {S("text"), text}}; };
    if (!m_question.isEmpty()) {
        add(S("accept"), S("Delete"));
        add(S("back"), S("Keep"));
        return out;
    }
    if (m_page == u"address" || m_page == u"search") {
        if (!m_busy)
            add(S("accept"), S("Type"));
        if (!m_busy && !m_text.isEmpty())
            add(S("pageDown"), m_page == u"address" ? S("Connect") : S("Search"));
    } else if (m_page == u"home" && m_error.isEmpty()) {
        add(S("accept"), S("Open"));
    } else if (!m_error.isEmpty() && m_place.kind != u"downloads") {
        add(S("accept"), S("Try again"));
    } else if (const Rom *r = m_model->at(m_index); r && m_page == u"games") {
        const QString st = status(*r);
        if (st == u"none")
            add(S("accept"), S("Download"));
        else if (st == u"library")
            add(S("accept"), S("Play"));
        else if (st == u"failed")
            add(S("accept"), S("Try again"));
        if (st == u"queued" || st == u"downloading" || st == u"failed")
            add(S("favorite"), S("Cancel"));
        else if (st == u"library" && Downloads::instance()->records().contains(path(*r)))
            add(S("favorite"), S("Delete"));
    }
    add(S("back"), S("Back"));
    return out;
}

void Store::setIndex(int i)
{
    const int n = m_page == u"home" ? int(m_all.size()) : count();
    i = std::clamp(i, 0, std::max(0, n - 1));
    if (i == m_index)
        return;
    m_index = i;
    if (m_page == u"home")
        m_homeIndex = i;
    else
        loadAround(i);
    emit indexChanged();
}

void Store::select(int row)
{
    if (m_question.isEmpty())
        setIndex(row);
}

void Store::activate(int row)
{
    if (!m_question.isEmpty())
        return;
    setIndex(row);
    action(S("accept"));
}

void Store::jumpLetter(int dir)
{
    if (m_letters.size() < 2)
        return setIndex(m_index + dir * std::max(1, m_pageSize));
    int to = dir > 0 ? count() - 1 : 0;
    for (int at : std::as_const(m_letters)) {
        if (dir > 0 && at > m_index) {
            to = at;
            break;
        }
        if (dir < 0 && at < m_index)
            to = at;
    }
    setIndex(to);
}

void Store::action(const QString &a)
{
    if (a == u"menu")
        return close();
    if (!m_question.isEmpty()) {
        if (a != u"accept" && a != u"back")
            return;
        m_question.clear();
        const Rom *r = m_model->at(m_index);
        if (a == u"accept" && r) {
            if (Downloads::instance()->remove(path(*r)))
                Library::instance()->reload();
            else
                Nav::instance()->showToast(S("Couldn't delete it"));
        }
        emit changed();
        emit gameChanged();
        return;
    }

    if (m_page == u"address" || m_page == u"search") {
        if (a == u"back") {
            if (m_busy) {
                Romm::instance()->cancel();
                m_busy = false;
                return emit changed();
            }
            return m_page == u"address" ? close() : go(S("home"));
        }
        if (m_busy)
            return;
        if (a == u"pageDown" || a == u"nextSystem" || (a == u"accept" && m_keyboard))
            return enter();
        m_keyboard = false;
        if (a == u"accept")
            return press(m_key);
        if (a == u"favorite")
            return erase();
        if (const int to = Search::step(m_key, int(keys().size()), a); to >= 0) {
            m_key = to;
            emit indexChanged();
        }
        return;
    }
    if (m_page == u"pair") {
        if (a == u"back") {
            Romm::instance()->cancel();
            m_text = Romm::instance()->serverText();
            go(S("address"));
        }
        return;
    }

    if (a == u"back" || a == u"systems") {
        if (m_page == u"home")
            return close();
        drop();
        m_busy = false;
        m_model->setCount(0);
        const bool search = !m_search.isEmpty() && a == u"back";
        m_search.clear();
        if (!search)
            rebuildPlaces();
        go(search ? S("search") : S("home"));
        return;
    }
    if (!m_error.isEmpty()) {
        if (a == u"accept" && m_page == u"home")
            loadPlaces();
        else if (a == u"accept" && m_place.kind != u"downloads")
            openGames(Place(m_place), QString(m_search), m_latest);
        return;
    }
    const int n = m_page == u"home" ? int(m_all.size()) : count();
    if (n == 0)
        return;
    if (a == u"up" || a == u"down")
        setIndex((m_index + (a == u"up" ? n - 1 : 1)) % n);
    else if (a == u"pageUp" || a == u"pageDown")
        setIndex(m_index + (a == u"pageUp" ? -1 : 1) * std::max(1, m_pageSize));
    else if (m_page == u"home") {
        if (a == u"accept")
            openPlace(m_index);
    } else if (a == u"left" || a == u"right")
        jumpLetter(a == u"left" ? -1 : 1);
    else if ((a == u"prevSystem" || a == u"nextSystem") && m_place.kind == u"platform") {
        const int c = int(m_platforms.size()), top = int(m_all.size()) - c;
        const int now = std::clamp(m_homeIndex - top, 0, c - 1);
        openPlace(top + (now + (a == u"nextSystem" ? 1 : c - 1)) % c);
    } else if (a == u"accept")
        act();
    else if (a == u"favorite")
        other();
}
