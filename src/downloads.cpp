#include "downloads.h"
#include "config.h"
#include "launcher.h"
#include "romm.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QNetworkReply>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTimeZone>
#include <QUrl>
#include <algorithm>
#include <memory>
#include <unistd.h>

#define S(x) QStringLiteral(x)

static constexpr int kTries = 6;
static constexpr qint64 kSpare = 64LL << 20; // left free on the card

static QString dataDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + S("/yukilaunch");
}

// A path the server names, as one inside a folder. Empty if it would lead out of it or be hidden.
static QString safePath(const QString &path)
{
    const QStringList parts = path.split(u'/', Qt::SkipEmptyParts);
    for (const QString &p : parts) {
        if (p.startsWith(u'.') || p.contains(u'\\') || p.toUtf8().size() > 255)
            return {};
        for (const QChar c : p)
            if (c.category() == QChar::Other_Control)
                return {};
    }
    return parts.join(u'/');
}

// --- Rom ---

static QString joined(const QJsonValue &list, int most = 2)
{
    QStringList out;
    for (const QJsonValue &v : list.toArray())
        if (out.size() < most)
            out << v.toString();
    return out.join(S(", "));
}

Rom Rom::fromApi(const QJsonObject &o, const QString &system)
{
    Rom r;
    r.id = o.value(S("id")).toInt();
    r.fsName = o.value(S("fs_name")).toString();
    r.name = o.value(S("name")).toString();
    if (r.name.isEmpty())
        r.name = o.value(S("fs_name_no_tags")).toString();
    if (r.name.isEmpty())
        r.name = r.fsName;
    r.system = system;
    r.desc = o.value(S("summary")).toString();
    const QJsonObject m = o.value(S("metadatum")).toObject();
    r.developer = joined(m.value(S("developers")));
    if (r.developer.isEmpty())
        r.developer = joined(m.value(S("companies")), 1);
    r.publisher = joined(m.value(S("publishers")));
    r.genre = joined(m.value(S("genres")));
    r.players = m.value(S("player_count")).toString();
    if (const QJsonValue d = m.value(S("first_release_date")); d.isDouble())
        r.year = QDateTime::fromMSecsSinceEpoch(qint64(d.toDouble()), QTimeZone::UTC).toString(S("yyyy"));
    if (const double v = m.value(S("average_rating")).toDouble(); v > 0)
        r.rating = std::min(1.0, v / 100);
    r.regions = joined(o.value(S("regions")), 3);
    if (const QString v = o.value(S("revision")).toString(); !v.isEmpty())
        r.regions += (r.regions.isEmpty() ? S("Rev ") : S(", Rev ")) + v;
    r.cover = o.value(S("path_cover_large")).toString();
    r.thumb = o.value(S("path_cover_small")).toString();
    if (r.cover.isEmpty())
        r.cover = r.thumb;
    r.size = qint64(o.value(S("fs_size_bytes")).toDouble());
    // Older versions have has_simple_single_file too; a file has an extension, but so may a folder's name
    r.folder = !o.value(S("has_simple_single_file")).toBool(true);
    r.missing = o.value(S("missing_from_fs")).toBool() || o.value(S("is_physical")).toBool();
    return r;
}

Rom Rom::fromJson(const QJsonObject &o)
{
    Rom r;
    r.id = o.value(S("id")).toInt();
    r.name = o.value(S("name")).toString();
    r.fsName = o.value(S("file")).toString();
    r.system = o.value(S("system")).toString();
    r.desc = o.value(S("desc")).toString();
    r.developer = o.value(S("developer")).toString();
    r.publisher = o.value(S("publisher")).toString();
    r.genre = o.value(S("genre")).toString();
    r.players = o.value(S("players")).toString();
    r.regions = o.value(S("regions")).toString();
    r.year = o.value(S("year")).toString();
    r.cover = o.value(S("cover")).toString();
    r.thumb = o.value(S("thumb")).toString();
    r.size = qint64(o.value(S("size")).toDouble());
    r.rating = o.value(S("rating")).toDouble(-1);
    r.folder = o.value(S("folder")).toBool();
    return r;
}

QJsonObject Rom::toJson() const
{
    return {{S("id"), id}, {S("name"), name}, {S("file"), fsName}, {S("system"), system}, {S("desc"), desc},
            {S("developer"), developer}, {S("publisher"), publisher}, {S("genre"), genre}, {S("players"), players},
            {S("regions"), regions}, {S("year"), year}, {S("cover"), cover}, {S("thumb"), thumb}, {S("size"), double(size)},
            {S("rating"), rating}, {S("folder"), folder}};
}

