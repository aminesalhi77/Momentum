// src/services/appcontext.h — composition root. Owns the DB worker and the services, holds the
// signed-in profile and the latest RankSnapshot, and broadcasts changes to the pages.
#pragma once

#include "dbexecutor.h"
#include "snapshot.h"

#include <QFuture>
#include <QObject>
#include <memory>

namespace mom {

class AppSettings;
class SoundService;
class SyncService;

// Accounts: hashing runs on the worker, never on the UI thread.
class AccountService : public QObject {
    Q_OBJECT
public:
    explicit AccountService(DbExecutor *db, QObject *parent = nullptr);
    QFuture<QVector<Profile>> profiles();
    // Returns the new id, or -1 with `error` set (duplicate name, weak password…).
    QFuture<QPair<int, QString>> create(Profile p, const QString &password);
    QFuture<std::optional<Profile>> login(const QString &username, const QString &password);
    // App start without a login screen: the last used profile, or a fresh local profile when the
    // device has none. Password-protected profiles are only opened automatically when trustDevice
    // is set (phones); otherwise nullopt and the profile picker is shown.
    QFuture<std::optional<Profile>> startupProfile(const QString &lastUser, bool trustDevice);
    // Adds, changes or (empty password) removes the optional password of a profile.
    QFuture<QString> setPassword(int profileId, const QString &password);   // "" on success
    QFuture<bool> update(const Profile &p);
    QFuture<bool> remove(int profileId);
    QFuture<QString> exportProfile(int profileId, const QString &path);          // "" on success
    QFuture<QPair<int, QString>> importProfile(const QString &path, const QString &newPassword);
    static QString validateUsername(const QString &u);
    static QString validatePassword(const QString &pw);

private:
    DbExecutor *m_db;
};

// Live workout: plan, logged sets, crash-safe autosave, finish pipeline.
class WorkoutService : public QObject {
    Q_OBJECT
public:
    explicit WorkoutService(DbExecutor *db, QObject *parent = nullptr);
    void start(int profileId, const ActiveWorkout &w);
    void resume(int profileId, const ActiveWorkout &w);
    bool active() const { return m_active.isValid(); }
    const ActiveWorkout &current() const { return m_active; }
    ActiveWorkout &mutableCurrent() { return m_active; }
    void logSet(const SetEntry &s);
    void undoLastSet();
    void setCurrentItem(int i);
    void autosave();
    void discard();
    QFuture<SessionResult> finish();
    QFuture<ActiveWorkout> loadDraft(int profileId);

signals:
    void changed();

private:
    DbExecutor *m_db;
    int m_profileId = -1;
    ActiveWorkout m_active;
};

class AppContext : public QObject {
    Q_OBJECT
public:
    explicit AppContext(QObject *parent = nullptr);
    ~AppContext() override;

    DbExecutor &db() { return *m_db; }
    AccountService &accounts() { return *m_accounts; }
    WorkoutService &workouts() { return *m_workouts; }
    SyncService &sync() { return *m_sync; }
    class CloudService &cloud() { return *m_cloud; }
    // Points friend sync at the cloud while signed in, else at the local folder; then runs `then`.
    void refreshSyncBackend(std::function<void()> then = {});
    AppSettings &settings() { return *m_settings; }
    SoundService &sound() { return *m_sound; }

    QFuture<bool> open(const QString &dbPath);
    QString backupBeforeUpgrade(const QString &dbPath);   // path of the copy, or empty
    QString dataDir() const;

    int profileId() const { return m_snapshot.valid ? m_snapshot.profile.id : m_profileId; }
    const RankSnapshot &snapshot() const { return m_snapshot; }
    bool signedIn() const { return m_profileId >= 0; }

    void signIn(const Profile &p);
    void signOut();
    void refresh();                                   // reloads the snapshot asynchronously
    void saveProfile(const Profile &p);               // update + refresh
    void markTrophiesSeen();
    void publishCard();                               // pushes the rank card to the sync backend
    RankCardData card() const;

signals:
    void signedInChanged(bool signedIn);
    void snapshotChanged();
    void sessionFinished(const mom::SessionResult &r);
    void toast(const QString &message);

private:
    std::unique_ptr<DbExecutor> m_db;
    AccountService *m_accounts = nullptr;
    WorkoutService *m_workouts = nullptr;
    SyncService *m_sync = nullptr;
    class CloudService *m_cloud = nullptr;
    AppSettings *m_settings = nullptr;
    SoundService *m_sound = nullptr;
    int m_profileId = -1;
    RankSnapshot m_snapshot;
    quint64 m_refreshSerial = 0;
};

} // namespace mom
