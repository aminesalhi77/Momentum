// src/services/cloudservice.cpp — see cloudservice.h
#include "cloudservice.h"

#include "appsettings.h"
#include "platform.h"

#include <QCryptographicHash>
#include <QDesktopServices>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrlQuery>

#ifndef MOMENTUM_SUPABASE_URL
#define MOMENTUM_SUPABASE_URL ""
#endif
#ifndef MOMENTUM_SUPABASE_ANON_KEY
#define MOMENTUM_SUPABASE_ANON_KEY ""
#endif

namespace mom {

namespace {
QString b64url(const QByteArray &b) { return QString::fromLatin1(b.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals)); }

QString randomVerifier()
{
    QByteArray b(48, Qt::Uninitialized);
    for (char &c : b) c = char(QRandomGenerator::system()->bounded(256));
    return b64url(b);
}

QJsonObject cardJson(const RankCardData &c, const QString &uid, const QString &code)
{
    return QJsonObject{{"user_id", uid}, {"friend_code", code}, {"display_name", c.displayName}, {"league", c.leagueIndex},
                       {"rank_xp", double(c.rankXp)}, {"streak", c.streak}, {"best_streak", c.bestStreak},
                       {"trophies", c.trophies}, {"look", c.look.toJson()}, {"updated_at", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}};
}
} // namespace

// ================================================================ CloudService

CloudService::CloudService(AppSettings *settings, QObject *parent)
    : QObject(parent), m_settings(settings), m_net(new QNetworkAccessManager(this))
{
    // Android delivers the VIEW intent for momentum:// links to this handler
    QDesktopServices::setUrlHandler(QStringLiteral("momentum"), this, "handleCallback");
}

CloudConfig CloudService::config() const
{
    CloudConfig c;
    c.url = m_settings->value(QStringLiteral("cloud/url"), QStringLiteral(MOMENTUM_SUPABASE_URL)).toString().trimmed();
    c.anonKey = m_settings->value(QStringLiteral("cloud/key"), QStringLiteral(MOMENTUM_SUPABASE_ANON_KEY)).toString().trimmed();
    while (c.url.endsWith(QLatin1Char('/'))) c.url.chop(1);
    return c;
}

CloudService::~CloudService() { QDesktopServices::unsetUrlHandler(QStringLiteral("momentum")); }

bool CloudService::signedIn() const { return !m_settings->value(QStringLiteral("cloud/refresh")).toString().isEmpty(); }
QString CloudService::email() const { return m_settings->value(QStringLiteral("cloud/email")).toString(); }
QString CloudService::userId() const { return m_settings->value(QStringLiteral("cloud/user")).toString(); }
QString CloudService::friendCode() const { return userId().remove(QLatin1Char('-')).left(8).toUpper(); }

QString CloudService::redirectUri() { return QStringLiteral("momentum://auth-callback"); }

QNetworkReply *CloudService::post(const QString &path, const QJsonObject &body, bool auth, const QByteArray &prefer)
{
    const CloudConfig cfg = config();
    QNetworkRequest rq(QUrl(cfg.url + path));
    rq.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/json"));
    rq.setRawHeader("apikey", cfg.anonKey.toUtf8());
    if (auth) rq.setRawHeader("Authorization", "Bearer " + m_settings->value(QStringLiteral("cloud/access")).toString().toUtf8());
    if (!prefer.isEmpty()) rq.setRawHeader("Prefer", prefer);
    return m_net->post(rq, QJsonDocument(body).toJson(QJsonDocument::Compact));
}

QNetworkReply *CloudService::get(const QString &path)
{
    const CloudConfig cfg = config();
    QNetworkRequest rq(QUrl(cfg.url + path));
    rq.setRawHeader("apikey", cfg.anonKey.toUtf8());
    rq.setRawHeader("Authorization", "Bearer " + m_settings->value(QStringLiteral("cloud/access")).toString().toUtf8());
    return m_net->get(rq);
}

QString CloudService::errorText(QNetworkReply *r, const QByteArray &body) const
{
    const QJsonObject o = QJsonDocument::fromJson(body).object();
    for (const char *k : {"error_description", "msg", "message", "error"})
        if (o.value(QLatin1String(k)).isString()) return o.value(QLatin1String(k)).toString();
    return r->errorString();
}

