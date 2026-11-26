// src/core/seasons.cpp — see seasons.h
#include "seasons.h"

#include <QCoreApplication>

namespace mom {

namespace {
const QDate kEpoch(2026, 1, 5);   // a Monday
const qint64 kTiers[] = {0, 1500, 4500, 9000};
}

int Seasons::numberFor(const QDate &d)
{
    const qint64 days = kEpoch.daysTo(d);
    if (days < 0) return 1;
    return int(days / (kWeeks * 7)) + 1;
}

QDate Seasons::startOf(int number) { return kEpoch.addDays(qint64(qMax(1, number) - 1) * kWeeks * 7); }

QString Seasons::tierName(int tier)
{
    static const char *names[] = {QT_TRANSLATE_NOOP("Seasons", "Rookie"), QT_TRANSLATE_NOOP("Seasons", "Contender"),
                                  QT_TRANSLATE_NOOP("Seasons", "Challenger"), QT_TRANSLATE_NOOP("Seasons", "Champion")};
    return QCoreApplication::translate("Seasons", names[qBound(0, tier, 3)]);
}

qint64 Seasons::tierThreshold(int tier) { return kTiers[qBound(0, tier, 3)]; }

int Seasons::rewardBitsFor(int tier) { return (tier >= 2 ? 1 : 0) | (tier >= 3 ? 2 : 0); }

SeasonInfo Seasons::current(const QVector<WorkoutSession> &sessions, const QDate &today)
{
    SeasonInfo s;
    s.number = numberFor(today);
    s.start = startOf(s.number);
    s.end = s.start.addDays(kWeeks * 7 - 1);
    s.daysLeft = int(today.daysTo(s.end)) + 1;
    for (const WorkoutSession &w : sessions) {
        const QDate d = w.startedAt.date();
        if (d >= s.start && d <= s.end) s.xp += w.xp;
    }
    for (int t = 3; t >= 0; --t)
        if (s.xp >= kTiers[t]) { s.tier = t; break; }
    s.tierFloor = kTiers[s.tier];
    s.nextTierAt = s.tier < 3 ? kTiers[s.tier + 1] : 0;
    return s;
}

} // namespace mom
