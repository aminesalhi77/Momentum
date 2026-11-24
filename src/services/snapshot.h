// src/services/snapshot.h — immutable data handed from the DB worker to the UI thread.
#pragma once

#include "models.h"
#include "quests.h"
#include "ranking.h"

#include <QHash>
#include <QJsonObject>
#include <QMap>

namespace mom {

struct RankSnapshot {
    bool valid = false;
    Profile profile;
    qint64 rankXp = 0;
    int leagueIndex = 0;
    double progress = 0.0;
    qint64 xpToNext = 0;
    StreakInfo streak;
    int activeDays28 = 0;
    QMap<QDate, qint64> heat;                 // XP per day, last 53 weeks
    QVector<WorkoutSession> sessions;         // all sessions, sets included, oldest first
    QVector<QuestStatus> quests;              // 3 daily + 2 weekly
    QHash<QString, QDateTime> trophies;       // unlocked keys
    QStringList unseenTrophies;
    QVector<Measurement> measurements;
    QVector<Exercise> exercises;
    QHash<int, Exercise> exById;
    int questsClaimed = 0;
    bool hasDraft = false;
    qint64 decayLost = 0;                     // XP removed by decay on this load
    int daysInactive = 0;
    double totalVolumeKg = 0.0;
};

struct PlanItem {
    int exerciseId = -1;
    QString slug;
    int sets = 3;
    int reps = 10;
    double weightKg = 0.0;
};

// The in-progress workout. Serialised to the session_drafts table after every change.
struct ActiveWorkout {
    QString uuid;
    TrainingMode mode = TrainingMode::Gym;
    QDateTime startedAt;
    QVector<PlanItem> plan;
    QVector<SetEntry> done;
    int currentItem = 0;
    bool isValid() const { return !plan.isEmpty(); }
    QJsonObject toJson() const;
    static ActiveWorkout fromJson(const QJsonObject &o);
};

struct QuestReward {
    QString title;
    int xp = 0;
};

struct SessionResult {
    bool ok = false;
    QString error;
    WorkoutSession session;
    double baseScore = 0.0;
    double streakMult = 1.0;
    double consistency = 1.0;
    qint64 sessionXp = 0;
    qint64 bonusXp = 0;                       // quests + achievements
    qint64 oldXp = 0, newXp = 0;
    int oldLeague = 0, newLeague = 0;
    double oldProgress = 0, newProgress = 0;
    QVector<QuestReward> quests;
    QStringList newTrophies;                  // "league:…" / "ach:…"
    int streak = 0;
    MuscleMask worked = 0;
};

struct RankCardData {
    QString syncId;
    QString displayName;
    int leagueIndex = 0;
    qint64 rankXp = 0;
    int streak = 0;
    int bestStreak = 0;
    int trophies = 0;
    AvatarLook look;
    QDateTime updatedAt;
    QJsonObject toJson() const;
    static RankCardData fromJson(const QJsonObject &o);
};

} // namespace mom

Q_DECLARE_METATYPE(mom::RankSnapshot)
Q_DECLARE_METATYPE(mom::SessionResult)
