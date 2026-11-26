// src/core/ranking.h — XP formula, multipliers, streaks with freeze tokens, rank decay.
//
//   exerciseScore = reps × sets × weight_kg_equivalent × difficultyMultiplier × formBonus
//   sessionXP     = round(Σ exerciseScore × streakMultiplier × consistencyBonus × kXpScale)
//   rankXP        = Σ ledger (sessions + quests + achievement bonuses − decay)
//
// Sets are stored one row each, so `sets` = 1 per row and the sum runs over rows.
#pragma once

#include "models.h"

#include <QDate>
#include <QVector>

namespace mom {

struct DifficultyRow {
    ExerciseCategory category;
    double multiplier;
    const char *rationale;
};

class RankingEngine {
public:
    static constexpr double kXpScale = 0.1;           // 1 XP per 10 kg·reps of equivalent work
    static constexpr int kStreakCap = 30;             // streak bonus stops growing after 30 days
    static constexpr double kStreakStep = 0.01;       // +1 % per streak day → max ×1.30
    static constexpr int kConsistencyWindow = 28;     // days
    static constexpr int kConsistencyTargetDays = 16; // 4 days/week
    static constexpr double kConsistencyMax = 0.25;   // max ×1.25
    static constexpr int kDecayGraceDays = 14;        // no decay for 14 inactive days
    static constexpr int kDecayShieldDays = 3;        // first 3 decay days can't demote you
    static constexpr int kDecayMaxDays = 60;          // decay stops after 60 days (≈ −26 %)
    static constexpr double kDecayRate = 0.005;       // 0.5 % of rank XP per day
    static constexpr int kStartFreezeTokens = 1;
    static constexpr int kMaxFreezeTokens = 3;
    static constexpr int kFreezeEveryDays = 7;        // +1 token every 7-day milestone

    static const QVector<DifficultyRow> &difficultyTable();
    static double categoryMultiplier(ExerciseCategory c);
    static double difficultyMultiplier(const Exercise &e);
    static double formBonus(int formScore);           // 0 (unrated) → 1.0, 1..5 → 0.8..1.2

    // Load moved per rep. Weighted: plate weight + bodyweight × factor (pull-ups, dips…).
    // Timed exercises: per-second load = bodyweight × factor.
    static double weightEquivalentKg(const Exercise &e, double weightKg, double bodyweightKg);
    static double exerciseScore(const Exercise &e, int reps, int sets, double weightKg,
                                int formScore, double bodyweightKg);

    static double streakMultiplier(int streakDays);
    static double consistencyBonus(int activeDaysInWindow);
    static qint64 sessionXp(double sumExerciseScores, int streakDays, int activeDaysInWindow);

    // Decay for one day, given days of inactivity on that day and the league floor.
    static qint64 decayForDay(qint64 rankXp, int inactiveDays);

    struct DecayResult {
        qint64 newXp = 0;
        qint64 lost = 0;
        int daysApplied = 0;
    };
    // Applies every not-yet-processed decay day in (checkedThrough, today].
    static DecayResult applyDecay(qint64 rankXp, const QDate &lastActive,
                                  const QDate &checkedThrough, const QDate &today);
};

struct StreakInfo {
    int current = 0;             // consecutive active days (freezes keep it alive)
    int best = 0;
    int freezeTokens = 0;        // available now
    int freezesUsed = 0;
    bool activeToday = false;
    QDate lastActive;
    int daysToNextToken = 7;
};

// Pure function of the set of active days, so it can never drift out of sync.
StreakInfo computeStreak(QVector<QDate> activeDays, const QDate &today);

int activeDaysInWindow(const QVector<QDate> &activeDays, const QDate &today, int window);

// Days a freeze token covered (same rules as computeStreak), for the streak calendar.
QVector<QDate> frozenDays(QVector<QDate> activeDays, const QDate &today);

} // namespace mom
