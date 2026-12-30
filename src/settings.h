#pragma once
// Settings: the settings menu. Pages of rows, each row a config.ini key, built fresh from the current state (the
// installed themes, the connected screens, the emulators each system offers). A change is saved to the user's
// config.ini and applied at once (Config::valueChanged). Input comes through Nav::action while the menu is open;
// SettingsPage.qml draws it. A new setting is one more row in page().
#include <QAbstractListModel>
#include <QObject>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

struct SettingRow
{
    enum Kind {
        Page,    // opens another page (id)
        Toggle,  // true or false
        Choice,  // one of choices: left/right step through them, confirm lists them
        Folder,  // a folder, picked in the folder browser
        Option,  // one choice in a choice's list, or an entry of the folder browser
        Action,  // does something (id)
        Info     // text only
    };
    Kind kind = Info;
    QString id; // the config key; for the other kinds a page, option value or action name
    QString label, value, desc;
    QList<QPair<QString, QString>> choices; // value, text
    QString fallback;                       // what an unset key means
    bool ordered = false;                   // a scale: left/right stop at the ends
    bool files = false;                     // Folder: a picture is picked, not a folder
    bool listOnly = false;                  // left/right open the list instead of changing the value
    bool on = false;                        // Toggle: its state; Option: the current one
    bool changed = false;                   // set by the user, so it can be reset
    bool operator==(const SettingRow &) const = default;
};

class SettingsModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("from Settings.rows")
public:
    using QAbstractListModel::QAbstractListModel;
    enum Role { LabelRole = Qt::UserRole + 1, ValueRole, KindRole, OnRole, ChangedRole, ChoicesRole, ChoiceRole };
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void setRows(const QList<SettingRow> &rows);
    const QList<SettingRow> &rows() const { return m_rows; }

private:
    QList<SettingRow> m_rows;
};

class Settings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool open READ isOpen NOTIFY openChanged)
    Q_PROPERTY(QObject *rows READ rows CONSTANT)
    Q_PROPERTY(int index READ index NOTIFY indexChanged)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString label READ label NOTIFY changed)             // the selected row's
    Q_PROPERTY(QString description READ description NOTIFY changed)
    Q_PROPERTY(QString acceptHint READ acceptHint NOTIFY changed)   // empty: confirm does nothing here
    Q_PROPERTY(QUrl preview READ preview NOTIFY changed)            // the selected row's picture, if it is one
    Q_PROPERTY(bool resettable READ resettable NOTIFY changed)

public:
    static Settings *instance();
    static Settings *create(QQmlEngine *, QJSEngine *);

    bool isOpen() const { return !m_stack.isEmpty(); }
    QObject *rows() const { return m_model; }
    int index() const { return m_index; }
    QString title() const;
    QString label() const;
    QString description() const;
    QString acceptHint() const;
    bool resettable() const;
    QUrl preview() const;

    // A top page's name, or empty for the first menu. direct: back closes the page instead of showing the first menu.
    void open(const QString &page = {}, bool direct = false);
    // The options of one game (by path): settings kept with the game, not in config.ini.
    void openGame(const QString &path);
    void openQuick(); // the few settings of a layout's own settings button
    static QVariantList pageList(); // the first menu's pages: id, label, desc
    void action(const QString &name);
    Q_INVOKABLE void activate(int index); // a tap
    Q_INVOKABLE void choose(int index, int choice); // a tap on one of a row's choices
    Q_INVOKABLE void close();
    Q_PROPERTY(int pageSize MEMBER m_pageSize NOTIFY pageSizeChanged)

signals:
    void openChanged();
    void indexChanged();
    void changed();
    void pageSizeChanged();

private:
    struct Frame
    {
        QString page;   // "", a top page, "choose" or "folder"
        SettingRow row; // choose, folder: the setting being changed
        QString dir;    // folder: where the browser is
        int index = 0;
    };

    Settings();
    QList<SettingRow> page(const Frame &f) const;
    QList<SettingRow> folderPage(const Frame &f) const;
    void refresh();
    void setIndex(int i);
    void push(const Frame &f);
    void back();
    void step(int dir);
    void set(const QString &key, const QString &value);
    void reset(const QString &key);
    QString stored(const QString &key, const QString &fallback) const; // what a row's key is set to
    QList<SettingRow> gamePage() const;
    const SettingRow *current() const;

    SettingsModel *m_model;
    QList<Frame> m_stack;
    QString m_gamePath; // openGame
    int m_index = 0;
    int m_pageSize = 6;
};
