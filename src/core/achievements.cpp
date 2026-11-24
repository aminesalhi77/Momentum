// src/core/achievements.cpp
#include "achievements.h"
#include "leagues.h"

#include <QCoreApplication>

namespace mom {

namespace {
QString tr(const char *s) { return QCoreApplication::translate("Achievements", s); }
}

const QVector<AchievementDef> &Achievements::all()
{
    static const QVector<AchievementDef> defs = {
        {"first_workout", tr("First Rep"), tr("Finish your first workout."), AchievementIcon::Footprint, 50, 0},
        {"sessions_10", tr("Regular"), tr("Finish 10 workouts."), AchievementIcon::Dumbbell, 100, 0},
        {"sessions_50", tr("Dedicated"), tr("Finish 50 workouts."), AchievementIcon::Dumbbell, 300, 1},
        {"sessions_100", tr("Iron Habit"), tr("Finish 100 workouts."), AchievementIcon::Dumbbell, 600, 2},
        {"streak_7", tr("On Fire"), tr("Reach a 7-day streak."), AchievementIcon::Flame, 150, 0},
        {"streak_30", tr("Unbroken"), tr("Reach a 30-day streak."), AchievementIcon::Flame, 500, 2},
        {"streak_100", tr("Eternal Flame"), tr("Reach a 100-day streak."), AchievementIcon::Flame, 1500, 3},
        {"pushups_100", tr("Century"), tr("Do 100 push-ups in one session."), AchievementIcon::Bolt, 200, 1},
        {"volume_1t", tr("One Tonne"), tr("Lift 1,000 kg in total."), AchievementIcon::Weight, 100, 0},
        {"volume_10t", tr("Ten Tonnes"), tr("Lift 10,000 kg in total."), AchievementIcon::Weight, 300, 1},
        {"volume_100t", tr("Hundred Tonnes"), tr("Lift 100,000 kg in total."), AchievementIcon::Weight, 1000, 3},
        {"early_bird", tr("Early Bird"), tr("Start a workout before 7:00."), AchievementIcon::Sunrise, 100, 0},
        {"night_owl", tr("Night Owl"), tr("Start a workout after 22:00."), AchievementIcon::Moon, 100, 0},
        {"perfect_form", tr("Textbook"), tr("Rate 10 sets with perfect form in one session."), AchievementIcon::Star, 200, 1},
        {"home_hero", tr("Home Hero"), tr("Finish 20 home workouts."), AchievementIcon::House, 250, 1},
        {"gym_rat", tr("Gym Rat"), tr("Finish 20 gym workouts."), AchievementIcon::Building, 250, 1},
        {"all_rounder", tr("All-Rounder"), tr("Train push, pull, legs and core within 7 days."), AchievementIcon::Compass, 200, 1},
        {"comeback", tr("Comeback"), tr("Return after 14+ days away."), AchievementIcon::Phoenix, 150, 0},
        {"quest_master", tr("Quest Master"), tr("Complete 10 quests."), AchievementIcon::Scroll, 300, 2},
        {"measured", tr("Measured"), tr("Log body measurements 5 times."), AchievementIcon::Ruler, 100, 0},
        {"heavy_lifter", tr("Heavy Lifter"), tr("Lift 1.5× your bodyweight in a single set."), AchievementIcon::Crown, 400, 2},
        {"marathon", tr("Marathon"), tr("Train for 60+ minutes in one session."), AchievementIcon::Hourglass, 150, 1},
    };
    return defs;
}

const AchievementDef *Achievements::find(const QString &key)
{
    for (const auto &d : all())
        if (d.key == key) return &d;
    return nullptr;
}

QString Achievements::leagueTrophyKey(int leagueIndex)
{
    return QStringLiteral("league:") + Leagues::at(leagueIndex).key();
}

QSet<QString> Achievements::evaluate(const AchievementContext &ctx)
{
    QSet<QString> got;
    const int n = ctx.sessions.size();
    if (n >= 1) got << "first_workout";
    if (n >= 10) got << "sessions_10";
    if (n >= 50) got << "sessions_50";
    if (n >= 100) got << "sessions_100";
    if (ctx.streak.best >= 7) got << "streak_7";
    if (ctx.streak.best >= 30) got << "streak_30";
    if (ctx.streak.best >= 100) got << "streak_100";
    if (ctx.questsCompleted >= 10) got << "quest_master";
    if (ctx.measurementsLogged >= 5) got << "measured";

    double totalVolume = 0;
    int home = 0, gym = 0;
    QDate prevDay;
    QVector<QPair<QDate, MuscleRegion>> regionDays;

    for (const WorkoutSession &s : ctx.sessions) {
        totalVolume += s.totalVolumeKg;
        if (s.mode == TrainingMode::Home) ++home; else ++gym;
        const QTime start = s.startedAt.time();
        if (start.isValid() && start < QTime(7, 0)) got << "early_bird";
        if (start.isValid() && start >= QTime(22, 0)) got << "night_owl";
        if (s.endedAt.isValid() && s.startedAt.secsTo(s.endedAt) >= 3600) got << "marathon";
        const QDate day = s.startedAt.date();
        if (prevDay.isValid() && prevDay.daysTo(day) > 14) got << "comeback";
        prevDay = day;

        int pushups = 0, perfect = 0;
        for (const SetEntry &set : s.sets) {
            const Exercise ex = ctx.exercisesById.value(set.exerciseId);
            if (ex.slug == QLatin1String("push_up")) pushups += set.reps;
            if (set.formScore == 5) ++perfect;
            if (ex.weighted && set.weightKg >= 1.5 * ctx.bodyweightKg) got << "heavy_lifter";
            if (ex.allMuscles()) regionDays.push_back({day, regionOf(ex.primary)});
        }
        if (pushups >= 100) got << "pushups_100";
        if (perfect >= 10) got << "perfect_form";
    }
    if (totalVolume >= 1000) got << "volume_1t";
    if (totalVolume >= 10000) got << "volume_10t";
    if (totalVolume >= 100000) got << "volume_100t";
    if (home >= 20) got << "home_hero";
    if (gym >= 20) got << "gym_rat";

    // All-rounder: push, pull, legs and core inside any 7-day window.
    for (int i = 0; i < regionDays.size() && !got.contains("all_rounder"); ++i) {
        QSet<int> seen;
        for (int j = 0; j < regionDays.size(); ++j) {
            const qint64 dd = regionDays[i].first.daysTo(regionDays[j].first);
            if (dd >= 0 && dd < 7) seen.insert(int(regionDays[j].second));
        }
        if (seen.contains(int(MuscleRegion::Push)) && seen.contains(int(MuscleRegion::Pull))
            && seen.contains(int(MuscleRegion::Legs)) && seen.contains(int(MuscleRegion::Core)))
            got << "all_rounder";
    }
    return got;
}

} // namespace mom