void CloudService::acceptSession(const QJsonObject &o)
{
    const QJsonObject user = o.value("user").toObject();
    m_settings->setValue(QStringLiteral("cloud/access"), o.value("access_token").toString());
    m_settings->setValue(QStringLiteral("cloud/refresh"), o.value("refresh_token").toString());
    m_settings->setValue(QStringLiteral("cloud/expires"), QDateTime::currentDateTimeUtc().addSecs(o.value("expires_in").toInt(3600) - 60));
    if (!user.isEmpty()) {
        m_settings->setValue(QStringLiteral("cloud/user"), user.value("id").toString());
        m_settings->setValue(QStringLiteral("cloud/email"), user.value("email").toString());
    }
    emit signedInChanged(true);
    emit message(tr("Signed in as %1").arg(email()));
}

void CloudService::withFreshToken(std::function<void()> then)
{
    if (!signedIn()) { emit message(tr("Sign in to your cloud account first.")); return; }
    if (m_settings->value(QStringLiteral("cloud/expires")).toDateTime() > QDateTime::currentDateTimeUtc()) { then(); return; }
    QNetworkReply *r = post(QStringLiteral("/auth/v1/token?grant_type=refresh_token"),
                            QJsonObject{{"refresh_token", m_settings->value(QStringLiteral("cloud/refresh")).toString()}}, false);
    connect(r, &QNetworkReply::finished, this, [this, r, then] {
        r->deleteLater();
        const QByteArray body = r->readAll();
        if (r->error() != QNetworkReply::NoError) {
            emit message(tr("Your cloud session ended: please sign in again (%1).").arg(errorText(r, body)));
            signOut();
            return;
        }
        const QJsonObject o = QJsonDocument::fromJson(body).object();
        m_settings->setValue(QStringLiteral("cloud/access"), o.value("access_token").toString());
        m_settings->setValue(QStringLiteral("cloud/refresh"), o.value("refresh_token").toString());
        m_settings->setValue(QStringLiteral("cloud/expires"), QDateTime::currentDateTimeUtc().addSecs(o.value("expires_in").toInt(3600) - 60));
        then();
    });
}

void CloudService::signInWithProvider(const QString &provider)
{
    if (!configured()) { emit message(tr("Cloud accounts aren't set up in this build yet.")); return; }
    const QString verifier = randomVerifier();
    m_settings->setValue(QStringLiteral("cloud/verifier"), verifier);
    QString redirect = redirectUri();
    if (!platform::isMobile()) {
        // desktop: a one-shot listener on 127.0.0.1 receives the browser's redirect
        delete m_loopback;
        m_loopback = new QTcpServer(this);
        m_loopback->listen(QHostAddress::LocalHost, 0);
        redirect = QStringLiteral("http://127.0.0.1:%1/auth-callback").arg(m_loopback->serverPort());
        connect(m_loopback, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *s = m_loopback->nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, this, [this, s] {
                const QList<QByteArray> line = s->readLine().split(' ');
                const QByteArray page = "<html><body style='font-family:sans-serif;background:#0b0b10;color:#fff;text-align:center;padding-top:80px'>"
                                        "<h2>Signed in to Momentum</h2><p>You can close this tab and return to the app.</p></body></html>";
                s->write("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nConnection: close\r\nContent-Length: "
                         + QByteArray::number(page.size()) + "\r\n\r\n" + page);
                s->disconnectFromHost();
                if (line.size() > 1) handleCallback(QUrl(QStringLiteral("http://127.0.0.1") + QString::fromUtf8(line[1])));
            });
        });
    }
    const QString challenge = b64url(QCryptographicHash::hash(verifier.toLatin1(), QCryptographicHash::Sha256));
    QUrl url(config().url + QStringLiteral("/auth/v1/authorize"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("provider"), provider);
    q.addQueryItem(QStringLiteral("redirect_to"), redirect);
    q.addQueryItem(QStringLiteral("code_challenge"), challenge);
    q.addQueryItem(QStringLiteral("code_challenge_method"), QStringLiteral("s256"));
    url.setQuery(q);
    QDesktopServices::openUrl(url);
    emit message(tr("Finish signing in in your browser."));
}

