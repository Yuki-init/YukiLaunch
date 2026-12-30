#pragma once
// Media: the Music, Videos and Photos folders. Browses one of them at a time: as a page over any layout (Start menu),
// or as a section of a layout that has them in place (Nav.cross). Music and videos go to Player; photos open here.
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

class Media : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList kinds READ kinds NOTIFY kindsChanged)  // those with something in them: id, label, icon
    Q_PROPERTY(bool open READ isOpen NOTIFY openChanged)           // the page
    Q_PROPERTY(QString kind READ kind NOTIFY rowsChanged)          // music, video or photo
    Q_PROPERTY(QString title READ title NOTIFY rowsChanged)        // the folder's name
    Q_PROPERTY(QVariantList rows READ rows NOTIFY rowsChanged)     // name, type (folder, file, shuffle), icon, picture, path
    Q_PROPERTY(int index READ index NOTIFY indexChanged)
    Q_PROPERTY(int columns MEMBER m_columns)                       // set by the page: photos are a grid
    Q_PROPERTY(int pageSize MEMBER m_pageSize)
    Q_PROPERTY(QString photo READ photo NOTIFY photoChanged)       // the one shown full screen, or empty
    Q_PROPERTY(int photoNumber READ photoNumber NOTIFY photoChanged)
    Q_PROPERTY(int photoCount READ photoCount NOTIFY photoChanged)
    Q_PROPERTY(bool slideshow READ slideshow NOTIFY photoChanged)
    Q_PROPERTY(int zoom READ zoom NOTIFY photoChanged)             // 1, 2 or 4 times
    Q_PROPERTY(double panX READ panX NOTIFY photoChanged)          // what is in the middle: 0 to 1
    Q_PROPERTY(double panY READ panY NOTIFY photoChanged)

public:
    static Media *instance();
    static Media *create(QQmlEngine *, QJSEngine *);

    static QString folder(const QString &kind); // the setting, or the user's Music, Videos, Pictures
    QVariantList kinds() const { return m_kinds; }
    QStringList kindIds() const;
    bool isOpen() const { return m_open; }
    QString kind() const { return m_kind; }
    QString title() const;
    QVariantList rows() const { return m_rows; }
    int index() const { return m_index; }
    QString photo() const { return m_photo < 0 ? QString() : m_photos.value(m_photo); }
    int photoNumber() const { return m_photo + 1; }
    int photoCount() const { return int(m_photos.size()); }
    bool slideshow() const { return m_slides.isActive(); }
    int zoom() const { return m_zoom; }
    double panX() const { return m_panX; }
    double panY() const { return m_panY; }

    void refreshKinds();               // looks again which kinds have files
    void browse(const QString &kind);  // shows a kind's rows without the page
    void openPage(const QString &kind);
    void close();
    void action(const QString &a);
    bool atTop() const { return m_dir == m_root; }
    Q_INVOKABLE void activate(int row);
    Q_INVOKABLE void select(int row);
    Q_INVOKABLE void closePhoto();
    Q_INVOKABLE void stepPhoto(int by);

signals:
    void kindsChanged();
    void openChanged();
    void rowsChanged();
    void indexChanged();
    void photoChanged();

private:
    Media();
    void list(const QString &dir, const QString &select = {});
    void up();
    void photoAction(const QString &a);

    QVariantList m_kinds, m_rows;
    bool m_open = false;
    QString m_kind, m_root, m_dir;
    int m_index = 0, m_columns = 1, m_pageSize = 6;
    QStringList m_photos;
    int m_photo = -1, m_zoom = 1;
    double m_panX = 0.5, m_panY = 0.5;
    QTimer m_slides;
};
