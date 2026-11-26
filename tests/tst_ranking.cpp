// tests/tst_ranking.cpp — ranking maths, league table, streaks, decay, quests, achievements.
#include "achievements.h"
#include "exercisecatalog.h"
#include "leagues.h"
#include "progression.h"
#include "quests.h"
#include "ranking.h"
#include "training.h"

#include <QtTest>

using namespace mom;

class TstRanking : public QObject {
    Q_OBJECT
private slots:
    void ladderHas55TiersInOrder();
    void thresholdsAreStrictlyIncreasing();
    void indexForXpBoundaries();
    void romanNumerals();
    void difficultyTable();
    void formBonus();
    void exerciseScoreFormula();
    void bodyweightAndTimedLoads();
    void sessionXpMultipliers();
    void streakBasic();
    void streakFreezeTokens();
    void streakBrokenWithoutTokens();
    void streakTodayStillOpen();
    void frozenDaysMatchStreak();
    void decayGraceShieldAndCap();
    void questsAreDeterministic();
    void questEvaluation();
    void achievementsUnlock();
    void overloadSuggestion();
    void oneRepMaxAndPlates();
    void recordsAndPrograms();
};

void TstRanking::ladderHas55TiersInOrder()
{
    const auto &all = Leagues::all();
    QCOMPARE(all.size(), 55);
    QCOMPARE(all.first().name(), QStringLiteral("Wood I"));
    QCOMPARE(all.at(7).name(), QStringLiteral("Bronze I"));
    QCOMPARE(all.at(28).name(), QStringLiteral("Platinum I"));
    QCOMPARE(all.at(33).name(), QStringLiteral("Diamond I"));
    QCOMPARE(all.at(38).name(), QStringLiteral("Master"));
    QCOMPARE(all.at(42).name(), QStringLiteral("Mythic"));
    QCOMPARE(all.at(43).name(), QStringLiteral("Obsidian I"));
    QCOMPARE(all.at(48).name(), QStringLiteral("Black Crystal I"));
    QCOMPARE(all.last().name(), QStringLiteral("Black Crystal VII"));
    QSet<QString> keys;
    for (const League &l : all) keys.insert(l.key());
    QCOMPARE(keys.size(), 55);
}

void TstRanking::thresholdsAreStrictlyIncreasing()
{
    QCOMPARE(Leagues::thresholdFor(0), 0);
    QCOMPARE(Leagues::thresholdFor(1), 500);
    for (int i = 1; i < Leagues::kCount; ++i)
        QVERIFY2(Leagues::thresholdFor(i) > Leagues::thresholdFor(i - 1), qPrintable(QString::number(i)));
    // Top of the ladder is a multi-year goal, not unreachable.
    QVERIFY(Leagues::thresholdFor(54) > 1'500'000);
    QVERIFY(Leagues::thresholdFor(54) < 2'500'000);
}

void TstRanking::indexForXpBoundaries()
{
    QCOMPARE(Leagues::indexForXp(0), 0);
    QCOMPARE(Leagues::indexForXp(499), 0);
    QCOMPARE(Leagues::indexForXp(500), 1);
    const qint64 bronze = Leagues::thresholdFor(7);
    QCOMPARE(Leagues::indexForXp(bronze - 1), 6);
    QCOMPARE(Leagues::indexForXp(bronze), 7);
    QCOMPARE(Leagues::indexForXp(100'000'000), 54);
    QCOMPARE(Leagues::progressInLeague(100'000'000), 1.0);
    QCOMPARE(Leagues::xpToNext(0), 500);
}

void TstRanking::romanNumerals()
{
    QCOMPARE(Leagues::toRoman(1), QStringLiteral("I"));
    QCOMPARE(Leagues::toRoman(4), QStringLiteral("IV"));
    QCOMPARE(Leagues::toRoman(7), QStringLiteral("VII"));
    QCOMPARE(Leagues::toRoman(9), QStringLiteral("IX"));
}

