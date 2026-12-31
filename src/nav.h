#pragma once
// Nav: where the user is (view, system, game, menu) and what each input action does. Every window binds to the
// same Nav, so on a dual-screen device the top screen follows what the bottom screen selects, whichever screen
// was touched or whichever pad button was pressed.
#include <QAbstractListModel>
#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <functional>

class QQmlEngine;
class QJSEngine;

class SystemModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("from Nav.systems")
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged) // changes when rows change: for get() bindings
public:
    explicit SystemModel(QObject *parent = nullptr);
    Q_INVOKABLE QVariantMap get(int row) const;
    int revision() const { return m_revision; }
signals:
    void revisionChanged();
public:
    enum Role { NameRole = Qt::UserRole + 1, FullNameRole, PlatformRole, CountRole, LogoRole, KindRole, FavoritesRole, IconRole, MakerRole };
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void reset() { beginResetModel(); endResetModel(); }

private:
    int m_revision = 0;
};

class GameModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("from Nav.games")
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged) // changes when rows change: for get() bindings
public:
    explicit GameModel(QObject *parent = nullptr);
    Q_INVOKABLE QVariantMap get(int row) const;
    int revision() const { return m_revision; }
signals:
    void revisionChanged();
public:
    enum Role { IdRole = Qt::UserRole + 1, NameRole, FavoriteRole, SystemNameRole, CoverRole, LetterRole };
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void setIds(const QList<int> &ids);
    const QList<int> &ids() const { return m_ids; }

private:
    QList<int> m_ids;
    int m_revision = 0;
};

class Nav : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString view READ view NOTIFY viewChanged)
    Q_PROPERTY(int systemIndex READ systemIndex NOTIFY systemIndexChanged)
    Q_PROPERTY(int gameIndex READ gameIndex NOTIFY gameIndexChanged)
    Q_PROPERTY(QVariantMap system READ system NOTIFY systemIndexChanged)
    Q_PROPERTY(QVariantMap game READ game NOTIFY gameChanged)
    Q_PROPERTY(QObject *systems READ systems CONSTANT)
    Q_PROPERTY(QObject *games READ games CONSTANT)
    Q_PROPERTY(int gameCount READ gameCount NOTIFY systemIndexChanged)
    // Set by the layout: a grid moves by rows on up/down; a list (1 column) jumps by letter on left/right.
    Q_PROPERTY(int systemColumns MEMBER m_systemColumns NOTIFY layoutChanged)
    Q_PROPERTY(int gameColumns MEMBER m_gameColumns NOTIFY layoutChanged)
    Q_PROPERTY(int pageSize MEMBER m_pageSize NOTIFY layoutChanged)
    // a horizontal carousel of games: left/right move one game, up/down jump by letter
    Q_PROPERTY(bool gameHorizontal MEMBER m_gameHorizontal NOTIFY layoutChanged)
    // A cross (layouts/cross sets it): sections across, the selected one's rows up and down, always both in view.
    // Section 0 is the settings, then Media.kinds, then the systems. L2/R2 jump by letter, or by track in music.
    Q_PROPERTY(bool cross READ cross WRITE setCross NOTIFY layoutChanged)
    Q_PROPERTY(int section READ section NOTIFY sectionChanged)
    Q_PROPERTY(int firstSystem READ firstSystem NOTIFY sectionsChanged) // the first system's section
    Q_PROPERTY(bool onMedia READ onMedia NOTIFY sectionChanged)
    Q_PROPERTY(int settingsRow READ settingsRow NOTIFY sectionChanged)
    Q_PROPERTY(QVariantList settingsPages READ settingsPages CONSTANT)
    // Tiles that fill columns from top to bottom and run off to the right, this many rows of them. 0: not used.
    Q_PROPERTY(int tileRows MEMBER m_tileRows NOTIFY layoutChanged)
    // Pages of tiles, systemColumns or gameColumns wide and this many rows high: left and right go on to the page beside,
    // up and down stay on theirs, L1/R1 turn it. 0: not used.
    Q_PROPERTY(int pageRows MEMBER m_pageRows NOTIFY layoutChanged)
    // A row of shortcuts above the tiles, reached with up: the layout's list of ids for run(). With gameHorizontal it is
    // there for the games too, and L1/R1 jump by letter in place of up and down.
    Q_PROPERTY(QStringList toolbar MEMBER m_toolbar NOTIFY layoutChanged)
    // The shortcuts are below, reached with down: under a row of systems, or the last row of pageRows
    Q_PROPERTY(bool toolbarBelow MEMBER m_toolbarBelow NOTIFY layoutChanged)
    Q_PROPERTY(int toolbarIndex READ toolbarIndex NOTIFY toolbarIndexChanged) // -1: the tiles have the focus
    Q_PROPERTY(bool menuOpen READ menuOpen NOTIFY menuChanged)
    Q_PROPERTY(QVariantList menuItems READ menuItems NOTIFY menuChanged)
    Q_PROPERTY(int menuIndex READ menuIndex NOTIFY menuChanged)
    Q_PROPERTY(QString toast READ toast NOTIFY toastChanged)
    Q_PROPERTY(bool dual READ dual NOTIFY dualChanged)

