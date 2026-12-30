#pragma once
// Input: keyboard (any window) and gamepads (SDL3, no SDL window) become Nav actions, with key repeat for held
// directions. Touch and mouse are handled in QML. labels[action] says what to draw in the hint bar: the pad's own
// button letters (SDL knows A on the right on Nintendo-style pads, A at the bottom on Xbox-style ones; input/labels
// says so for pads SDL does not know) or key names. Confirm is on the button labelled A (input/confirm), or on the
// other one when the user swapped A and B (input/swap_ab, the menu's "Swap A and B").
#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

class Input : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantMap labels READ labels NOTIFY labelsChanged)
    Q_PROPERTY(bool gamepad READ gamepad NOTIFY labelsChanged)

public:
    static Input *instance();
    static Input *create(QQmlEngine *, QJSEngine *);

    void init();
    QVariantMap labels() const { return m_labels; }
    bool gamepad() const { return m_pads > 0; }
    bool swapAB() const;
    void setSwapAB(bool on);

signals:
    void labelsChanged();
    void action(const QString &name);

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override;

private:
    Input() = default;
    void poll();
    void press(const QString &a, bool repeatable);
    void release(const QString &a);
    void decide();
    void updateLabels();

    QTimer m_poll;
    QString m_held;      // the direction being repeated
    QElapsedTimer m_heldFor;
    qint64 m_nextRepeat = 0;
    int m_repeatDelay = 380; // ms before a held direction repeats (input/repeat)
    int m_repeatEvery = 70;
    int m_repeatFast = 35;   // after two seconds held
    int m_pads = 0;
    bool m_confirmEast = false;
    bool m_nintendo = false;
    bool m_padEast = false;  // SDL says the last pad has A on the right
    QString m_axisX, m_axisY; // directions held on the left stick
    bool m_lt = false, m_rt = false;
    QVariantMap m_labels;
};
