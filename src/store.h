#pragma once
// Store: the games of the user's own RomM server, to download to this device. Setup (the address, then a code to
// approve in RomM), the platforms this device has a system for, their games, a search and what is downloaded. Nav sends
// it the input while it is open, as it does Settings; StorePage.qml draws it. Romm talks to the server, Downloads fetches.
#include "downloads.h"

#include <QAbstractListModel>
#include <QPointer>
#include <QUrl>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class QNetworkReply;
class QQmlEngine;
class QJSEngine;

// The rows of the games list: as many as the server has, loaded a page at a time around the selected one.
class StoreModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("from Store.games")
public:
    using QAbstractListModel::QAbstractListModel;
    enum Role { NameRole = Qt::UserRole + 1, SubRole, CoverRole, StatusRole, ProgressRole };
    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : int(m_roms.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setCount(int n); // empty rows
    void setRoms(const QList<Rom> &roms);
    void put(int row, const Rom &rom);
    void touch(int romId = 0); // the state of one or all changed
    const Rom *at(int row) const { return row >= 0 && row < m_roms.size() && m_roms[row].id > 0 ? &m_roms[row] : nullptr; }

private:
    QList<Rom> m_roms; // id 0: not loaded
};

class Store : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool open READ isOpen NOTIFY openChanged)
    Q_PROPERTY(QString page READ page NOTIFY changed)       // address, pair, home, search, games
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)     // instead of the page's content; confirm tries again
    Q_PROPERTY(QString note READ note NOTIFY changed)       // a line under the page's content
    Q_PROPERTY(QString text READ text NOTIFY changed)       // address, search: what is typed
    Q_PROPERTY(QStringList keys READ keys NOTIFY changed)
    Q_PROPERTY(int key READ key NOTIFY indexChanged)
    Q_PROPERTY(QString code READ code NOTIFY changed)       // pair
    Q_PROPERTY(QString approveAt READ approveAt NOTIFY changed)
    Q_PROPERTY(QUrl qr READ qr NOTIFY changed)              // empty: built without libqrencode
    Q_PROPERTY(QVariantList places READ places NOTIFY changed) // home: name, icon, count
    Q_PROPERTY(QObject *games READ games CONSTANT)
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(int index READ index NOTIFY indexChanged)    // home and games: the selected row
    Q_PROPERTY(QVariantMap game READ game NOTIFY gameChanged)
    Q_PROPERTY(QString question READ question NOTIFY changed) // confirm or back answers it
    Q_PROPERTY(QVariantList hints READ hints NOTIFY hintsChanged)
    Q_PROPERTY(int pageSize MEMBER m_pageSize)

public:
    static Store *instance();
    static Store *create(QQmlEngine *, QJSEngine *);

    bool isOpen() const { return m_open; }
    QString page() const { return m_page; }
    QString title() const;
    bool busy() const { return m_busy; }
    QString error() const { return m_error; }
    QString note() const;
    QString text() const { return m_text; }
    QStringList keys() const;
    int key() const { return m_key; }
    QString code() const;
    QString approveAt() const;
    QUrl qr() const;
    QVariantList places() const { return m_places; }
    QObject *games() const { return m_model; }
    int count() const { return m_model->rowCount(); }
    int index() const { return m_index; }
    QVariantMap game() const;
    QString question() const { return m_question; }
    QVariantList hints() const;

    void open();
    void close();
    void action(const QString &a);
    bool typing() const { return m_open && (m_page == u"address" || m_page == u"search") && !m_busy; }
    void keyboard(const QString &text); // from a real keyboard; confirm then means done
    Q_INVOKABLE void erase();
    Q_INVOKABLE void press(int key);
    Q_INVOKABLE void select(int row);
    Q_INVOKABLE void activate(int row); // a tap on the selected one

    // ES-DE's system for a RomM platform, of those there are: by its folder's name, RomM's name for it, then other names.
    static QString systemFor(const QString &slug, const QString &folder, const QStringList &systems);
    // none, queued, downloading, failed, library or unavailable
    static QString status(const Rom &rom);
    static double progress(const Rom &rom);

signals:
    void openChanged();
    void changed();
    void indexChanged();
    void gameChanged();
    void hintsChanged();

private:
    struct Place { QString kind, label, icon, system; QList<int> platforms; int count = -1; }; // kind: a platform's is "platform"

    Store();
    void go(const QString &page);
    void setError(const QString &error);
    void drop(); // answers that are still to come
    void loadPlaces();
    void rebuildPlaces();
    void openPlace(int row);
    void openGames(const Place &p, const QString &search, bool latest);
    void loadAround(int row);
    void loadPage(int first);
    void showDownloaded();
    void setIndex(int i);
    void setText(const QString &t);
    void enter(); // the text is complete
    void rescan();
    void act();   // confirm on a game
    void other(); // X on a game
    void jumpLetter(int dir);
    static QString path(const Rom &rom);        // where it is, or goes
    static QString unavailable(const Rom &rom); // why it can't be downloaded; empty: it can

    StoreModel *m_model;
    bool m_open = false, m_busy = false, m_keyboard = false;
    QString m_page, m_error, m_offline, m_text, m_question, m_search;
    int m_key = 0, m_index = 0, m_homeIndex = 0, m_pageSize = 6, m_hidden = 0;
    QList<Place> m_platforms, m_all; // the server's; and the rows, with the ones on top
    QVariantList m_places;
    Place m_place;       // whose games are open
    bool m_latest = false, m_rescan = false;
    QHash<int, QString> m_systemOf; // platform id -> system
    QHash<int, QPointer<QNetworkReply>> m_loading; // by first row
    QList<int> m_letters; // first rows of the letters
};