// --- Fetcher ---

void Fetcher::fetch(int job, const QNetworkRequest &request, const QString &file, qint64 size, const QByteArray &etag)
{
    if (wanted != job)
        return;
    if (!m_net) {
        m_net = new QNetworkAccessManager(this); // here, so that it lives in this thread
        m_net->setAutoDeleteReplies(true);
    }
    QDir().mkpath(QFileInfo(file).absolutePath());
    auto *out = new QFile(file);
    if (!out->open(QIODevice::ReadWrite)) {
        const QString why = out->errorString();
        delete out;
        emit finished(job, S("Can't write to the games folder: ") + why, false, 0);
        return;
    }
    // Without an etag there is no telling whether the file is still the same: from the start then
    qint64 have = etag.isEmpty() || out->size() > size ? 0 : out->size();
    if (size > 0 && have == size) {
        delete out;
        emit finished(job, {}, false, 200);
        return;
    }
    QNetworkRequest q = request;
    q.setRawHeader("Accept-Encoding", "identity"); // as it is: the sizes count
    if (have > 0) {
        q.setRawHeader("Range", "bytes=" + QByteArray::number(have) + '-');
        q.setRawHeader("If-Range", etag); // the whole file if it is another one now
    }
    QNetworkReply *r = m_net->get(q);
    out->setParent(r);
    r->setReadBufferSize(1 << 20);
    struct Run { bool begun = false; QString error; qint64 have, told = 0; };
    auto run = std::make_shared<Run>(Run{false, {}, have, 0});
    const auto drain = [this, r, out, run, job, size] {
        if (wanted != job)
            return r->abort();
        const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status != 200 && status != 206)
            return;
        if (!run->begun) {
            run->begun = true;
            if (status == 200)
                run->have = 0;
            if (!out->resize(run->have) || !out->seek(run->have)) {
                run->error = out->errorString();
                return r->abort();
            }
            emit started(job, r->rawHeader("ETag"));
        }
        const QByteArray data = r->readAll();
        if (out->write(data) != data.size() || !out->flush()) {
            run->error = out->errorString();
            return r->abort();
        }
        run->have += data.size();
        if (size > 0 && run->have > size) {
            run->error = S("The file is not the size RomM says.");
            return r->abort();
        }
        if (run->have - run->told > (256 << 10)) {
            run->told = run->have;
            emit progress(job, run->have);
        }
    };
    connect(r, &QNetworkReply::readyRead, this, drain);
    connect(r, &QNetworkReply::finished, this, [this, r, out, run, drain, job, size] {
        if (wanted != job)
            return;
        if (r->error() == QNetworkReply::NoError && run->error.isEmpty())
            drain();
        const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (!run->error.isEmpty())
            return emit finished(job, run->error, false, status);
        if (r->error() != QNetworkReply::NoError)
            return emit finished(job, Romm::errorText(r), status == 0 || status == 200 || status == 206 || status == 429 || status >= 500, status);
        if (size > 0 && run->have != size)
            return emit finished(job, S("The download stopped early."), true, status);
        fsync(out->handle()); // on the card before it is moved: handhelds get switched off
        out->close();
        emit finished(job, {}, false, status);
    });
}

// --- Downloads ---

Downloads *Downloads::instance()
{
    static Downloads *d = new Downloads;
    return d;
}

Downloads::Downloads() : m_fetcher(new Fetcher)
{
    m_records = load(&m_items);
    m_fetcher->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_fetcher, &QObject::deleteLater);
    connect(this, &Downloads::fetchRequested, m_fetcher, &Fetcher::fetch);
    connect(m_fetcher, &Fetcher::progress, this, [this](int job, qint64 bytes) {
        Item *i = active();
        if (job != m_job || !i)
            return;
        i->done = m_before + bytes;
        m_tries = 0; // it moves
        emit progressed(i->rom.id);
    });
    connect(m_fetcher, &Fetcher::started, this, [this](int job, const QByteArray &etag) {
        Item *i = active();
        if (job != m_job || !i || m_file < 0)
            return;
        i->files[m_file].etag = etag.startsWith("W/") ? QByteArray() : etag; // a weak one is no good for ranges
        save();
    });
    connect(m_fetcher, &Fetcher::finished, this, &Downloads::fetched);
    m_thread.start(QThread::LowPriority);
    m_retry.setSingleShot(true);
    connect(&m_retry, &QTimer::timeout, this, &Downloads::next);
    connect(Romm::instance(), &Romm::pairedChanged, this, [this] {
        if (Romm::instance()->paired())
            next();
        else
            stop();
        emit changed();
    });
    connect(Launcher::instance(), &Launcher::stateChanged, this, [this] {
        if (mayRun())
            next();
        else
            stop();
    });
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        m_fetcher->wanted = 0;
        m_thread.quit();
        m_thread.wait(3000);
    });
}

