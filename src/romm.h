#pragma once
// Romm: the connection to a RomM server (https://romm.app), the user's own game library. Finds the server, pairs this
// device (RomM's device flow: a short code that is approved in RomM's web page, so no password is typed here) and makes
// the signed requests. The token is kept in ~/.local/share/yukilaunch/romm.json, readable by the user alone, and only
// goes to the server that gave it.
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <functional>

class QNetworkReply;

class Romm : public QObject
{
    Q_OBJECT
public:
    static Romm *instance();

    bool paired() const { return !m_token.isEmpty(); }
    QUrl server() const { return m_server; }
    // As shown and typed: without https://, which is what is tried first
    QString serverText() const;
    QString version() const { return m_version; }

    // Looks for RomM at what the user typed. Without http:// or https:// it tries https first. Then pairs.
    void connectTo(const QString &typed);
    void cancel(); // looking or pairing
    void unpair(); // also tells the server

    QString userCode() const { return m_userCode; } // ABCD-EFGH; empty: not pairing
    QUrl approveUrl() const { return m_approve; }

    QUrl url(const QString &path, const QUrlQuery &query = {}) const;
    QNetworkRequest request(const QUrl &url) const; // with the token, if the address is the server's
    // Fetches JSON. The error is empty on success. Not called when context is gone.
    QNetworkReply *get(const QString &path, const QUrlQuery &query, QObject *context,
                       const std::function<void(const QJsonDocument &, const QString &error, int status)> &done);
    static QString errorText(const QNetworkReply *r);
    // The answer was 401: the token was revoked in RomM, or it ran out.
    void rejected();

signals:
    void pairingChanged();              // userCode
    void pairedChanged();
    void failed(const QString &error);  // connectTo: not found, too old, denied, ran out

private:
    Romm();
    void load();
    bool save() const;
    void tryServer(QList<QUrl> candidates);
    void startPairing();
    void poll();
    void stopPairing();
    QNetworkReply *post(const QString &path, const QJsonObject &body);

    QNetworkAccessManager m_net;
    QNetworkReply *m_reply = nullptr; // looking for the server, or pairing
    QUrl m_server, m_approve;
    QString m_token, m_version, m_userCode, m_deviceCode, m_deviceId;
    int m_tokenId = 0;
    QTimer m_poll;
    qint64 m_pollUntil = 0;
};
