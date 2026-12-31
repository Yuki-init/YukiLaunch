#include "search.h"
#include "launcher.h"
#include "library.h"
#include "nav.h"

#include <QQmlEngine>
#include <QUrl>
#include <algorithm>

Search *Search::instance()
{
    static Search *s = new Search;
    return s;
}

Search *Search::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
    return instance();
}

Search::Search()
{
    // ids are only good for one scan
    connect(Library::instance(), &Library::changed, this, [this] {
        if (m_open)
            update();
    });
}

// Six across: the letters, the digits, then three wide keys (two columns each).
QStringList Search::keys() const
{
    QStringList k;
    for (char c = 'a'; c <= 'z'; ++c)
        k << QString(QLatin1Char(c));
    for (char c = '0'; c <= '9'; ++c)
        k << QString(QLatin1Char(c));
    k << QStringLiteral("space") << QStringLiteral("delete") << QStringLiteral("clear");
    return k;
}

// Lower case, without accents, and punctuation as spaces: "Pokémon: Émeraude" is found by "pokemon emeraude".
static QString plain(const QString &s)
{
    QString out;
    for (const QChar c : s.normalized(QString::NormalizationForm_KD)) {
        if (c.isLetterOrNumber())
            out += c.toLower();
        else if (!c.isMark() && c != u'\'' && c != u'\u2019' && !out.endsWith(u' '))
            out += u' ';
    }
    return out.trimmed();
}

QList<int> Search::find(const QString &query)
{
    const QString q = plain(query);
    if (q.isEmpty())
        return {};
    const QStringList words = q.split(u' ', Qt::SkipEmptyParts);
    const Library *lib = Library::instance();
    struct Hit { int rank; qsizetype order; int id; };
    QList<Hit> hits;
    // in the order the systems list them, which is by name
    for (const System &s : lib->realSystems()) {
        for (int id : s.games) {
            const QString n = u' ' + plain(lib->game(id).name);
            int rank = n == u' ' + q ? 0 : n.startsWith(u' ' + q) ? 1 : 2;
            for (const QString &w : words) {
                if (!n.contains(w)) {
                    rank = -1;
                    break;
                }
                if (rank == 2 && !n.contains(u' ' + w))
                    rank = 3; // only inside a word
            }
            if (rank >= 0)
                hits << Hit{rank, hits.size(), id};
        }
    }
    std::sort(hits.begin(), hits.end(), [lib](const Hit &a, const Hit &b) {
        if (a.rank != b.rank)
            return a.rank < b.rank;
        const int c = lib->game(a.id).name.compare(lib->game(b.id).name, Qt::CaseInsensitive);
        return c != 0 ? c < 0 : a.order < b.order;
    });
    QList<int> ids;
    for (const Hit &h : std::as_const(hits))
        ids << h.id;
    return ids;
}

void Search::open()
{
    if (m_open)
        return;
    m_open = true;
    m_query.clear();
    m_key = 0;
    m_onResults = m_keyboard = false;
    update();
    emit openChanged();
}

void Search::close()
{
    if (!m_open)
        return;
    m_open = false;
    m_ids.clear();
    m_results.clear();
    emit openChanged();
}

void Search::update()
{
    const Library *lib = Library::instance();
    m_ids = find(m_query);
    m_total = int(m_ids.size());
    if (m_ids.size() > kMost)
        m_ids.resize(kMost);
    m_results.clear();
    for (int id : std::as_const(m_ids)) {
        const Game &g = lib->game(id);
        const System *s = lib->realSystem(g.system);
        QString cover;
        for (const char *t : {"covers", "miximages", "screenshots", "titlescreens"}) {
            if (cover = g.media.value(QLatin1String(t)); !cover.isEmpty())
                break;
        }
        m_results << QVariantMap{{QStringLiteral("name"), g.name},
                                 {QStringLiteral("systemName"), s ? s->def.fullName : g.system},
                                 {QStringLiteral("favorite"), g.favorite},
                                 {QStringLiteral("cover"), cover.isEmpty() ? QString() : QUrl::fromLocalFile(cover).toString()}};
    }
    m_index = std::clamp(m_index, 0, std::max(0, int(m_ids.size()) - 1));
    if (m_ids.isEmpty())
        m_onResults = false;
    emit resultsChanged();
    emit cursorChanged();
}

