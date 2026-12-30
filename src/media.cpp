#include "media.h"
#include "config.h"
#include "library.h"
#include "esde.h"
#include "player.h"

#include <QCollator>
#include <QDir>
#include <QDirIterator>
#include <QImageReader>
#include <QQmlEngine>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QUrl>
#include <algorithm>

struct Kind { QString id, label, icon; };

static const QList<Kind> kKinds = {
    {QStringLiteral("music"), QStringLiteral("Music"), QStringLiteral("music")},
    {QStringLiteral("video"), QStringLiteral("Videos"), QStringLiteral("video")},
    {QStringLiteral("photo"), QStringLiteral("Photos"), QStringLiteral("photo")},
};

static bool isKind(const QString &kind, const QString &file)
{
    static const QSet<QString> music = {
        QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("ogg"), QStringLiteral("oga"), QStringLiteral("opus"),
        QStringLiteral("m4a"), QStringLiteral("aac"), QStringLiteral("wav"), QStringLiteral("wma"), QStringLiteral("aiff"),
        QStringLiteral("ape"), QStringLiteral("wv"), QStringLiteral("mka")};
    static const QSet<QString> video = {
        QStringLiteral("mp4"), QStringLiteral("mkv"), QStringLiteral("webm"), QStringLiteral("avi"), QStringLiteral("mov"),
        QStringLiteral("m4v"), QStringLiteral("mpg"), QStringLiteral("mpeg"), QStringLiteral("wmv"), QStringLiteral("flv"),
        QStringLiteral("ts"), QStringLiteral("m2ts"), QStringLiteral("ogv"), QStringLiteral("3gp")};
    static const QSet<QString> photo = [] {
        QSet<QString> s;
        for (const QByteArray &f : QImageReader::supportedImageFormats())
            s << QString::fromLatin1(f).toLower();
        s.subtract({QStringLiteral("pdf"), QStringLiteral("svg"), QStringLiteral("svgz"), QStringLiteral("ico"), QStringLiteral("cur")});
        return s;
    }();
    const QString ext = file.mid(file.lastIndexOf(u'.') + 1).toLower();
    return (kind == u"music" ? music : kind == u"video" ? video : photo).contains(ext);
}

Media *Media::instance()
{
    static Media *m = new Media;
    return m;
}

Media *Media::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
    return instance();
}

Media::Media()
{
    m_slides.setSingleShot(false);
    connect(&m_slides, &QTimer::timeout, this, [this] { stepPhoto(1); });
    connect(Config::instance(), &Config::valueChanged, this, [this](const QString &key) {
        if (key.isEmpty() || key.startsWith(QStringLiteral("media/")))
            refreshKinds();
    });
    connect(Library::instance(), &Library::loaded, this, &Media::refreshKinds); // Reload games looks here too
    refreshKinds();
}

QString Media::folder(const QString &kind)
{
    const QString set = Config::instance()->value(QStringLiteral("media/%1_dir").arg(kind));
    if (!set.isEmpty())
        return QDir::cleanPath(esde::expandHome(set));
    return QStandardPaths::writableLocation(kind == u"music" ? QStandardPaths::MusicLocation
                                            : kind == u"video" ? QStandardPaths::MoviesLocation
                                                               : QStandardPaths::PicturesLocation);
}

// Stops at the first file that fits, and after some thousands that do not: this runs on the main thread.
static bool hasAny(const QString &kind, const QString &dir)
{
    // a folder that was never set apart (no Music folder) can be the home folder itself: that is not a media folder
    if (dir.isEmpty() || QDir::cleanPath(dir) == QDir::homePath() || !QFileInfo(dir).isDir())
        return false;
    int seen = 0;
    QDirIterator it(dir, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext() && ++seen < 5000)
        if (isKind(kind, it.next()))
            return true;
    return false;
}

void Media::refreshKinds()
{
    QVariantList out;
    for (const Kind &k : kKinds)
        if (hasAny(k.id, folder(k.id)))
            out << QVariantMap{{QStringLiteral("id"), k.id}, {QStringLiteral("label"), k.label}, {QStringLiteral("icon"), k.icon}};
    if (!m_kind.isEmpty() && folder(m_kind) == m_root)
        list(m_dir, m_rows.value(m_index).toMap().value(QStringLiteral("path")).toString());
    else if (!m_kind.isEmpty())
        browse(QString(m_kind));
    if (out == m_kinds)
        return;
    m_kinds = out;
    emit kindsChanged();
}

