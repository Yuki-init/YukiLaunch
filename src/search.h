#pragma once
// Search: finds games by name in every system, typed on an on-screen keyboard (pad, touch) or a real one. The keys
// are on the left, what matches on the right; Nav sends it the input while it is open, as it does Settings.
#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

class Search : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool open READ isOpen NOTIFY openChanged)
    Q_PROPERTY(QString query READ query NOTIFY resultsChanged)
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged) // name, systemName, cover, favorite
    Q_PROPERTY(int total READ total NOTIFY resultsChanged)              // matches, also those past the list's end
    Q_PROPERTY(int index READ index NOTIFY cursorChanged)               // the selected result
    Q_PROPERTY(int key READ key NOTIFY cursorChanged)                   // the selected key
    Q_PROPERTY(bool onResults READ onResults NOTIFY cursorChanged)      // which side has the selection
    Q_PROPERTY(QStringList keys READ keys CONSTANT)
    Q_PROPERTY(int pageSize MEMBER m_pageSize)

public:
    static constexpr int kColumns = 6, kMost = 100;

    static Search *instance();
    static Search *create(QQmlEngine *, QJSEngine *);

    bool isOpen() const { return m_open; }
    QString query() const { return m_query; }
    QVariantList results() const { return m_results; }
    int total() const { return m_total; }
    int index() const { return m_index; }
    int key() const { return m_key; }
    bool onResults() const { return m_onResults; }
    QStringList keys() const;

    void open();
    void close();
    void action(const QString &a);
    void typed(const QString &text);
    void keyboard(const QString &text); // typed on a real keyboard: confirm then goes to what matches
    Q_INVOKABLE void erase();
    Q_INVOKABLE void press(int key);
    Q_INVOKABLE void activate(int row);

    // Where a direction leads on keys six across, 36 of them and then a row of the others. -1: off to the right, or no direction.
    static int step(int key, int count, const QString &direction);

    // Ids of the games whose name has every word of the query, best first. Accents and case do not matter.
    static QList<int> find(const QString &query);

signals:
    void openChanged();
    void resultsChanged();
    void cursorChanged();

private:
    Search();
    void setQuery(const QString &q);
    void update();

    bool m_open = false, m_onResults = false, m_keyboard = false;
    QString m_query;
    QList<int> m_ids;
    QVariantList m_results;
    int m_total = 0, m_index = 0, m_key = 0, m_pageSize = 6;
};