void Search::setQuery(const QString &q)
{
    if (q == m_query || q.size() > 40)
        return;
    m_query = q;
    m_index = 0;
    update();
}

void Search::typed(const QString &text)
{
    if (text == u" " && (m_query.isEmpty() || m_query.endsWith(u' ')))
        return;
    setQuery(m_query + text);
}

void Search::keyboard(const QString &text)
{
    m_keyboard = true;
    typed(text);
}

void Search::erase()
{
    setQuery(m_query.chopped(m_query.isEmpty() ? 0 : 1));
}

void Search::press(int key)
{
    const QStringList k = keys();
    if (key < 0 || key >= k.size())
        return;
    m_key = key;
    m_onResults = false;
    emit cursorChanged();
    if (k[key] == u"space")
        typed(QStringLiteral(" "));
    else if (k[key] == u"delete")
        erase();
    else if (k[key] == u"clear")
        setQuery({});
    else
        typed(k[key]);
}

void Search::activate(int row)
{
    if (row < 0 || row >= m_ids.size())
        return;
    const int id = m_ids[row];
    close();
    Nav::instance()->showGame(id); // back from the game, its own list is where the user is
    Launcher::instance()->launch(id);
}

int Search::step(int key, int count, const QString &a)
{
    constexpr int plain = 36, last = plain / kColumns;
    const int span = kColumns / std::max(1, count - plain); // of the last row's keys
    const int row = key >= plain ? last : key / kColumns;
    const int col = key >= plain ? (key - plain) * span : key % kColumns;
    const auto at = [&](int r, int c) { return r == last ? plain + c / span : r * kColumns + c; };
    if (a == u"up")
        return at((row + last) % (last + 1), col);
    if (a == u"down")
        return at((row + 1) % (last + 1), col);
    if (a == u"left")
        return at(row, std::max(0, col - 1));
    if (a == u"right" && col + (row == last ? span : 1) < kColumns)
        return at(row, col + (row == last ? span : 1));
    return -1;
}

void Search::action(const QString &a)
{
    if (a == u"menu")
        return close();
    if (m_onResults) {
        const int n = int(m_ids.size());
        if (a == u"left" || a == u"back")
            m_onResults = false;
        else if (a == u"up")
            m_index = (m_index + n - 1) % n;
        else if (a == u"down")
            m_index = (m_index + 1) % n;
        else if (a == u"pageUp")
            m_index = std::max(0, m_index - std::max(1, m_pageSize));
        else if (a == u"pageDown")
            m_index = std::min(n - 1, m_index + std::max(1, m_pageSize));
        else if (a == u"accept")
            return activate(m_index);
        else if (a == u"favorite") { // where it is, without starting it
            const int id = m_ids[m_index];
            close();
            return Nav::instance()->showGame(id);
        }
        emit cursorChanged();
        return;
    }
    if (a == u"back")
        return close();
    if (a == u"accept" && m_keyboard) {
        m_onResults = !m_ids.isEmpty();
        emit cursorChanged();
        return;
    }
    m_keyboard = false; // on the on-screen keys now
    if (a == u"accept")
        return press(m_key);
    if (a == u"favorite")
        return erase();
    if (const int to = step(m_key, int(keys().size()), a); to >= 0)
        m_key = to;
    else if ((a == u"right" || a == u"pageDown" || a == u"nextSystem") && !m_ids.isEmpty())
        m_onResults = true;
    emit cursorChanged();
}