public:
    static Nav *instance();
    static Nav *create(QQmlEngine *, QJSEngine *);

    QString view() const { return m_view; }
    int currentGameId() const; // -1: none
    int systemIndex() const { return m_systemIndex; }
    int gameIndex() const { return m_gameIndex; }
    QVariantMap system() const;
    QVariantMap game() const;
    QObject *systems() const { return m_systems; }
    QObject *games() const { return m_games; }
    int gameCount() const { return m_games->rowCount(); }
    bool cross() const { return m_cross; }
    void setCross(bool c);
    int section() const { return m_onSettings ? 0 : m_onMedia >= 0 ? 1 + m_onMedia : firstSystem() + m_systemIndex; }
    int firstSystem() const;
    bool onMedia() const { return m_onMedia >= 0; }
    int settingsRow() const { return m_settingsRow; }
    QVariantList settingsPages() const;
    Q_INVOKABLE void selectSection(int section);
    Q_INVOKABLE void activateSettingsRow(int row);
    int toolbarIndex() const { return m_toolbarIndex; }
    void resetLayout(); // what a layout may have set, before the next one is loaded
    bool menuOpen() const { return m_menuOpen; }
    QVariantList menuItems() const { return m_menuItems; }
    int menuIndex() const { return m_menuIndex; }
    QString toast() const { return m_toast; }
    bool dual() const { return m_dual; }
    void setDual(bool d);

    // up down left right accept back favorite menu pageUp pageDown prevSystem nextSystem systems
    Q_INVOKABLE void action(const QString &name);
    Q_INVOKABLE void selectSystem(int index);
    Q_INVOKABLE void openSystem(int index);
    Q_INVOKABLE void selectGame(int index);
    Q_INVOKABLE void launchGame(int index);
    Q_INVOKABLE void activateMenu(int index);
    // A menu entry's id, or: quick (short settings), power, list:favorites, list:recent, list:tools, bigger, smaller
    Q_INVOKABLE void run(const QString &id);
    Q_INVOKABLE void showToast(const QString &text);

    // start state for --view/--system/--game (screenshots, tests)
    void start(const QString &view, const QString &system, int game);
    void showGame(int id); // selects it in its own system's list
    void surprise();       // selects a random game: of the open list, or of all of them

signals:
    void viewChanged();
    void systemIndexChanged();
    void gameIndexChanged();
    void gameChanged();
    void layoutChanged();
    void sectionChanged();
    void sectionsChanged();
    void menuChanged();
    void toolbarIndexChanged();
    void toastChanged();
    void dualChanged();
    void swapScreensRequested();
    void restartRequested();

private:
    Nav();
    void sync();
    void setSystem(int index, bool keepView);
    void jumpGroup(int dir);
    void setGame(int index);
    void moveGame(int delta, bool wrap);
    void jumpLetter(int dir);
    void crossAction(const QString &name);
    void toggleFavorite();
    bool tileAction(const QString &name);
    bool pageAction(const QString &name);
    bool rowAction(const QString &name);
    void setToolbarIndex(int i);
    void openList(const QString &which);
    void openMenu();
    void closeMenu();
    void addMainEntries(const std::function<void(const char *, const QString &)> &add);
    void showPowerMenu(bool on);

    SystemModel *m_systems;
    GameModel *m_games;
    QString m_view = QStringLiteral("systems");
    int m_systemIndex = 0, m_gameIndex = 0;
    QString m_systemName; // the selected one, to find it again when the list changes
    int m_systemColumns = 1, m_gameColumns = 1, m_pageSize = 10;
    bool m_gameHorizontal = false;
    int m_tileRows = 0, m_pageRows = 0, m_toolbarIndex = -1;
    QStringList m_toolbar;
    bool m_toolbarBelow = false;
    bool m_cross = false, m_onSettings = false;
    int m_onMedia = -1; // the kind (Media.kinds) that is the section
    int m_settingsRow = 0;
    QHash<QString, QString> m_lastGame; // system -> game, by path
    QString m_gamePath; // the selected one: ids change with every scan
    bool m_menuOpen = false, m_powerMenu = false; // the menu shows its power entries
    QVariantList m_menuItems;
    int m_menuIndex = 0;
    QString m_toast;
    QTimer m_toastTimer;
    bool m_dual = false;
};
