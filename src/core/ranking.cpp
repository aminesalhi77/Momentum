// src/core/ranking.cpp
#include "ranking.h"
#include "leagues.h"

#include <QSet>
#include <algorithm>
#include <cmath>

namespace mom {

const QVector<DifficultyRow> &RankingEngine::difficultyTable()
{
    static const QVector<DifficultyRow> rows = {
        {ExerciseCategory::Compound,   1.50, "multi-joint, heaviest systemic load"},
        {ExerciseCategory::Isolation,  1.00, "single joint baseline"},
        {ExerciseCategory::Bodyweight, 1.20, "load is body mass, harder to scale"},
        {ExerciseCategory::Cardio,     0.80, "high reps, low load per rep"},
        {ExerciseCategory::Mobility,   0.60, "recovery work, still rewarded"},
    };
    return rows;
}

double RankingEngine::categoryMultiplier(ExerciseCategory c)
{
    for (const auto &r : difficultyTable())
        if (r.category == c) return r.multiplier;
    return 1.0;
}

double RankingEngine::difficultyMultiplier(const Exercise &e)
{
    return e.difficultyOverride > 0.0 ? e.difficultyOverride : categoryMultiplier(e.category);
}

double RankingEngine::formBonus(int formScore)
{
    if (formScore <= 0) return 1.0;
    return 0.8 + 0.1 * (qBound(1, formScore, 5) - 1);
}

double RankingEngine::weightEquivalentKg(const Exercise &e, double weightKg, double bodyweightKg)
{
    const double bw = bodyweightKg > 0 ? bodyweightKg : 75.0;
    return qMax(0.0, weightKg) + bw * e.bodyweightFactor;
}

double RankingEngine::exerciseScore(const Exercise &e, int reps, int sets, double weightKg,
                                    int formScore, double bodyweightKg)
{
    if (reps <= 0 || sets <= 0) return 0.0;
    return double(reps) * double(sets) * weightEquivalentKg(e, weightKg, bodyweightKg)
           * difficultyMultiplier(e) * formBonus(formScore);
}

double RankingEngine::streakMultiplier(int streakDays)
{
    return 1.0 + kStreakStep * qBound(0, streakDays, kStreakCap);
}

double RankingEngine::consistencyBonus(int activeDays)
{
    const double ratio = qMin(1.0, double(qMax(0, activeDays)) / kConsistencyTargetDays);
    return 1.0 + kConsistencyMax * ratio;
}

qint64 RankingEngine::sessionXp(double sum, int streakDays, int activeDays)
{
    return qint64(std::llround(sum * streakMultiplier(streakDays) * consistencyBonus(activeDays)
                               * kXpScale));
}

qint64 RankingEngine::decayForDay(qint64 rankXp, int inactiveDays)
{
    if (inactiveDays <= kDecayGraceDays) return 0;
    if (inactiveDays > kDecayGraceDays + kDecayMaxDays) return 0;
    qint64 loss = qint64(std::floor(double(rankXp) * kDecayRate));
    if (inactiveDays <= kDecayGraceDays + kDecayShieldDays) {
        // Demotion shield: can't drop below the floor of the current league.
        const qint64 floorXp = Leagues::thresholdFor(Leagues::indexForXp(rankXp));
        loss = qMin(loss, rankXp - floorXp);
    }
    return qMax<qint64>(0, loss);
}

RankingEngine::DecayResult RankingEngine::applyDecay(qint64 rankXp, const QDate &lastActive,
                                                     const QDate &checkedThrough,
                                                     const QDate &today)
{
    DecayResult r;
    r.newXp = rankXp;
    if (!lastActive.isValid() || !today.isValid() || today <= lastActive) return r;
    QDate d = checkedThrough.isValid() ? checkedThrough.addDays(1) : lastActive.addDays(1);
    if (d <= lastActive) d = lastActive.addDays(1);
    for (; d <= today; d = d.addDays(1)) {
        const int inactive = int(lastActive.daysTo(d));
        const qint64 loss = decayForDay(r.newXp, inactive);
        if (loss > 0) {
            r.newXp -= loss;
            r.lost += loss;
            ++r.daysApplied;
        }
    }
    return r;
}

QVector<QDate> frozenDays(QVector<QDate> days, const QDate &today)
{
    QVector<QDate> out;
    int tokens = RankingEngine::kStartFreezeTokens;
    days.erase(std::remove_if(days.begin(), days.end(), [&](const QDate &d) { return !d.isValid() || d > today; }), days.end());
    std::sort(days.begin(), days.end());
    days.erase(std::unique(days.begin(), days.end()), days.end());
    QDate prev;
    int streak = 0;
    for (const QDate &d : days) {
        if (!prev.isValid()) {
            streak = 1;
        } else {
            const int gap = int(prev.daysTo(d)) - 1;
            if (gap <= 0) {
                ++streak;
            } else if (gap <= tokens) {
                tokens -= gap;
                for (int k = 1; k <= gap; ++k) out << prev.addDays(k);
                ++streak;
            } else {
                streak = 1;
            }
        }
        if (streak > 0 && streak % RankingEngine::kFreezeEveryDays == 0)
            tokens = qMin(tokens + 1, RankingEngine::kMaxFreezeTokens);
        prev = d;
    }
    if (prev.isValid()) {
        const int missed = int(prev.daysTo(today)) - 1;
        if (missed > 0 && missed <= tokens)
            for (int k = 1; k <= missed; ++k) out << prev.addDays(k);
    }
    return out;
}

StreakInfo computeStreak(QVector<QDate> days, const QDate &today)
{
    StreakInfo s;
    s.freezeTokens = RankingEngine::kStartFreezeTokens;
    days.erase(std::remove_if(days.begin(), days.end(),
                              [&](const QDate &d) { return !d.isValid() || d > today; }),
               days.end());
    std::sort(days.begin(), days.end());
    days.erase(std::unique(days.begin(), days.end()), days.end());

    QDate prev;
    int streak = 0;
    for (const QDate &d : days) {
        if (!prev.isValid()) {
            streak = 1;
        } else {
            const int gap = int(prev.daysTo(d)) - 1;
            if (gap <= 0) {
                ++streak;
            } else if (gap <= s.freezeTokens) {
                s.freezeTokens -= gap;
                s.freezesUsed += gap;
                ++streak;
            } else {
                streak = 1;
            }
        }
        if (streak > 0 && streak % RankingEngine::kFreezeEveryDays == 0)
            s.freezeTokens = qMin(s.freezeTokens + 1, RankingEngine::kMaxFreezeTokens);
        s.best = qMax(s.best, streak);
        prev = d;
    }

    if (prev.isValid()) {
        s.lastActive = prev;
        s.activeToday = (prev == today);
        const int missed = int(prev.daysTo(today)) - 1;   // today itself is still open
        if (missed > 0) {
            if (missed <= s.freezeTokens) {
                s.freezeTokens -= missed;
                s.freezesUsed += missed;
            } else {
                streak = 0;
            }
        }
    }
    s.current = streak;
    s.daysToNextToken = RankingEngine::kFreezeEveryDays - (streak % RankingEngine::kFreezeEveryDays);
    return s;
}

int activeDaysInWindow(const QVector<QDate> &days, const QDate &today, int window)
{
    QSet<qint64> seen;
    const QDate from = today.addDays(-(window - 1));
    for (const QDate &d : days)
        if (d.isValid() && d >= from && d <= today) seen.insert(d.toJulianDay());
    return int(seen.size());
}

} // namespace mom
