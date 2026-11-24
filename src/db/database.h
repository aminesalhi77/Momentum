// src/db/database.h — synchronous SQLite access. One instance per thread
// (QSqlDatabase connections are thread-bound); the app owns one on DbExecutor's worker.
#pragma once

#include "models.h"

#include <QDate>
#include <QHash>
#include <QMap>
#include <QSet>
#include <QSqlDatabase>
#include <optional>

namespace mom {

class Database {
public:
    static constexpr int kSchemaVersion = 1;

    explicit Database(const QString &connectionName = QStringLiteral("momentum"));
    ~Database();
    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    bool open(const QString &path, QString *error = nullptr);   // ":memory:" for tests
    void close();
    bool isOpen() const;
    QString lastError() const { return m_lastError; }
    int schemaVersion();

    // profiles ---------------------------------------------------------------
    QVector<Profile> profiles();
    std::optional<Profile> profile(int id);
    std::optional<Profile> profileByUsername(const QString &username);
    int createProfile(Profile p);                 // id or -1
    bool updateProfile(const Profile &p);
    bool deleteProfile(int id);

    // exercises --------------------------------------------------------------
    bool syncCatalog(const QVector<Exercise> &builtins);
    QVector<Exercise> exercises();
    QHash<int, Exercise> exercisesById();
    bool upsertCustomExercise(Exercise &e);

    // sessions ---------------------------------------------------------------
    int insertSession(WorkoutSession &s);         // inserts sets too; returns id or -1
    QVector<WorkoutSession> sessions(int profileId, const QDate &from = {}, const QDate &to = {},
                                     bool withSets = true);
    bool deleteSession(int sessionId);
    QVector<QDate> activeDays(int profileId);
    QVector<SetEntry> lastSetsFor(int profileId, int exerciseId);
    QMap<QDate, qint64> xpByDay(int profileId, const QDate &from);

    // XP ledger --------------------------------------------------------------
    bool addXp(int profileId, qint64 delta, const QString &reason, const QString &ref = {},
               const QDateTime &at = QDateTime::currentDateTime());
    qint64 rankXp(int profileId);
    QVector<XpLedgerEntry> ledger(int profileId, int limit = 200);

    // measurements -----------------------------------------------------------
    bool upsertMeasurement(int profileId, const Measurement &m);
    QVector<Measurement> measurements(int profileId);
    bool deleteMeasurement(int id);

    // trophies ---------------------------------------------------------------
    QHash<QString, QDateTime> trophies(int profileId);
    bool unlockTrophy(int profileId, const QString &key, const QDateTime &at);
    QStringList unseenTrophies(int profileId);
    bool markTrophiesSeen(int profileId);

    // quests -----------------------------------------------------------------
    QSet<QString> questClaims(int profileId, const QDate &periodStart);
    int questClaimCount(int profileId);
    bool claimQuest(int profileId, const QString &key, const QDate &periodStart, int xp);

    // friends ----------------------------------------------------------------
    QVector<FriendEntry> friends(int profileId);
    bool upsertFriend(int profileId, const FriendEntry &f);
    bool removeFriend(int profileId, const QString &syncId);

    // crash-safe autosave of the in-progress session ---------------------------
    bool saveDraft(int profileId, const QByteArray &json);
    QByteArray draft(int profileId);
    bool clearDraft(int profileId);

    static QString iso(const QDateTime &dt);
    static QDateTime fromIso(const QString &s);

private:
    bool exec(const QString &sql);
    bool runSchema();
    Profile readProfile(const class QSqlQuery &q);

    QString m_connection;
    QString m_lastError;
};

} // namespace mom
