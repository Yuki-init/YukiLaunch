#include "romm.h"
#include "config.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSysInfo>
#include <QUuid>

#define S(x) QStringLiteral(x)

static QString credentialsFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + S("/yukilaunch/romm.json");
}

Romm *Romm::instance()
{
    static Romm *r = new Romm;
    return r;
}

Romm::Romm()
{
    m_net.setAutoDeleteReplies(true);
    m_poll.setSingleShot(true);
    connect(&m_poll, &QTimer::timeout, this, &Romm::poll);
    load();
}

void Romm::load()
{
    QFile f(credentialsFile());
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        m_server = QUrl(o.value(S("server")).toString());
        m_token = o.value(S("token")).toString();
        m_tokenId = o.value(S("token_id")).toInt();
        m_deviceId = o.value(S("device")).toString();
    }
    if (m_server.isEmpty())
        m_token.clear();
    if (m_deviceId.isEmpty()) // RomM knows the device by it again when it is paired once more
        m_deviceId = QUuid::createUuid().toString(QUuid::WithoutBraces);
}

bool Romm::save() const
{
    const QString file = credentialsFile();
    QDir().mkpath(QFileInfo(file).absolutePath());
    QSaveFile f(file);
    if (!f.open(QIODevice::WriteOnly) || !f.setPermissions(QFile::ReadOwner | QFile::WriteOwner))
        return false;
    f.write(QJsonDocument(QJsonObject{{S("server"), m_server.toString()}, {S("token"), m_token},
                                      {S("token_id"), m_tokenId}, {S("device"), m_deviceId}}).toJson());
    return f.commit();
}

QString Romm::serverText() const
{
    const QString s = m_server.isEmpty() ? Config::instance()->value(S("romm/server")) : m_server.toString();
    return s.startsWith(u"https://") ? s.mid(8) : s;
}

QUrl Romm::url(const QString &path, const QUrlQuery &query) const
{
    QUrl u(m_server.toString() + path);
    if (!query.isEmpty())
        u.setQuery(query);
    return u;
}

QNetworkRequest Romm::request(const QUrl &url) const
{
    QNetworkRequest r(url);
    r.setTransferTimeout(20000); // without any data
    // a redirect to another address does not get the token
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    r.setHeader(QNetworkRequest::UserAgentHeader, S("YukiLaunch/" YUKI_VERSION));
    if (!m_token.isEmpty() && url.scheme() == m_server.scheme() && url.authority() == m_server.authority())
        r.setRawHeader("Authorization", "Bearer " + m_token.toLatin1());
    return r;
}

QString Romm::errorText(const QNetworkReply *r)
{
    const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 401)
        return S("RomM no longer knows this device. Connect it again.");
    if (status == 403)
        return S("Your RomM account may not do this.");
    if (status == 404)
        return S("RomM doesn't have this any more.");
    if (status == 429)
        return S("RomM asks to wait a minute. Try again then.");
    if (status >= 500)
        return S("RomM has a problem (error %1).").arg(status);
    switch (r->error()) {
    case QNetworkReply::NoError: return {};
    case QNetworkReply::HostNotFoundError: return S("There is no server with this address, or no network.");
    case QNetworkReply::ConnectionRefusedError: return S("The server is there, but RomM isn't answering.");
    case QNetworkReply::OperationCanceledError: // the transfer timeout
    case QNetworkReply::TimeoutError: return S("The server doesn't answer.");
    case QNetworkReply::SslHandshakeFailedError: return S("The server's certificate isn't trusted.");
    default: return S("Can't reach RomM: %1").arg(r->errorString());
    }
}

QNetworkReply *Romm::get(const QString &path, const QUrlQuery &query, QObject *context,
                         const std::function<void(const QJsonDocument &, const QString &, int)> &done)
{
    QNetworkReply *r = m_net.get(request(url(path, query)));
    connect(r, &QNetworkReply::finished, context, [this, r, done, token = m_token] {
        if (r->property("dropped").toBool())
            return;
        const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        QString error = errorText(r);
        QJsonParseError parsed;
        const QJsonDocument doc = QJsonDocument::fromJson(r->readAll(), &parsed);
        if (error.isEmpty() && parsed.error != QJsonParseError::NoError)
            error = S("RomM's answer makes no sense. Is something else in front of it?");
        if (status == 401 && token == m_token)
            rejected();
        done(doc, error, status);
    });
    return r;
}

void Romm::rejected()
{
    if (m_token.isEmpty())
        return;
    m_token.clear();
    m_tokenId = 0;
    save();
    emit pairedChanged();
}

QNetworkReply *Romm::post(const QString &path, const QJsonObject &body)
{
    QNetworkRequest q = request(url(path));
    q.setHeader(QNetworkRequest::ContentTypeHeader, S("application/json"));
    return m_net.post(q, QJsonDocument(body).toJson(QJsonDocument::Compact));
}

void Romm::cancel()
{
    if (m_reply) {
        QNetworkReply *r = m_reply;
        m_reply = nullptr;
        r->abort();
    }
    stopPairing();
}

void Romm::stopPairing()
{
    m_poll.stop();
    m_deviceCode.clear();
    if (m_userCode.isEmpty())
        return;
    m_userCode.clear();
    m_approve.clear();
    emit pairingChanged();
}

void Romm::unpair()
{
    if (m_token.isEmpty())
        return;
    if (m_tokenId > 0) // a token may always revoke itself
        m_net.deleteResource(request(url(S("/api/client-tokens/%1").arg(m_tokenId))));
    rejected();
}

