// src/core/progression.h — progressive overload + warm-up / cool-down recommender.
#pragma once

#include "models.h"

namespace mom {

struct OverloadSuggestion {
    int reps = 0;
    double weightKg = 0;
    int sets = 3;
    QString reason;
};

struct Recommendation {
    QString slug;          // catalog exercise with an animated preview, may be empty
    QString text;
    int amount = 0;        // reps or seconds
    bool seconds = false;
};

class Progression {
public:
    // Rep range used for double progression, by goal.
    static QPair<int, int> repRange(Goal g, const Exercise &e);
    // `lastSets` = sets of this exercise from the most recent session that had it.
    static OverloadSuggestion suggest(const Exercise &e, const QVector<SetEntry> &lastSets, Goal goal);
    static QVector<Recommendation> warmup(MuscleMask worked);
    static QVector<Recommendation> cooldown(MuscleMask worked);
};

} // namespace mom