void CloudService::handleCallback(const QUrl &url)
{
    const QUrlQuery q(url);
    const QString code = q.queryItemValue(QStringLiteral("code"));
    if (code.isEmpty()) {
        const QString err = q.queryItemValue(QStringLiteral("error_description"), QUrl::FullyDecoded);
        if (!err.isEmpty()) emit message(tr("Sign-in failed: %1").arg(err));
        return;
    }
    QNetworkReply *r = post(QStringLiteral("/auth/v1/token?grant_type=pkce"),
                            QJsonObject{{"auth_code", code}, {"code_verifier", m_settings->value(QStringLiteral("cloud/verifier")).toString()}}, false);
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        const QByteArray body = r->readAll();
        if (r->error() != QNetworkReply::NoError) { emit message(tr("Sign-in failed: %1").arg(errorText(r, body))); return; }
        m_settings->setValue(QStringLiteral("cloud/verifier"), QString());
        acceptSession(QJsonDocument::fromJson(body).object());
    });
    if (m_loopback) { m_loopback->close(); m_loopback->deleteLater(); m_loopback = nullptr; }
}

void CloudService::signInWithEmail(const QString &email, const QString &password, bool createAccount)
{
    if (!configured()) { emit message(tr("Cloud accounts aren't set up in this build yet.")); return; }
    const QString path = createAccount ? QStringLiteral("/auth/v1/signup") : QStringLiteral("/auth/v1/token?grant_type=password");
    QNetworkReply *r = post(path, QJsonObject{{"email", email}, {"password", password}}, false);
    connect(r, &QNetworkReply::finished, this, [this, r, createAccount] {
        r->deleteLater();
        const QByteArray body = r->readAll();
        if (r->error() != QNetworkReply::NoError) { emit message(errorText(r, body)); return; }
        const QJsonObject o = QJsonDocument::fromJson(body).object();
        if (o.contains("access_token")) acceptSession(o);
        else if (createAccount) emit message(tr("Account created. Confirm the e-mail we sent you, then sign in."));
    });
}

void CloudService::signOut()
{
    for (const char *k : {"cloud/access", "cloud/refresh", "cloud/expires", "cloud/user", "cloud/email"})
        m_settings->setValue(QLatin1String(k), QString());
    emit signedInChanged(false);
}

void CloudService::backup(const QByteArray &json)
{
    withFreshToken([this, json] {
        QNetworkReply *r = post(QStringLiteral("/rest/v1/backups"),
                                QJsonObject{{"user_id", userId()}, {"payload", QJsonDocument::fromJson(json).object()}}, true);
        connect(r, &QNetworkReply::finished, this, [this, r] {
            r->deleteLater();
            const QByteArray body = r->readAll();
            emit message(r->error() == QNetworkReply::NoError ? tr("Backed up to your cloud account.") : tr("Backup failed: %1").arg(errorText(r, body)));
        });
    });
}

void CloudService::restoreLatest()
{
    withFreshToken([this] {
        QNetworkReply *r = get(QStringLiteral("/rest/v1/backups?select=payload,created_at&order=created_at.desc&limit=1"));
        connect(r, &QNetworkReply::finished, this, [this, r] {
            r->deleteLater();
            const QByteArray body = r->readAll();
            if (r->error() != QNetworkReply::NoError) { emit message(tr("Restore failed: %1").arg(errorText(r, body))); return; }
            const QJsonArray rows = QJsonDocument::fromJson(body).array();
            if (rows.isEmpty()) { emit message(tr("No cloud backup yet.")); return; }
            const QJsonObject row = rows.first().toObject();
            emit restored(QJsonDocument(row.value("payload").toObject()).toJson(),
                          QDateTime::fromString(row.value("created_at").toString(), Qt::ISODate));
        });
    });
}

void CloudService::addFriend(const QString &rawCode)
{
    const QString code = rawCode.trimmed().toUpper();
    if (code.size() != 8) { emit message(tr("A friend code has 8 letters and digits.")); return; }
    withFreshToken([this, code] {
        QNetworkReply *r = get(QStringLiteral("/rest/v1/rank_cards?select=user_id,display_name&friend_code=eq.%1").arg(code));
        connect(r, &QNetworkReply::finished, this, [this, r] {
            r->deleteLater();
            const QJsonArray rows = QJsonDocument::fromJson(r->readAll()).array();
            if (rows.isEmpty()) { emit message(tr("No one has that friend code yet.")); return; }
            const QJsonObject friendRow = rows.first().toObject();
            if (friendRow.value("user_id").toString() == userId()) { emit message(tr("That's your own code.")); return; }
            QNetworkReply *r2 = post(QStringLiteral("/rest/v1/friendships"),
                                     QJsonObject{{"user_id", userId()}, {"friend_id", friendRow.value("user_id").toString()}}, true,
                                     "resolution=ignore-duplicates");
            connect(r2, &QNetworkReply::finished, this, [this, r2, friendRow] {
                r2->deleteLater();
                const QByteArray body = r2->readAll();
                if (r2->error() != QNetworkReply::NoError) { emit message(errorText(r2, body)); return; }
                emit friendAdded(friendRow.value("display_name").toString());
            });
        });
    });
}

