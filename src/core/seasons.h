// src/core/seasons.h — 8-week seasons on top of the permanent league ladder.
//
// Your league never resets. Each season you also climb four season tiers with the XP you earn
// in it (Rookie → Contender → Challenger → Champion). Reaching Challenger or Champion in any
// season unlocks an exclusive portrait reward for good.
#pragma once

#include "models.h"

#include <QDate>
#include <QString>

namespace mom {

struct SeasonInfo {
    int number = 1;               // Season 1 started Monday 5 January 2026
    QDate start, end;             // end = last day of the season
    int daysLeft = 0;
    qint64 xp = 0;                // session XP earned inside this season
    int tier = 0;                 // 0 Rookie … 3 Champion
    qint64 tierFloor = 0, nextTierAt = 0;   // nextTierAt = 0 at the top tier
};

class Seasons {
public:
    static constexpr int kWeeks = 8;
    static SeasonInfo current(const QVector<WorkoutSession> &sessions, const QDate &today = QDate::currentDate());
    static int numberFor(const QDate &d);
    static QDate startOf(int number);
    static QString tierName(int tier);
    static qint64 tierThreshold(int tier);     // season XP needed for the tier
    // Portrait reward bits (AvatarLook::seasonRewards): 1 = Challenger, 2 = Champion.
    static int rewardBitsFor(int tier);
};

} // namespace mom