Downloads::~Downloads() = default;

void Downloads::start()
{
    next();
}

const Downloads::Item *Downloads::item(int romId) const
{
    for (const Item &i : m_items)
        if (i.rom.id == romId)
            return &i;
    return nullptr;
}

Downloads::Item *Downloads::active()
{
    for (Item &i : m_items)
        if (i.state == Active)
            return &i;
    return nullptr;
}

int Downloads::waiting() const
{
    return int(std::count_if(m_items.begin(), m_items.end(), [](const Item &i) { return i.state != Failed; }));
}

bool Downloads::mayRun() const
{
    return !Launcher::instance()->busy() || Config::instance()->flag(S("romm/during_games"), true);
}

QHash<QString, Downloads::Record> Downloads::load(QList<Item> *queue)
{
    QHash<QString, Record> out;
    QFile f(dataDir() + S("/downloads.json"));
    if (!f.open(QIODevice::ReadOnly))
        return out;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    const QJsonObject games = o.value(S("games")).toObject();
    for (auto it = games.begin(); it != games.end(); ++it) {
        const QJsonObject g = it.value().toObject();
        Record r;
        r.rom = Rom::fromJson(g.value(S("rom")).toObject());
        r.path = it.key();
        r.cover = g.value(S("cover")).toString();
        r.when = qint64(g.value(S("when")).toDouble());
        for (const QJsonValue &v : g.value(S("files")).toArray())
            r.files << v.toString();
        out.insert(r.path, r);
    }
    if (!queue)
        return out;
    for (const QJsonValue &v : o.value(S("queue")).toArray()) {
        const QJsonObject q = v.toObject();
        Item i;
        i.rom = Rom::fromJson(q.value(S("rom")).toObject());
        i.dir = q.value(S("dir")).toString();
        i.error = q.value(S("error")).toString();
        i.state = i.error.isEmpty() ? Queued : Failed;
        i.total = i.rom.size;
        for (const QJsonValue &w : q.value(S("files")).toArray()) {
            const QJsonObject x = w.toObject();
            i.files << Item::File{x.value(S("id")).toInt(), x.value(S("path")).toString(), qint64(x.value(S("size")).toDouble()),
                                  x.value(S("etag")).toString().toLatin1()};
        }
        *queue << i;
    }
    return out;
}

void Downloads::save() const
{
    QJsonObject games;
    for (const Record &r : m_records)
        games.insert(r.path, QJsonObject{{S("rom"), r.rom.toJson()}, {S("cover"), r.cover}, {S("when"), double(r.when)},
                                         {S("files"), QJsonArray::fromStringList(r.files)}});
    QJsonArray queue;
    for (const Item &i : m_items) {
        QJsonArray files;
        for (const Item::File &x : i.files)
            files << QJsonObject{{S("id"), x.id}, {S("path"), x.path}, {S("size"), double(x.size)}, {S("etag"), QString::fromLatin1(x.etag)}};
        queue << QJsonObject{{S("rom"), i.rom.toJson()}, {S("dir"), i.dir}, {S("error"), i.error}, {S("files"), files}};
    }
    QDir().mkpath(dataDir());
    QSaveFile f(dataDir() + S("/downloads.json"));
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(QJsonObject{{S("games"), games}, {S("queue"), queue}}).toJson());
        if (f.commit())
            return;
    }
    qWarning("yukilaunch: couldn't save %s", qPrintable(f.fileName()));
}

void Downloads::add(const Rom &rom, const QString &systemDir)
{
    if (item(rom.id) || systemDir.isEmpty())
        return;
    Item i;
    i.rom = rom;
    i.dir = systemDir;
    i.total = rom.size;
    m_items << i;
    save();
    emit changed();
    next();
}

// Next to the system's folder, so that moving the game is a rename; a system's folder can be a link to elsewhere.
QString Downloads::staging(const Item &i) const
{
    const QFileInfo dir(i.dir);
    const QString real = dir.exists() ? dir.canonicalFilePath() : dir.absoluteFilePath();
    return QFileInfo(real).absolutePath() + S("/.yukilaunch-downloads/%1").arg(i.rom.id);
}