std::shared_ptr<ISyncBackend> CloudService::syncBackend()
{
    if (!configured() || !signedIn()) return {};
    return std::make_shared<SupabaseSyncBackend>(config(), m_settings->value(QStringLiteral("cloud/access")).toString(), userId(), friendCode());
}

// ================================================================ SupabaseSyncBackend

SupabaseSyncBackend::SupabaseSyncBackend(CloudConfig cfg, QString token, QString uid, QString code)
    : m_cfg(std::move(cfg)), m_token(std::move(token)), m_userId(std::move(uid)), m_code(std::move(code))
{
}

QByteArray SupabaseSyncBackend::call(const QByteArray &verb, const QString &path, const QByteArray &body, QString *error,
                                     const QByteArray &prefer)
{
    // runs on a pool thread: its own manager and a local event loop, 20 s timeout
    QNetworkAccessManager net;
    QNetworkRequest rq(QUrl(m_cfg.url + path));
    rq.setRawHeader("apikey", m_cfg.anonKey.toUtf8());
    rq.setRawHeader("Authorization", "Bearer " + m_token.toUtf8());
    rq.setHeader(QNetworkRequest::ContentTypeHeader, QByteArrayLiteral("application/json"));
    if (!prefer.isEmpty()) rq.setRawHeader("Prefer", prefer);
    QNetworkReply *r = net.sendCustomRequest(rq, verb, body);
    QEventLoop loop;
    QTimer::singleShot(20000, &loop, &QEventLoop::quit);
    QObject::connect(r, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();
    const QByteArray out = r->readAll();
    if (!r->isFinished() || r->error() != QNetworkReply::NoError) {
        if (error) *error = r->isFinished() ? r->errorString() : QStringLiteral("timeout");
        r->deleteLater();
        return {};
    }
    r->deleteLater();
    return out.isEmpty() ? QByteArrayLiteral("[]") : out;
}

bool SupabaseSyncBackend::publish(const RankCardData &card, QString *error)
{
    const QByteArray body = QJsonDocument(cardJson(card, m_userId, m_code)).toJson(QJsonDocument::Compact);
    QString err;
    call("POST", QStringLiteral("/rest/v1/rank_cards"), body, &err, "resolution=merge-duplicates");
    if (error) *error = err;
    return err.isEmpty();
}

QVector<RankCardData> SupabaseSyncBackend::fetchAll(QString *error)
{
    QVector<RankCardData> out;
    QString err;
    const QJsonArray links = QJsonDocument::fromJson(call("GET", QStringLiteral("/rest/v1/friendships?select=friend_id&user_id=eq.%1").arg(m_userId), {}, &err)).array();
    if (!err.isEmpty() || links.isEmpty()) { if (error) *error = err; return out; }
    QStringList ids;
    for (const QJsonValue &v : links) ids << v.toObject().value("friend_id").toString();
    const QJsonArray rows = QJsonDocument::fromJson(call("GET", QStringLiteral("/rest/v1/rank_cards?select=*&user_id=in.(%1)").arg(ids.join(',')), {}, &err)).array();
    for (const QJsonValue &v : rows) {
        const QJsonObject o = v.toObject();
        RankCardData c;
        c.syncId = o.value("user_id").toString();
        c.displayName = o.value("display_name").toString();
        c.leagueIndex = o.value("league").toInt();
        c.rankXp = qint64(o.value("rank_xp").toDouble());
        c.streak = o.value("streak").toInt();
        c.bestStreak = o.value("best_streak").toInt();
        c.trophies = o.value("trophies").toInt();
        c.look = AvatarLook::fromJson(o.value("look").toObject());
        c.updatedAt = QDateTime::fromString(o.value("updated_at").toString(), Qt::ISODate);
        out << c;
    }
    if (error) *error = err;
    return out;
}

} // namespace mom
