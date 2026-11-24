// src/services/rankingservice.h — snapshot building, rank decay, session finishing.
// All functions run on the DB worker thread (they take Database&).
#pragma once

#include "database.h"
#include "snapshot.h"

namespace mom {

class RankingService {
public:
    // Applies pending decay days, then builds the full snapshot for the dashboard.
    static RankSnapshot loadSnapshot(Database &db, int profileId, const QDate &today);
    static qint64 applyDecay(Database &db, Profile &p, const QDate &today, int *daysInactive = nullptr);
    static QVector<QuestStatus> questStatuses(Database &db, int profileId, const QDate &today,
                                              const QHash<int, Exercise> &exById);
};

class TrophyService {
public:
    // Unlocks league trophies up to the current league and any newly met achievements.
    // Achievement XP bonuses are booked in the ledger. Returns the newly unlocked keys.
    static QStringList evaluateAndUnlock(Database &db, int profileId, const QDate &today);
    static int totalTrophies();
};

class WorkoutPipeline {
public:
    static SessionResult finish(Database &db, int profileId, ActiveWorkout w, const QDateTime &now);
};

} // namespace mom