void TstRanking::difficultyTable()
{
    QCOMPARE(RankingEngine::categoryMultiplier(ExerciseCategory::Compound), 1.5);
    QCOMPARE(RankingEngine::categoryMultiplier(ExerciseCategory::Isolation), 1.0);
    QCOMPARE(RankingEngine::categoryMultiplier(ExerciseCategory::Bodyweight), 1.2);
    QCOMPARE(RankingEngine::categoryMultiplier(ExerciseCategory::Cardio), 0.8);
    QCOMPARE(RankingEngine::categoryMultiplier(ExerciseCategory::Mobility), 0.6);
    QCOMPARE(RankingEngine::difficultyMultiplier(*ExerciseCatalog::builtin("deadlift")), 1.6);
}

void TstRanking::formBonus()
{
    QCOMPARE(RankingEngine::formBonus(0), 1.0);
    QCOMPARE(RankingEngine::formBonus(1), 0.8);
    QCOMPARE(RankingEngine::formBonus(3), 1.0);
    QCOMPARE(RankingEngine::formBonus(5), 1.2);
    QCOMPARE(RankingEngine::formBonus(9), 1.2);
}

void TstRanking::exerciseScoreFormula()
{
    const Exercise &squat = *ExerciseCatalog::builtin("barbell_squat");
    // 5 reps × 5 sets × 100 kg × 1.5 (compound) × 1.2 (form 5)
    QCOMPARE(RankingEngine::exerciseScore(squat, 5, 5, 100, 5, 80), 4500.0);
    QCOMPARE(RankingEngine::exerciseScore(squat, 0, 5, 100, 5, 80), 0.0);
}

void TstRanking::bodyweightAndTimedLoads()
{
    const Exercise &push = *ExerciseCatalog::builtin("push_up");
    QVERIFY(qFuzzyCompare(RankingEngine::weightEquivalentKg(push, 0, 75), 48.0));
    const Exercise &pull = *ExerciseCatalog::builtin("pull_up");
    // weighted pull-up: belt plate + full bodyweight
    QVERIFY(qFuzzyCompare(RankingEngine::weightEquivalentKg(pull, 10, 80), 90.0));
    const Exercise &plank = *ExerciseCatalog::builtin("plank");
    QVERIFY(plank.timed);
    QVERIFY(RankingEngine::exerciseScore(plank, 60, 1, 0, 0, 80) > 0);
}

void TstRanking::sessionXpMultipliers()
{
    QCOMPARE(RankingEngine::streakMultiplier(0), 1.0);
    QCOMPARE(RankingEngine::streakMultiplier(10), 1.1);
    QCOMPARE(RankingEngine::streakMultiplier(100), 1.3);
    QCOMPARE(RankingEngine::consistencyBonus(0), 1.0);
    QCOMPARE(RankingEngine::consistencyBonus(8), 1.125);
    QCOMPARE(RankingEngine::consistencyBonus(28), 1.25);
    // 10,000 points × 1.1 × 1.125 × 0.1 = 1237.5 → 1238
    QCOMPARE(RankingEngine::sessionXp(10000, 10, 8), 1238);
}

void TstRanking::streakBasic()
{
    const QDate today(2026, 11, 20);
    QVector<QDate> days;
    for (int i = 4; i >= 0; --i) days << today.addDays(-i);
    const StreakInfo s = computeStreak(days, today);
    QCOMPARE(s.current, 5);
    QCOMPARE(s.best, 5);
    QVERIFY(s.activeToday);
    QCOMPARE(s.freezeTokens, 1);
}

void TstRanking::streakFreezeTokens()
{
    const QDate today(2026, 11, 20);
    // 7 straight days (earns +1 token → 2), skip 2 days, train today.
    QVector<QDate> days;
    for (int i = 0; i < 7; ++i) days << today.addDays(-9 + i);   // ends at today-3
    days << today;
    const StreakInfo s = computeStreak(days, today);
    QCOMPARE(s.freezesUsed, 2);
    QCOMPARE(s.freezeTokens, 0);
    QCOMPARE(s.current, 8);
}

void TstRanking::streakBrokenWithoutTokens()
{
    const QDate today(2026, 11, 20);
    const QVector<QDate> days{today.addDays(-10), today.addDays(-9), today};
    const StreakInfo s = computeStreak(days, today);
    QCOMPARE(s.current, 1);
    QCOMPARE(s.best, 2);
}

