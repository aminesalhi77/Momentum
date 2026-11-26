// src/services/cloudservice.h — optional cloud account on Supabase (https://supabase.com).
//
//   sign in    : Google or Discord (OAuth with PKCE) or a Momentum account (e-mail + password)
//   backup     : the whole profile (.fitprofile JSON) to your account; restore on a new phone
//   friends    : your rank card is published online; add friends by their 8-letter friend code;
//                the leaderboard then shows them from any phone (SupabaseSyncBackend)
//
// The app works fully offline without it. The project URL and the public anon key come from the
// build (CMake MOMENTUM_SUPABASE_URL / MOMENTUM_SUPABASE_ANON_KEY, set from GitHub secrets) or
// from settings (cloud/url, cloud/key). Server side: supabase/schema.sql + docs/cloud-setup.md.
#pragma once

#include "syncservice.h"

#include <QDateTime>
#include <QObject>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;
class QTcpServer;

namespace mom {

class AppSettings;

struct CloudConfig {
    QString url, anonKey;
    bool valid() const { return !url.isEmpty() && !anonKey.isEmpty(); }
};

class CloudService : public QObject {
    Q_OBJECT
public:
    explicit CloudService(AppSettings *settings, QObject *parent = nullptr);
    ~CloudService() override;
    CloudConfig config() const;
    bool configured() const { return config().valid(); }

    bool signedIn() const;
    QString email() const;
    QString userId() const;
    QString friendCode() const;          // first 8 hex digits of the user id, upper case

    void signInWithProvider(const QString &provider);                       // "google" | "discord"
    void signInWithEmail(const QString &email, const QString &password, bool createAccount);
    void signOut();

    // Runs `then` with a valid access token (refreshing it first if it expired).
    void withFreshToken(std::function<void()> then);
    void backup(const QByteArray &fitprofileJson);
    void restoreLatest();
    void addFriend(const QString &code);

    // Backend for SyncService while signed in (blocking calls; runs on the thread pool).
    std::shared_ptr<ISyncBackend> syncBackend();

    static QString redirectUri();         // momentum://auth-callback on phones

public slots:
    // momentum://auth-callback?code=… (registered with QDesktopServices::setUrlHandler)
    void handleCallback(const QUrl &url);

signals:
    void signedInChanged(bool on);
    void message(const QString &text);    // user-facing result / error
    void restored(const QByteArray &fitprofileJson, const QDateTime &when);
    void friendAdded(const QString &name);

private:
    QNetworkReply *post(const QString &path, const QJsonObject &body, bool auth, const QByteArray &prefer = {});
    QNetworkReply *get(const QString &path);
    void acceptSession(const QJsonObject &o);

    QString errorText(QNetworkReply *r, const QByteArray &body) const;
    AppSettings *m_settings;
    QNetworkAccessManager *m_net;
    QTcpServer *m_loopback = nullptr;     // desktop OAuth: catches the redirect on 127.0.0.1
};

// Online friends + leaderboard through Supabase PostgREST (tables rank_cards, friendships).
class SupabaseSyncBackend : public ISyncBackend {
public:
    SupabaseSyncBackend(CloudConfig cfg, QString accessToken, QString userId, QString friendCode);
    QString name() const override { return QStringLiteral("Momentum cloud"); }
    QString location() const override { return m_cfg.url; }
    bool publish(const RankCardData &card, QString *error) override;
    QVector<RankCardData> fetchAll(QString *error) override;
private:
    QByteArray call(const QByteArray &verb, const QString &path, const QByteArray &body, QString *error, const QByteArray &prefer = {});
    CloudConfig m_cfg;
    QString m_token, m_userId, m_code;
};

} // namespace mom