void Romm::connectTo(const QString &typed)
{
    cancel();
    QString t = typed.trimmed();
    while (t.endsWith(u'/') && !t.endsWith(u"://"))
        t.chop(1);
    QList<QUrl> tries;
    if (t.contains(u"://"))
        tries << QUrl(t);
    else
        tries << QUrl(S("https://") + t) << QUrl(S("http://") + t);
    for (const QUrl &u : std::as_const(tries)) {
        if (!u.isValid() || u.host().isEmpty() || (u.scheme() != u"http" && u.scheme() != u"https")) {
            emit failed(S("That is not an address. It looks like romm.example.com or 192.168.1.20:8080."));
            return;
        }
    }
    tryServer(tries);
}

void Romm::tryServer(QList<QUrl> tries)
{
    const QUrl base = tries.takeFirst();
    static const QString path = S("/api/heartbeat");
    QNetworkRequest q(QUrl(base.toString() + path)); // no token: a redirect, as from http to https, is fine
    q.setTransferTimeout(8000);
    q.setHeader(QNetworkRequest::UserAgentHeader, S("YukiLaunch/" YUKI_VERSION));
    QNetworkReply *r = m_reply = m_net.get(q);
    // A certificate that is not trusted ends it: going on without encryption is for the user to choose, with http://
    connect(r, &QNetworkReply::sslErrors, r, [r] { r->setProperty("untrusted", true); });
    connect(r, &QNetworkReply::finished, this, [this, r, tries] {
        if (m_reply != r)
            return; // cancelled
        m_reply = nullptr;
        const QJsonObject o = QJsonDocument::fromJson(r->readAll()).object();
        const QString version = o.value(S("SYSTEM")).toObject().value(S("VERSION")).toString();
        if (!version.isEmpty()) {
            QString found = r->url().toString(QUrl::RemoveQuery | QUrl::RemoveFragment | QUrl::RemoveUserInfo);
            if (found.endsWith(path))
                found.chop(path.size());
            m_token.clear(); // the old server's
            m_tokenId = 0;
            m_server = QUrl(found);
            m_version = version;
            save();
            return startPairing();
        }
        if (!tries.isEmpty() && !r->property("untrusted").toBool())
            return tryServer(tries);
        const QString error = errorText(r);
        const bool answered = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() > 0;
        emit failed(answered || error.isEmpty() ? S("There is a server at this address, but it isn't RomM.") : error);
    });
}

void Romm::startPairing()
{
    QNetworkReply *r = m_reply = post(S("/api/auth/device/init"),
        {{S("client_device_identifier"), m_deviceId},
         {S("name"), S("YukiLaunch on ") + QSysInfo::machineHostName()},
         {S("client"), S("YukiLaunch")},
         {S("platform"), QSysInfo::prettyProductName().left(50)},
         {S("client_version"), S(YUKI_VERSION)},
         {S("requested_scopes"), QJsonArray{S("me.read"), S("platforms.read"), S("roms.read")}}});
    connect(r, &QNetworkReply::finished, this, [this, r] {
        if (m_reply != r)
            return;
        m_reply = nullptr;
        const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QJsonObject o = QJsonDocument::fromJson(r->readAll()).object();
        const QString code = o.value(S("user_code")).toString();
        m_deviceCode = o.value(S("device_code")).toString();
        if (code.isEmpty() || m_deviceCode.isEmpty()) {
            m_deviceCode.clear();
            const QString error = errorText(r);
            emit failed(status == 404 || status == 405 || error.isEmpty()
                            ? S("This is RomM %1. YukiLaunch needs 5.0 or newer.").arg(m_version) : error);
            return;
        }
        m_userCode = code.size() == 8 ? code.left(4) + u'-' + code.mid(4) : code;
        const QString path = o.value(S("verification_path_complete")).toString();
        m_approve = url(path.startsWith(u'/') ? path : S("/pair/device"));
        m_pollUntil = QDateTime::currentMSecsSinceEpoch() + o.value(S("expires_in")).toInt(600) * 1000LL;
        m_poll.setInterval(std::max(2, o.value(S("interval")).toInt(5)) * 1000 + 300); // too soon counts against us
        m_poll.start();
        emit pairingChanged();
    });
}

void Romm::poll()
{
    QNetworkReply *r = m_reply = post(S("/api/auth/device/token"), {{S("device_code"), m_deviceCode}});
    connect(r, &QNetworkReply::finished, this, [this, r] {
        if (m_reply != r)
            return;
        m_reply = nullptr;
        const QJsonObject o = QJsonDocument::fromJson(r->readAll()).object();
        const QString token = o.value(S("access_token")).toString();
        const QString detail = o.value(S("detail")).toString();
        if (!token.isEmpty()) {
            m_token = token;
            m_tokenId = o.value(S("id")).toInt();
            stopPairing();
            if (!save())
                qWarning("yukilaunch: couldn't save %s", qPrintable(credentialsFile()));
            emit pairedChanged();
            return;
        }
        if (detail == u"access_denied" || detail == u"expired_token" || QDateTime::currentMSecsSinceEpoch() > m_pollUntil) {
            stopPairing();
            emit failed(detail == u"access_denied" ? S("The request was turned down in RomM.")
                                                   : S("The code ran out. Try again for a new one."));
            return;
        }
        if (detail == u"slow_down")
            m_poll.setInterval(m_poll.interval() + 2000);
        m_poll.start(); // still waiting; a lost connection may come back too
    });
}
