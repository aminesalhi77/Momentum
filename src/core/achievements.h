// src/core/achievements.h — 22 achievement trophies + one trophy per league.
#pragma once

#include "models.h"
#include "ranking.h"

#include <QHash>
#include <QSet>
#include <QStringList>

namespace mom {

enum class AchievementIcon : int {
    Footprint = 0, Dumbbell, Flame, Calendar, Weight, Sunrise, Moon, Star,
    House, Building, Compass, Phoenix, Scroll, Ruler, Bolt, Hourglass, Crown, Shield
};

struct AchievementDef {
    QString key;
    QString title;
    QString description;
    AchievementIcon icon;
    int xpBonus;
    int tier;          // 0 bronze-ish, 1 silver, 2 gold, 3 crystal: trophy material
};

struct AchievementContext {
    QVector<WorkoutSession> sessions;              // all sessions, sets included
    QHash<int, Exercise> exercisesById;
    StreakInfo streak;
    int questsCompleted = 0;
    int measurementsLogged = 0;
    double bodyweightKg = 75.0;
};

class Achievements {
public:
    static const QVector<AchievementDef> &all();
    static const AchievementDef *find(const QString &key);
    // Keys of every achievement whose condition is met by `ctx`.
    static QSet<QString> evaluate(const AchievementContext &ctx);

    static QString leagueTrophyKey(int leagueIndex);   // "league:bronze_3"
    static QString achievementTrophyKey(const QString &k) { return QStringLiteral("ach:") + k; }
};

} // namespace mom
