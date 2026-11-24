// src/core/quests.h — daily (3) and weekly (2) quests, picked deterministically per profile.
#pragma once

#include "models.h"

#include <QHash>

namespace mom {

enum class QuestMetric : int {
    ExerciseReps,     // param = slug
    ExerciseSeconds,  // param = slug (timed)
    VolumeKg,
    Sets,
    Sessions,
    ActiveDays,
    PerfectFormSets,
    ModeSessions,     // param = "home"/"gym"
    RegionSets        // param = "legs" / "push" / "pull" / "core"
};

struct QuestDef {
    QString key;
    QString title;
    QuestMetric metric;
    QString param;
    double target;
    int xpReward;
    bool weekly;
};

struct QuestStatus {
    QuestDef def;
    QDate periodStart;
    double progress = 0;
    bool completed = false;   // reward already granted
    double fraction() const { return def.target > 0 ? qMin(1.0, progress / def.target) : 0.0; }
};

class Quests {
public:
    static QVector<QuestDef> dailyPool();
    static QVector<QuestDef> weeklyPool();
    static QVector<QuestDef> dailyFor(const QDate &day, int profileId);
    static QVector<QuestDef> weeklyFor(const QDate &anyDayInWeek, int profileId);
    static QDate weekStart(const QDate &d);
    static double evaluate(const QuestDef &q, const QVector<WorkoutSession> &sessionsInPeriod,
                           const QHash<int, Exercise> &exercisesById);
};

} // namespace mom