void TstRanking::streakTodayStillOpen()
{
    const QDate today(2026, 11, 20);
    const QVector<QDate> days{today.addDays(-2), today.addDays(-1)};
    const StreakInfo s = computeStreak(days, today);
    QCOMPARE(s.current, 2);          // not training *yet* today doesn't break it
    QVERIFY(!s.activeToday);
    QCOMPARE(s.freezeTokens, 1);
}

void TstRanking::decayGraceShieldAndCap()
{
    const QDate last(2026, 1, 1);
    // Inside the 14-day grace: nothing.
    auto r = RankingEngine::applyDecay(100000, last, {}, last.addDays(14));
    QCOMPARE(r.lost, 0);
    // Shield: an XP total exactly on a league floor can't drop during decay days 15–17.
    const qint64 floorXp = Leagues::thresholdFor(20);
    r = RankingEngine::applyDecay(floorXp, last, {}, last.addDays(17));
    QCOMPARE(r.lost, 0);
    // After the shield, 0.5 %/day.
    r = RankingEngine::applyDecay(100000, last, last.addDays(17), last.addDays(18));
    QCOMPARE(r.lost, 500);
    // Cap: total decay stops after 60 decay days (~26 %).
    r = RankingEngine::applyDecay(100000, last, {}, last.addDays(400));
    QVERIFY(r.newXp > 70000);
    QVERIFY(r.newXp < 76000);
    // Already processed days are not decayed twice.
    const auto again = RankingEngine::applyDecay(r.newXp, last, last.addDays(400), last.addDays(400));
    QCOMPARE(again.lost, 0);
}

void TstRanking::questsAreDeterministic()
{
    const QDate d(2026, 11, 20);
    const auto a = Quests::dailyFor(d, 1), b = Quests::dailyFor(d, 1);
    QCOMPARE(a.size(), 3);
    for (int i = 0; i < 3; ++i) QCOMPARE(a[i].key, b[i].key);
    QSet<QString> unique;
    for (const auto &q : a) unique.insert(q.key);
    QCOMPARE(unique.size(), 3);
    QCOMPARE(Quests::weeklyFor(d, 1).size(), 2);
    QCOMPARE(Quests::weekStart(d).dayOfWeek(), 1);
}

void TstRanking::questEvaluation()
{
    QHash<int, Exercise> ex;
    Exercise push = *ExerciseCatalog::builtin("push_up"); push.id = 1; ex.insert(1, push);
    WorkoutSession s;
    s.startedAt = QDateTime(QDate(2026, 11, 20), QTime(10, 0));
    s.totalVolumeKg = 1200;
    for (int i = 0; i < 3; ++i) { SetEntry e; e.exerciseId = 1; e.reps = 20; e.formScore = 5; s.sets << e; }
    const QuestDef pushQuest{"q", "", QuestMetric::ExerciseReps, "push_up", 50, 100, false};
    QCOMPARE(Quests::evaluate(pushQuest, {s}, ex), 60.0);
    const QuestDef formQuest{"f", "", QuestMetric::PerfectFormSets, {}, 5, 100, false};
    QCOMPARE(Quests::evaluate(formQuest, {s}, ex), 3.0);
}

void TstRanking::achievementsUnlock()
{
    AchievementContext ctx;
    Exercise push = *ExerciseCatalog::builtin("push_up"); push.id = 1;
    ctx.exercisesById.insert(1, push);
    WorkoutSession s;
    s.startedAt = QDateTime(QDate(2026, 11, 20), QTime(6, 30));
    s.endedAt = s.startedAt.addSecs(3700);
    s.totalVolumeKg = 1500;
    for (int i = 0; i < 5; ++i) { SetEntry e; e.exerciseId = 1; e.reps = 25; s.sets << e; }
    ctx.sessions << s;
    const auto got = Achievements::evaluate(ctx);
    QVERIFY(got.contains("first_workout"));
    QVERIFY(got.contains("pushups_100"));
    QVERIFY(got.contains("early_bird"));
    QVERIFY(got.contains("marathon"));
    QVERIFY(got.contains("volume_1t"));
    QVERIFY(!got.contains("volume_10t"));
    QVERIFY(Achievements::all().size() >= 20);
}

