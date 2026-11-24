// src/core/training.cpp
#include "training.h"

#include <QCoreApplication>
#include <QHash>
#include <QMap>

#include <algorithm>
#include <cmath>

namespace mom {

namespace {
QString tr(const char *s) { return QCoreApplication::translate("Training", s); }

bool sameExercise(const SetEntry &s, const Exercise &e)
{
    return (e.id >= 0 && s.exerciseId == e.id) || (!e.slug.isEmpty() && s.exerciseSlug == e.slug);
}
} // namespace

double estimatedOneRepMax(double weightKg, int reps)
{
    if (weightKg <= 0 || reps <= 0) return 0.0;
    if (reps == 1) return weightKg;
    return weightKg * (1.0 + std::min(reps, 12) / 30.0);
}

ProgressMetric progressMetricFor(const Exercise &e)
{
    if (e.timed) return ProgressMetric::Seconds;
    if (e.weighted || e.defaultWeightKg > 0) return ProgressMetric::OneRepMax;
    return ProgressMetric::Reps;
}

QString progressMetricUnit(ProgressMetric m)
{
    switch (m) {
    case ProgressMetric::OneRepMax: return tr("kg (est. 1RM)");
    case ProgressMetric::Reps: return tr("reps");
    case ProgressMetric::Seconds: return tr("s");
    }
    return {};
}

ExerciseRecords exerciseRecords(const QVector<WorkoutSession> &sessions, const Exercise &e)
{
    ExerciseRecords r;
    const ProgressMetric metric = progressMetricFor(e);
    QMap<qint64, double> perDay;     // best value per training day
    for (const WorkoutSession &w : sessions) {
        double best = 0, volume = 0;
        bool any = false;
        for (const SetEntry &s : w.sets) {
            if (!sameExercise(s, e)) continue;
            any = true;
            const double e1 = estimatedOneRepMax(s.weightKg, s.reps);
            r.bestE1rm = std::max(r.bestE1rm, e1);
            r.bestWeight = std::max(r.bestWeight, s.weightKg);
            r.bestReps = std::max(r.bestReps, s.reps);
            volume += s.weightKg * s.reps;
            best = std::max(best, metric == ProgressMetric::OneRepMax ? e1 : double(s.reps));
        }
        if (!any) continue;
        ++r.sessions;
        r.bestSessionVolume = std::max(r.bestSessionVolume, volume);
        const QDate d = w.startedAt.date();
        if (!r.lastTrained.isValid() || d > r.lastTrained) r.lastTrained = d;
        perDay[d.toJulianDay()] = std::max(perDay.value(d.toJulianDay()), best);
    }
    for (auto it = perDay.begin(); it != perDay.end(); ++it) r.history << QPointF(double(it.key()), it.value());
    return r;
}

QVector<PersonalRecord> personalRecords(const QVector<WorkoutSession> &history, const WorkoutSession &session,
                                        const QHash<int, Exercise> &exercisesById)
{
    QVector<PersonalRecord> out;
    QVector<int> ids;
    for (const SetEntry &s : session.sets)
        if (!ids.contains(s.exerciseId)) ids << s.exerciseId;
    for (int id : ids) {
        const Exercise e = exercisesById.value(id);
        if (e.id < 0) continue;
        QVector<WorkoutSession> before;
        for (const WorkoutSession &w : history)
            if (w.uuid != session.uuid && w.startedAt < session.startedAt) before << w;
        const ExerciseRecords prev = exerciseRecords(before, e);
        if (prev.sessions == 0) continue;            // a first session sets a baseline, not a PR
        const ExerciseRecords now = exerciseRecords({session}, e);
        const ProgressMetric m = progressMetricFor(e);
        if (m == ProgressMetric::OneRepMax) {
            if (now.bestE1rm > prev.bestE1rm + 0.01) out << PersonalRecord{id, QStringLiteral("e1rm"), now.bestE1rm, prev.bestE1rm};
            else if (now.bestWeight > prev.bestWeight + 0.01) out << PersonalRecord{id, QStringLiteral("weight"), now.bestWeight, prev.bestWeight};
            if (now.bestSessionVolume > prev.bestSessionVolume + 0.01)
                out << PersonalRecord{id, QStringLiteral("volume"), now.bestSessionVolume, prev.bestSessionVolume};
        } else if (now.bestReps > prev.bestReps) {
            out << PersonalRecord{id, QStringLiteral("reps"), double(now.bestReps), double(prev.bestReps)};
        }
    }
    return out;
}

PlateLoad platesFor(double targetKg, double barKg, const QVector<double> &available)
{
    PlateLoad p;
    double side = std::max(0.0, (targetKg - barKg) / 2.0);
    QVector<double> plates = available;
    std::sort(plates.begin(), plates.end(), std::greater<double>());
    for (double pl : plates) {
        while (side + 1e-6 >= pl && p.perSide.size() < 12) {
            p.perSide << pl;
            side -= pl;
        }
    }
    p.remainder = side * 2.0;
    p.achieved = std::max(barKg, targetKg - p.remainder);
    return p;
}

bool usesBarbell(const Exercise &e)
{
    static const QStringList bar{QStringLiteral("barbell_squat"), QStringLiteral("deadlift"), QStringLiteral("bench_press"),
                                 QStringLiteral("overhead_press"), QStringLiteral("barbell_row"),
                                 QStringLiteral("romanian_deadlift")};
    return bar.contains(e.poseId) || bar.contains(e.slug);
}

const QVector<Program> &Programs::all()
{
    using I = ProgramItem;
    static const QVector<Program> programs = {
        {QStringLiteral("starter_full_body"), tr("Starter Full Body"), tr("Beginner"),
         tr("Three full-body sessions a week. Learn the big lifts with moderate volume."), 3,
         {{tr("Full body A"), {I{"barbell_squat", 3, 8}, I{"bench_press", 3, 8}, I{"barbell_row", 3, 10}, I{"plank", 3, 30}}},
          {tr("Full body B"), {I{"deadlift", 3, 5}, I{"overhead_press", 3, 8}, I{"chin_up", 3, 6}, I{"lunge", 2, 10}}}}},
        {QStringLiteral("strength_5x5"), tr("Strength 5×5"), tr("Intermediate"),
         tr("Heavy compound lifts, five sets of five, alternating two days. Add weight every session you complete."), 3,
         {{tr("Day A"), {I{"barbell_squat", 5, 5}, I{"bench_press", 5, 5}, I{"barbell_row", 5, 5}}},
          {tr("Day B"), {I{"barbell_squat", 5, 5}, I{"overhead_press", 5, 5}, I{"deadlift", 1, 5}}}}},
        {QStringLiteral("push_pull_legs"), tr("Push / Pull / Legs"), tr("Intermediate"),
         tr("A six-day split that trains every muscle twice a week. Run it three days a week for a lighter version."), 6,
         {{tr("Push"), {I{"bench_press", 4, 8}, I{"overhead_press", 3, 10}, I{"dip", 3, 10}, I{"lateral_raise", 3, 15}, I{"tricep_extension", 3, 12}}},
          {tr("Pull"), {I{"deadlift", 3, 5}, I{"pull_up", 4, 8}, I{"barbell_row", 3, 10}, I{"face_pull", 3, 15}, I{"bicep_curl", 3, 12}}},
          {tr("Legs"), {I{"barbell_squat", 4, 8}, I{"romanian_deadlift", 3, 10}, I{"leg_press", 3, 12}, I{"leg_curl", 3, 12}, I{"calf_raise", 4, 15}}}}},
        {QStringLiteral("home_bodyweight"), tr("Home Bodyweight"), tr("All levels"),
         tr("No equipment needed. Four short sessions mixing strength circuits and conditioning."), 4,
         {{tr("Upper + core"), {I{"push_up", 4, 12}, I{"dip", 3, 10}, I{"plank", 3, 45}, I{"mountain_climber", 3, 30}}, TrainingMode::Home},
          {tr("Legs + glutes"), {I{"bodyweight_squat", 4, 20}, I{"lunge", 3, 12}, I{"glute_bridge", 3, 15}, I{"calf_raise", 3, 20}}, TrainingMode::Home},
          {tr("Conditioning"), {I{"burpee", 4, 10}, I{"jumping_jack", 3, 40}, I{"jump_rope", 3, 60}, I{"mountain_climber", 3, 30}}, TrainingMode::Home},
          {tr("Mobility + core"), {I{"cat_cow", 2, 10}, I{"toe_touch", 2, 10}, I{"arm_circles", 2, 20}, I{"plank", 3, 40}}, TrainingMode::Home}}},
    };
    return programs;
}

const Program *Programs::find(const QString &key)
{
    for (const Program &p : all())
        if (p.key == key) return &p;
    return nullptr;
}

} // namespace mom