void Downloads::stop()
{
    m_fetcher->wanted = 0;
    m_job++; // whatever still comes in is not for us
    m_file = -1;
    m_retry.stop();
    if (Item *i = active()) {
        i->state = Queued;
        emit changed();
    }
}

void Downloads::cancel(int romId)
{
    for (qsizetype n = 0; n < m_items.size(); ++n) {
        if (m_items[n].rom.id != romId)
            continue;
        if (m_items[n].state == Active)
            stop();
        const QString dir = staging(m_items[n]);
        m_items.removeAt(n);
        QDir(dir).removeRecursively();
        QDir().rmdir(QFileInfo(dir).absolutePath()); // if it was the last one
        save();
        emit changed();
        return next();
    }
}

void Downloads::retry(int romId)
{
    for (Item &i : m_items) {
        if (i.rom.id == romId && i.state == Failed) {
            i.state = Queued;
            i.error.clear();
            i.files.clear(); // asked for again: RomM may have rescanned
            save();
            emit changed();
            return next();
        }
    }
}

void Downloads::next()
{
    if (active() || !Romm::instance()->paired() || !mayRun() || m_retry.isActive())
        return;
    for (Item &i : m_items) {
        if (i.state != Queued)
            continue;
        i.state = Active;
        i.done = 0;
        m_before = 0;
        m_file = -1;
        ++m_job;
        emit changed();
        if (i.files.isEmpty())
            askFiles(i.rom.id);
        else
            nextFile();
        return;
    }
}

void Downloads::askFiles(int romId)
{
    Romm::instance()->get(S("/api/roms/%1").arg(romId), {}, this, [this, job = m_job](const QJsonDocument &doc, const QString &error, int status) {
        Item *i = active();
        if (job != m_job || !i)
            return;
        if (!error.isEmpty())
            return fetched(m_job, error, status == 0 || status == 429 || status >= 500, status);
        const QJsonObject o = doc.object();
        const QString root = o.value(S("fs_path")).toString() + u'/';
        const QString name = o.value(S("fs_name")).toString();
        qint64 total = 0;
        for (const QJsonValue &v : o.value(S("files")).toArray()) {
            const QJsonObject f = v.toObject();
            const QString category = f.value(S("category")).toString();
            if (f.value(S("missing_from_fs")).toBool() || (!category.isEmpty() && category != u"game"))
                continue; // manuals, soundtracks, updates and the like
            const QString full = f.value(S("full_path")).toString();
            const QString path = full.startsWith(root) ? safePath(full.mid(root.size())) : QString();
            if (path.isEmpty() || (path != name && !path.startsWith(name + u'/')))
                return fail(S("RomM gives this game a file name that can't be used."));
            const qint64 size = qint64(f.value(S("file_size_bytes")).toDouble());
            i->files << Item::File{f.value(S("id")).toInt(), path, size, {}};
            total += size;
        }
        if (i->files.isEmpty())
            return fail(S("RomM has no files for this game."));
        i->rom.fsName = name;
        i->total = total;
        save();
        nextFile();
    });
}

void Downloads::nextFile()
{
    Item *i = active();
    if (!i)
        return;
    const QString dir = staging(*i);
    if (m_file < 0) {
        if (QFileInfo::exists(i->dir + u'/' + i->rom.fsName))
            return fail(S("There is already a file with this name in the games folder."));
        qint64 total = 0, have = 0;
        for (const Item::File &f : std::as_const(i->files)) {
            total += f.size;
            have += QFileInfo(dir + u'/' + f.path).size();
        }
        i->total = total;
        if (!QDir().mkpath(dir))
            return fail(S("Can't write to the games folder."));
        const QStorageInfo disk(dir);
        if (disk.isValid() && disk.bytesAvailable() < total - have + kSpare)
            return fail(S("Not enough space: %1 needed, %2 free.")
                            .arg(QLocale::c().formattedDataSize(total - have + kSpare, 1, QLocale::DataSizeTraditionalFormat),
                                 QLocale::c().formattedDataSize(disk.bytesAvailable(), 1, QLocale::DataSizeTraditionalFormat)));
    } else {
        m_before += i->files[m_file].size;
        i->done = m_before;
    }
    if (++m_file >= i->files.size())
        return finish();
    const Item::File &f = i->files[m_file];
    const QString name = QString::fromLatin1(QUrl::toPercentEncoding(QFileInfo(f.path).fileName()));
    QUrl url = Romm::instance()->url({});
    url.setPath(url.path() + S("/api/roms/%1/files/content/").arg(f.id) + name, QUrl::StrictMode);
    m_fetcher->wanted = m_job;
    emit fetchRequested(m_job, Romm::instance()->request(url), dir + u'/' + f.path, f.size, f.etag);
}