void TstRanking::overloadSuggestion()
{
    const Exercise &bench = *ExerciseCatalog::builtin("bench_press");
    QVector<SetEntry> last;
    for (int i = 0; i < 3; ++i) { SetEntry e; e.reps = 12; e.weightKg = 60; e.formScore = 4; last << e; }
    auto s = Progression::suggest(bench, last, Goal::Muscle);
    QCOMPARE(s.weightKg, 62.5);
    QCOMPARE(s.reps, 8);
    last[1].reps = 9;
    s = Progression::suggest(bench, last, Goal::Muscle);
    QCOMPARE(s.weightKg, 60.0);
    QCOMPARE(s.reps, 10);
}

void TstRanking::frozenDaysMatchStreak()
{
    const QDate d0(2026, 3, 2);
    // trained on day 0, 1 and 3: day 2 was saved by the starting freeze token
    const QVector<QDate> days{d0, d0.addDays(1), d0.addDays(3)};
    const QVector<QDate> fz = frozenDays(days, d0.addDays(3));
    QCOMPARE(fz.size(), 1);
    QCOMPARE(fz.first(), d0.addDays(2));
    QCOMPARE(computeStreak(days, d0.addDays(3)).freezesUsed, 1);
    // a two-day gap with one token breaks the streak: nothing is frozen
    QVERIFY(frozenDays({d0, d0.addDays(3)}, d0.addDays(3)).isEmpty());
}

QTEST_GUILESS_MAIN(TstRanking)
void TstRanking::oneRepMaxAndPlates()
{
    QCOMPARE(estimatedOneRepMax(100, 1), 100.0);
    QCOMPARE(estimatedOneRepMax(100, 5), 100.0 * (1 + 5 / 30.0));
    QCOMPARE(estimatedOneRepMax(100, 30), 100.0 * (1 + 12 / 30.0));   // capped
    QCOMPARE(estimatedOneRepMax(0, 5), 0.0);
    const PlateLoad p = platesFor(100, 20);              // 40 kg a side
    QCOMPARE(p.perSide, (QVector<double>{25, 15}));
    QCOMPARE(p.remainder, 0.0);
    const PlateLoad q = platesFor(61, 20);               // 20.5 a side: 20 + remainder 0.5 a side
    QCOMPARE(q.perSide, (QVector<double>{20}));
    QCOMPARE(q.remainder, 1.0);
    QCOMPARE(q.achieved, 60.0);
    QVERIFY(platesFor(15, 20).perSide.isEmpty());         // lighter than the bar
}

void TstRanking::recordsAndPrograms()
{
    Exercise bench = *ExerciseCatalog::builtin(QStringLiteral("bench_press"));
    bench.id = 3;
    auto session = [&](int day, double kg, int reps, const QString &uuid) {
        WorkoutSession w;
        w.uuid = uuid;
        w.startedAt = QDateTime(QDate(2026, 1, day), QTime(18, 0));
        SetEntry s;
        s.exerciseId = 3;
        s.exerciseSlug = bench.slug;
        s.weightKg = kg;
        s.reps = reps;
        w.sets = {s, s};
        return w;
    };
    const QVector<WorkoutSession> hist{session(1, 60, 8, "a"), session(3, 70, 5, "b")};
    const ExerciseRecords r = exerciseRecords(hist, bench);
    QCOMPARE(r.sessions, 2);
    QCOMPARE(r.bestWeight, 70.0);
    QCOMPARE(r.history.size(), 2);
    QCOMPARE(r.lastTrained, QDate(2026, 1, 3));
    const WorkoutSession pr = session(5, 75, 5, "c");
    QHash<int, Exercise> byId{{3, bench}};
    const QVector<PersonalRecord> prs = personalRecords(hist, pr, byId);
    QVERIFY(!prs.isEmpty());
    QCOMPARE(prs.first().kind, QStringLiteral("e1rm"));
    QVERIFY(personalRecords({}, pr, byId).isEmpty());     // first session is a baseline, not a PR
    // every program day only uses built-in exercises
    QVERIFY(Programs::all().size() >= 4);
    for (const Program &p : Programs::all())
        for (const ProgramDay &d : p.days)
            for (const ProgramItem &it : d.items)
                QVERIFY2(ExerciseCatalog::builtin(it.slug), qPrintable(p.key + "/" + it.slug));
}

#include "tst_ranking.moc"