QStringList Media::kindIds() const
{
    QStringList ids;
    for (const QVariant &k : m_kinds)
        ids << k.toMap().value(QStringLiteral("id")).toString();
    return ids;
}

QString Media::title() const
{
    if (m_dir != m_root)
        return QFileInfo(m_dir).fileName();
    for (const Kind &k : kKinds)
        if (k.id == m_kind)
            return k.label;
    return {};
}

static QString url(const QString &file)
{
    return QUrl::fromLocalFile(file).toString();
}

// The picture that goes with a folder of music, or beside a video.
static QString coverIn(const QString &dir)
{
    for (const char *n : {"cover.jpg", "cover.png", "folder.jpg", "folder.png", "front.jpg", "Cover.jpg", "Folder.jpg", "AlbumArt.jpg"})
        if (QFileInfo::exists(dir + u'/' + QLatin1String(n)))
            return url(dir + u'/' + QLatin1String(n));
    return {};
}

void Media::list(const QString &dir, const QString &select)
{
    m_dir = dir;
    QCollator coll;
    coll.setNumericMode(true);
    coll.setCaseSensitivity(Qt::CaseInsensitive);
    const auto sorted = [&](QStringList names) {
        std::sort(names.begin(), names.end(), coll);
        return names;
    };
    const QDir d(dir);
    QVariantList folders, files;
    const QString cover = m_kind == u"music" ? coverIn(dir) : QString();
    const auto row = [](const QString &name, const char *type, const QString &icon, const QString &picture, const QString &path) {
        return QVariantMap{{QStringLiteral("name"), name}, {QStringLiteral("type"), QLatin1String(type)}, {QStringLiteral("icon"), icon},
                           {QStringLiteral("picture"), picture}, {QStringLiteral("path"), path}};
    };
    if (QFileInfo(dir).isDir()) {
        for (const QString &n : sorted(d.entryList(QDir::Dirs | QDir::NoDotAndDotDot))) {
            const QString path = d.filePath(n);
            if (hasAny(m_kind, path))
                folders << row(n, "folder", QStringLiteral("folder"), m_kind == u"photo" ? QString() : coverIn(path), path);
        }
        for (const QString &n : sorted(d.entryList(QDir::Files))) {
            if (!isKind(m_kind, n))
                continue;
            const QString path = d.filePath(n);
            QString picture = m_kind == u"photo" ? url(path) : cover;
            if (m_kind == u"video") {
                for (const char *e : {".jpg", ".png", "-poster.jpg"})
                    if (const QString p = d.filePath(QFileInfo(n).completeBaseName()) + QLatin1String(e); QFileInfo::exists(p)) {
                        picture = url(p);
                        break;
                    }
            }
            files << row(m_kind == u"photo" ? n : QFileInfo(n).completeBaseName(), "file", m_kind, picture, path);
        }
    }
    m_rows = folders + files;
    if (m_kind == u"music" && m_rows.size() > 1)
        m_rows.prepend(row(QStringLiteral("Shuffle all"), "shuffle", QStringLiteral("shuffle"), {}, dir));
    m_index = 0;
    for (int i = 0; i < m_rows.size(); ++i)
        if (!select.isEmpty() && m_rows[i].toMap().value(QStringLiteral("path")) == select && m_rows[i].toMap().value(QStringLiteral("type")).toString() != u"shuffle")
            m_index = i;
    emit rowsChanged();
    emit indexChanged();
}

void Media::browse(const QString &kind)
{
    const QString root = QDir::cleanPath(folder(kind));
    if (kind == m_kind && root == m_root)
        return; // still where it was left
    m_kind = kind;
    m_root = root;
    list(root);
}

void Media::openPage(const QString &kind)
{
    browse(kind);
    if (m_open)
        return;
    m_open = true;
    emit openChanged();
}

void Media::close()
{
    closePhoto();
    if (!m_open)
        return;
    m_open = false;
    emit openChanged();
}

void Media::up()
{
    if (!atTop())
        list(QFileInfo(m_dir).absolutePath(), m_dir);
}

void Media::select(int row)
{
    row = std::clamp(row, 0, std::max(0, int(m_rows.size()) - 1));
    if (row == m_index)
        return;
    m_index = row;
    emit indexChanged();
}