void Downloads::fetched(int job, const QString &error, bool retry, int status)
{
    Item *i = active();
    if (job != m_job || !i)
        return;
    if (error.isEmpty()) {
        ++m_job; // a number for each file
        return nextFile();
    }
    if (status == 401) { // waits for the device to be connected again
        Romm::instance()->rejected();
        return;
    }
    if (retry && ++m_tries <= kTries) {
        qInfo("yukilaunch: download of %s: %s Trying again.", qPrintable(i->rom.fsName), qPrintable(error));
        stop();
        m_retry.start(std::min(60, 2 << m_tries) * 1000);
        return;
    }
    fail(error);
}

void Downloads::fail(const QString &error)
{
    Item *i = active();
    if (!i)
        return;
    i->state = Failed;
    i->error = error;
    m_fetcher->wanted = 0;
    ++m_job;
    m_file = -1;
    m_tries = 0;
    const QString name = i->rom.name;
    qWarning("yukilaunch: download of %s failed: %s", qPrintable(i->rom.fsName), qPrintable(error));
    save();
    emit changed();
    emit failed(name, error);
    next();
}

void Downloads::finish()
{
    const Item *i = active();
    const QString dir = staging(*i), to = i->dir + u'/' + i->rom.fsName;
    if (!QDir().mkpath(i->dir))
        return fail(S("Can't write to the games folder."));
    if (QFileInfo::exists(to))
        return fail(S("There is already a file with this name in the games folder."));
    if (!QFile::rename(dir + u'/' + i->rom.fsName, to))
        return fail(S("Couldn't move the game to its folder."));
    QDir(dir).removeRecursively();
    QDir().rmdir(QFileInfo(dir).absolutePath());

    Record r;
    r.rom = i->rom;
    r.rom.size = i->total;
    r.path = to;
    r.when = QDateTime::currentMSecsSinceEpoch();
    for (const Item::File &f : i->files)
        r.files << f.path;
    m_records.insert(to, r);
    m_items.removeAt(i - m_items.constData());
    m_file = -1;
    m_tries = 0;
    ++m_job;
    save();
    emit changed();
    if (r.rom.cover.isEmpty())
        emit installed(to, r.rom.name);
    else
        fetchCover(to); // then installed: the library is read once, with the cover
    next();
}

void Downloads::fetchCover(const QString &path)
{
    auto *net = new QNetworkAccessManager(this);
    QNetworkReply *r = net->get(Romm::instance()->request(Romm::instance()->url(m_records.value(path).rom.cover)));
    connect(r, &QNetworkReply::finished, this, [this, net, r, path] {
        net->deleteLater();
        const auto it = m_records.find(path);
        if (it == m_records.end())
            return;
        const QByteArray data = r->error() == QNetworkReply::NoError ? r->readAll() : QByteArray();
        const QString ext = data.startsWith("\x89PNG") ? S("png") : data.startsWith("\xff\xd8") ? S("jpg")
                          : data.startsWith("RIFF") && data.mid(8, 4) == "WEBP" ? S("webp") : QString();
        if (!ext.isEmpty()) {
            const QString file = dataDir() + S("/covers/%1.").arg(it->rom.id) + ext;
            QDir().mkpath(QFileInfo(file).absolutePath());
            QSaveFile f(file);
            if (f.open(QIODevice::WriteOnly) && f.write(data) == data.size() && f.commit()) {
                it->cover = file;
                save();
            }
        }
        emit installed(path, it->rom.name);
    });
}

bool Downloads::remove(const QString &path)
{
    const auto it = m_records.constFind(path);
    if (it == m_records.constEnd())
        return false;
    const Record r = *it;
    const QString dir = path.chopped(r.rom.fsName.size() + 1);
    for (const QString &f : r.files) {
        const QString file = dir + u'/' + f;
        if (QFileInfo::exists(file) && !QFile::remove(file))
            return false;
    }
    for (const QString &f : r.files) // innermost first; one with something else in it stays
        for (QString d = QFileInfo(f).path(); d != u"."; d = QFileInfo(d).path())
            if (!QDir().rmdir(dir + u'/' + d))
                break;
    if (!r.cover.isEmpty())
        QFile::remove(r.cover);
    m_records.remove(path);
    save();
    emit changed();
    return true;
}
