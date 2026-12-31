#pragma once
// Downloads: games from RomM on their way into the ROM folders, one at a time, in the background. A game is put
// together in .yukilaunch-downloads next to the systems' folders (which no launcher looks in), and moved into its system's
// folder once it is whole. The queue outlives a restart, and a download goes on where it stopped.
// What came from here is remembered in ~/.local/share/yukilaunch/downloads.json with its name, description and cover:
// the library shows those where ES-DE has nothing. ES-DE's own files are not touched.
#include <QHash>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QObject>
#include <QStringList>
#include <QThread>
#include <QTimer>
#include <atomic>

class QNetworkAccessManager;

// A game as RomM has it.
struct Rom
{
    int id = 0;
    QString name, fsName;  // fsName: its file or folder
    QString system;        // ES-DE's name for its platform; empty: this device has none
    QString desc, developer, publisher, genre, players, regions, year;
    QString cover, thumb;  // paths on the server
    qint64 size = 0;
    double rating = -1;    // 0 to 1
    bool folder = false, missing = false;

    static Rom fromApi(const QJsonObject &o, const QString &system);
    static Rom fromJson(const QJsonObject &o);
    QJsonObject toJson() const;
};

// Fetches one file, in a thread of its own: writing to an SD card can take its time.
class Fetcher : public QObject
{
    Q_OBJECT
public:
    std::atomic<int> wanted = 0; // the job that still counts: another number stops the one that runs
public slots:
    void fetch(int job, const QNetworkRequest &request, const QString &file, qint64 size, const QByteArray &etag);
signals:
    void progress(int job, qint64 bytes);
    void started(int job, const QByteArray &etag);
    // retry: worth another try (the network), unlike a full card
    void finished(int job, const QString &error, bool retry, int status);

private:
    QNetworkAccessManager *m_net = nullptr;
};

class Downloads : public QObject
{
    Q_OBJECT
public:
    enum State { None, Queued, Active, Failed };
    struct Item
    {
        Rom rom;
        struct File { int id = 0; QString path; qint64 size = 0; QByteArray etag; }; // path: from the system's folder
        QList<File> files; // empty: not asked for yet
        QString dir;       // the system's folder
        State state = Queued;
        QString error;
        qint64 done = 0, total = 0;
    };
    struct Record { Rom rom; QString path, cover; QStringList files; qint64 when = 0; };

    static Downloads *instance();
    void start(); // goes on with what was left

    const QList<Item> &items() const { return m_items; }
    const Item *item(int romId) const;
    const QHash<QString, Record> &records() const { return m_records; } // by path
    int waiting() const; // queued or on their way

    void add(const Rom &rom, const QString &systemDir);
    void cancel(int romId);
    void retry(int romId);
    // Deletes the files that were downloaded, and folders that are empty then. Saves and the like stay.
    bool remove(const QString &path);

    // For the library's scan, from any thread: what is known of the downloaded games, by path.
    static QHash<QString, Record> load(QList<Item> *queue = nullptr);

signals:
    void changed();             // items, states, records
    void progressed(int romId); // the active one
    void installed(const QString &path, const QString &name);
    void failed(const QString &name, const QString &error);
    void fetchRequested(int job, const QNetworkRequest &request, const QString &file, qint64 size, const QByteArray &etag);

private:
    Downloads();
    ~Downloads() override;
    void save() const;
    void next();
    void askFiles(int romId);
    void nextFile();
    void fetched(int job, const QString &error, bool retry, int status);
    void finish();
    void fail(const QString &error);
    void stop(); // the running fetch
    void fetchCover(const QString &path);
    bool mayRun() const;
    Item *active();
    QString staging(const Item &i) const;

    QList<Item> m_items;
    QHash<QString, Record> m_records;
    QThread m_thread;
    Fetcher *m_fetcher;
    int m_job = 0, m_file = -1, m_tries = 0;
    qint64 m_before = 0; // bytes of the files that are done
    QTimer m_retry;
};