void Media::activate(int row)
{
    if (row < 0 || row >= m_rows.size())
        return;
    select(row);
    const QVariantMap r = m_rows[row].toMap();
    const QString type = r.value(QStringLiteral("type")).toString(), path = r.value(QStringLiteral("path")).toString();
    if (type == u"folder")
        return list(path);
    if (type == u"shuffle") {
        QStringList files;
        QDirIterator it(path, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext() && files.size() < 5000)
            if (const QString f = it.next(); isKind(m_kind, f))
                files << f;
        std::shuffle(files.begin(), files.end(), *QRandomGenerator::global());
        return Player::instance()->playMusic(files, 0);
    }
    QStringList files; // the folder's: they follow on from this one
    int at = 0;
    for (const QVariant &v : std::as_const(m_rows)) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("type")).toString() != u"file")
            continue;
        if (m.value(QStringLiteral("path")) == path)
            at = int(files.size());
        files << m.value(QStringLiteral("path")).toString();
    }
    if (m_kind == u"video")
        return Player::instance()->playVideo(path);
    if (m_kind == u"photo") {
        m_photos = files;
        m_photo = at;
        m_zoom = 1;
        emit photoChanged();
        return;
    }
    if (Player::instance()->music() && Player::instance()->file() == path)
        return Player::instance()->togglePause();
    Player::instance()->playMusic(files, at);
}

void Media::action(const QString &a)
{
    if (m_photo >= 0)
        return photoAction(a);
    Player *player = Player::instance();
    const int n = int(m_rows.size());
    if (a == u"back") {
        if (!atTop())
            up();
        else
            close();
    } else if (a == u"menu") {
        close();
    } else if (a == u"favorite") {
        player->togglePause();
    } else if (a == u"prevSystem") {
        player->previous();
    } else if (a == u"nextSystem") {
        player->next();
    } else if (n == 0) {
        return;
    } else if (a == u"accept") {
        activate(m_index);
    } else if (m_columns > 1 && (a == u"up" || a == u"down")) {
        select(a == u"up" ? (m_index >= m_columns ? m_index - m_columns : m_index) : m_index + m_columns);
    } else if (m_columns > 1 && (a == u"left" || a == u"right")) {
        select(m_index + (a == u"left" ? -1 : 1));
    } else if (a == u"up" || a == u"down") {
        select((m_index + (a == u"up" ? n - 1 : 1)) % n);
    } else if (a == u"pageUp" || a == u"pageDown") {
        select(m_index + (a == u"pageUp" ? -1 : 1) * std::max(1, m_pageSize));
    }
}

// --- one photo, full screen ---

void Media::closePhoto()
{
    if (m_photo < 0)
        return;
    const QString path = photo();
    m_slides.stop();
    m_photo = -1;
    m_photos.clear();
    for (int i = 0; i < m_rows.size(); ++i) // on the last one seen
        if (m_rows[i].toMap().value(QStringLiteral("path")) == path)
            select(i);
    emit photoChanged();
}

void Media::stepPhoto(int by)
{
    if (m_photo < 0 || m_photos.isEmpty())
        return;
    const int n = int(m_photos.size());
    m_photo = ((m_photo + by) % n + n) % n;
    m_zoom = 1;
    m_panX = m_panY = 0.5;
    emit photoChanged();
}

void Media::photoAction(const QString &a)
{
    if (a == u"accept") {
        if (m_slides.isActive())
            m_slides.stop();
        else
            m_slides.start(1000 * std::max(2, Config::instance()->value(QStringLiteral("media/slide_seconds"), QStringLiteral("5")).toInt()));
        m_zoom = 1;
        emit photoChanged();
        return;
    }
    if (a == u"back" && m_zoom > 1) {
        m_zoom = 1;
        m_panX = m_panY = 0.5;
        emit photoChanged();
        return;
    }
    if (a == u"back" || a == u"menu")
        return closePhoto();
    if (a == u"pageUp" || a == u"pageDown") {
        m_slides.stop();
        m_zoom = a == u"pageDown" ? std::min(4, m_zoom * 2) : std::max(1, m_zoom / 2);
        if (m_zoom == 1)
            m_panX = m_panY = 0.5;
        emit photoChanged();
        return;
    }
    if (m_zoom > 1 && (a == u"left" || a == u"right" || a == u"up" || a == u"down")) {
        const double by = 0.25 / m_zoom, edge = 0.5 / m_zoom;
        double &p = a == u"left" || a == u"right" ? m_panX : m_panY;
        p = std::clamp(p + (a == u"left" || a == u"up" ? -by : by), edge, 1 - edge);
        emit photoChanged();
        return;
    }
    if (a == u"left" || a == u"up" || a == u"prevSystem" || a == u"right" || a == u"down" || a == u"nextSystem") {
        if (m_slides.isActive())
            m_slides.start(); // the full time for the next one
        stepPhoto(a == u"left" || a == u"up" || a == u"prevSystem" ? -1 : 1);
    }
}
