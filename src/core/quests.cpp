// src/core/quests.cpp
#include "quests.h"

#include <QCoreApplication>
#include <QSet>

namespace mom {

namespace {
QString tr(const char *s) { return QCoreApplication::translate("Quests", s); }

// Small deterministic hash so every profile gets its own (stable) rotation.
quint32 mix(quint32 a, quint32 b)
{
    quint32 h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u + (a << 6) + (a >> 2));
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12;
    return h;
}

QVector<QuestDef> pick(QVector<QuestDef> pool, int count, quint32 seed)
{
    QVector<QuestDef> out;
    while (out.size() < count && !pool.isEmpty()) {
        seed = mix(seed, quint32(out.size() + 17));
        out.push_back(pool.takeAt(int(seed % quint32(pool.size()))));
    }
    return out;
}
} // namespace

QVector<QuestDef> Quests::dailyPool()
{
    return {
        {"d_pushups50", tr("Do 50 push-ups"), QuestMetric::ExerciseReps, "push_up", 50, 120, false},
        {"d_volume2t", tr("Lift 2,000 kg in total"), QuestMetric::VolumeKg, {}, 2000, 150, false},
        {"d_sets15", tr("Complete 15 sets"), QuestMetric::Sets, {}, 15, 120, false},
        {"d_legs", tr("Do 6 sets for legs"), QuestMetric::RegionSets, "legs", 6, 110, false},
        {"d_pull", tr("Do 6 pulling sets"), QuestMetric::RegionSets, "pull", 6, 110, false},
        {"d_core", tr("Do 4 core sets"), QuestMetric::RegionSets, "core", 4, 90, false},
        {"d_form", tr("Rate 5 sets with perfect form"), QuestMetric::PerfectFormSets, {}, 5, 100, false},
        {"d_jacks100", tr("Do 100 jumping jacks"), QuestMetric::ExerciseReps, "jumping_jack", 100, 90, false},
        {"d_plank120", tr("Hold planks for 120 seconds"), QuestMetric::ExerciseSeconds, "plank", 120, 100, false},
        {"d_home", tr("Finish a home workout"), QuestMetric::ModeSessions, "home", 1, 100, false},
        {"d_squats40", tr("Do 40 squats (any kind)"), QuestMetric::ExerciseReps, "squat*", 40, 110, false},
    };
}

QVector<QuestDef> Quests::weeklyPool()
{
    return {
        {"w_days4", tr("Train on 4 different days"), QuestMetric::ActiveDays, {}, 4, 600, true},
        {"w_volume15t", tr("Lift 15,000 kg this week"), QuestMetric::VolumeKg, {}, 15000, 700, true},
        {"w_sets60", tr("Complete 60 sets this week"), QuestMetric::Sets, {}, 60, 600, true},
        {"w_sessions5", tr("Finish 5 workouts this week"), QuestMetric::Sessions, {}, 5, 650, true},
        {"w_form25", tr("Rate 25 sets with perfect form"), QuestMetric::PerfectFormSets, {}, 25, 500, true},
    };
}

QDate Quests::weekStart(const QDate &d) { return d.addDays(-(d.dayOfWeek() - 1)); }

QVector<QuestDef> Quests::dailyFor(const QDate &day, int profileId)
{
    return pick(dailyPool(), 3, mix(quint32(day.toJulianDay()), quint32(profileId)));
}

QVector<QuestDef> Quests::weeklyFor(const QDate &d, int profileId)
{
    return pick(weeklyPool(), 2, mix(quint32(weekStart(d).toJulianDay()) * 7u, quint32(profileId) + 101u));
}

double Quests::evaluate(const QuestDef &q, const QVector<WorkoutSession> &sessions,
                        const QHash<int, Exercise> &exById)
{
    double v = 0;
    QSet<qint64> days;
    for (const WorkoutSession &s : sessions) {
        days.insert(s.startedAt.date().toJulianDay());
        if (q.metric == QuestMetric::Sessions) v += 1;
        if (q.metric == QuestMetric::ModeSessions && modeKey(s.mode) == q.param) v += 1;
        if (q.metric == QuestMetric::VolumeKg) v += s.totalVolumeKg;
        for (const SetEntry &set : s.sets) {
            const Exercise ex = exById.value(set.exerciseId);
            switch (q.metric) {
            case QuestMetric::ExerciseReps:
                if (q.param.endsWith('*') ? ex.slug.contains(q.param.chopped(1)) : ex.slug == q.param)
                    v += set.reps;
                break;
            case QuestMetric::ExerciseSeconds:
                if (ex.slug == q.param) v += set.reps;
                break;
            case QuestMetric::Sets: v += 1; break;
            case QuestMetric::PerfectFormSets: if (set.formScore == 5) v += 1; break;
            case QuestMetric::RegionSets: {
                static const char *names[] = {"push", "pull", "legs", "core", "conditioning"};
                if (q.param == QLatin1String(names[int(regionOf(ex.primary))])) v += 1;
                break;
            }
            default: break;
            }
        }
    }
    if (q.metric == QuestMetric::ActiveDays) v = days.size();
    return v;
}

} // namespace mom
