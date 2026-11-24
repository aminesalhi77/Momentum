// src/services/rankingservice.cpp
#include "rankingservice.h"
#include "achievements.h"
#include "avatar.h"
#include "leagues.h"

#include <QJsonArray>
#include <QUuid>

namespace mom {

// ---------------------------------------------------------------- JSON helpers (snapshot.h)

QJsonObject ActiveWorkout::toJson() const
{
    QJsonArray planArr, doneArr;
    for (const PlanItem &p : plan)
        planArr.append(QJsonObject{{"exerciseId", p.exerciseId}, {"slug", p.slug}, {"sets", p.sets},
                                   {"reps", p.reps}, {"weightKg", p.weightKg}});
    for (const SetEntry &s : done)
        doneArr.append(QJsonObject{{"exerciseId", s.exerciseId}, {"slug", s.exerciseSlug}, {"setIndex", s.setIndex},
                                   {"reps", s.reps}, {"weightKg", s.weightKg}, {"form", s.formScore},
                                   {"at", s.completedAt.toString(Qt::ISODate)}});
    return QJsonObject{{"uuid", uuid}, {"mode", modeKey(mode)}, {"startedAt", startedAt.toString(Qt::ISODate)},
                       {"plan", planArr}, {"done", doneArr}, {"current", currentItem}};
}

ActiveWorkout ActiveWorkout::fromJson(const QJsonObject &o)
{
    ActiveWorkout w;
    w.uuid = o.value("uuid").toString();
    w.mode = modeFromKey(o.value("mode").toString());
    w.startedAt = QDateTime::fromString(o.value("startedAt").toString(), Qt::ISODate);
    for (const QJsonValue &v : o.value("plan").toArray()) {
        const QJsonObject p = v.toObject();
        w.plan.push_back({p.value("exerciseId").toInt(), p.value("slug").toString(), p.value("sets").toInt(3),
                          p.value("reps").toInt(10), p.value("weightKg").toDouble()});
    }
    for (const QJsonValue &v : o.value("done").toArray()) {
        const QJsonObject d = v.toObject();
        SetEntry s;
        s.exerciseId = d.value("exerciseId").toInt();
        s.exerciseSlug = d.value("slug").toString();
        s.setIndex = d.value("setIndex").toInt();
        s.reps = d.value("reps").toInt();
        s.weightKg = d.value("weightKg").toDouble();
        s.formScore = d.value("form").toInt();
        s.completedAt = QDateTime::fromString(d.value("at").toString(), Qt::ISODate);
        w.done.push_back(s);
    }
    w.currentItem = o.value("current").toInt();
    return w;
}

QJsonObject RankCardData::toJson() const
{
    return QJsonObject{{"momentumCard", 1}, {"syncId", syncId}, {"displayName", displayName},
                       {"leagueIndex", leagueIndex}, {"rankXp", double(rankXp)}, {"streak", streak},
                       {"bestStreak", bestStreak}, {"trophies", trophies}, {"look", look.toJson()},
                       {"updatedAt", updatedAt.toString(Qt::ISODate)}};
}

RankCardData RankCardData::fromJson(const QJsonObject &o)
{
    RankCardData c;
    c.syncId = o.value("syncId").toString();
    c.displayName = o.value("displayName").toString().left(40);
    c.leagueIndex = qBound(0, o.value("leagueIndex").toInt(), Leagues::kCount - 1);
    c.rankXp = qMax<qint64>(0, qint64(o.value("rankXp").toDouble()));
    c.streak = qMax(0, o.value("streak").toInt());
    c.bestStreak = qMax(0, o.value("bestStreak").toInt());
    c.trophies = qMax(0, o.value("trophies").toInt());
    c.look = AvatarLook::fromJson(o.value("look").toObject());
    c.updatedAt = QDateTime::fromString(o.value("updatedAt").toString(), Qt::ISODate);
    return c;
}

// ---------------------------------------------------------------- ranking

qint64 RankingService::applyDecay(Database &db, Profile &p, const QDate &today, int *daysInactive)
{
    const QVector<QDate> days = db.activeDays(p.id);
    qint64 lost = 0;
    if (!days.isEmpty()) {
        const QDate last = days.last();
        if (daysInactive) *daysInactive = int(last.daysTo(today));
        const auto r = RankingEngine::applyDecay(db.rankXp(p.id), last, p.decayCheckedOn, today);
        if (r.lost > 0) {
            db.addXp(p.id, -r.lost, QStringLiteral("decay"), QString::number(r.daysApplied));
            lost = r.lost;
        }
    } else if (daysInactive) {
        *daysInactive = 0;
    }
    if (p.decayCheckedOn != today) {
        p.decayCheckedOn = today;
        db.updateProfile(p);
    }
    return lost;
}

QVector<QuestStatus> RankingService::questStatuses(Database &db, int pid, const QDate &today,
                                                   const QHash<int, Exercise> &exById)
{
    QVector<QuestStatus> out;
    const QDate week = Quests::weekStart(today);
    const QVector<WorkoutSession> todays = db.sessions(pid, today, today);
    const QVector<WorkoutSession> weeks = db.sessions(pid, week, today);
    const QSet<QString> claimedDay = db.questClaims(pid, today);
    const QSet<QString> claimedWeek = db.questClaims(pid, week);
    for (const QuestDef &q : Quests::dailyFor(today, pid))
        out.push_back({q, today, Quests::evaluate(q, todays, exById), claimedDay.contains(q.key)});
    for (const QuestDef &q : Quests::weeklyFor(today, pid))
        out.push_back({q, week, Quests::evaluate(q, weeks, exById), claimedWeek.contains(q.key)});
    return out;
}

RankSnapshot RankingService::loadSnapshot(Database &db, int pid, const QDate &today)
{
    RankSnapshot s;
    auto prof = db.profile(pid);
    if (!prof) return s;
    s.profile = *prof;
    s.decayLost = applyDecay(db, s.profile, today, &s.daysInactive);
    TrophyService::evaluateAndUnlock(db, pid, today);

    s.exercises = db.exercises();
    for (const Exercise &e : s.exercises) s.exById.insert(e.id, e);
    s.sessions = db.sessions(pid);
    for (const WorkoutSession &w : s.sessions) s.totalVolumeKg += w.totalVolumeKg;
    s.rankXp = db.rankXp(pid);
    s.leagueIndex = Leagues::indexForXp(s.rankXp);
    s.progress = Leagues::progressInLeague(s.rankXp);
    s.xpToNext = Leagues::xpToNext(s.rankXp);
    const QVector<QDate> days = db.activeDays(pid);
    s.streak = computeStreak(days, today);
    s.activeDays28 = activeDaysInWindow(days, today, RankingEngine::kConsistencyWindow);
    s.heat = db.xpByDay(pid, today.addDays(-7 * 53));
    s.quests = questStatuses(db, pid, today, s.exById);
    s.trophies = db.trophies(pid);
    s.unseenTrophies = db.unseenTrophies(pid);
    s.measurements = db.measurements(pid);
    s.questsClaimed = db.questClaimCount(pid);
    s.hasDraft = !db.draft(pid).isEmpty();

    // keep the stored avatar in step with the rank (muscle definition, aura, unlocked pose)
    const AvatarLook evolved = art::evolveLook(s.profile.look, s.leagueIndex);
    if (evolved.muscleDefLevel != s.profile.look.muscleDefLevel || evolved.auraLevel != s.profile.look.auraLevel
        || evolved.poseId != s.profile.look.poseId || evolved.outfitId != s.profile.look.outfitId) {
        s.profile.look = evolved;
        db.updateProfile(s.profile);
    }
    s.valid = true;
    return s;
}

// ---------------------------------------------------------------- trophies

int TrophyService::totalTrophies() { return Leagues::kCount + int(Achievements::all().size()); }

QStringList TrophyService::evaluateAndUnlock(Database &db, int pid, const QDate &today)
{
    QStringList fresh;
    const QHash<QString, QDateTime> have = db.trophies(pid);
    const QDateTime now = QDateTime::currentDateTime();

    AchievementContext ctx;
    ctx.sessions = db.sessions(pid);
    ctx.exercisesById = db.exercisesById();
    ctx.streak = computeStreak(db.activeDays(pid), today);
    ctx.questsCompleted = db.questClaimCount(pid);
    ctx.measurementsLogged = int(db.measurements(pid).size());
    if (auto p = db.profile(pid)) ctx.bodyweightKg = p->weightKg;
    for (const QString &k : Achievements::evaluate(ctx)) {
        const QString key = Achievements::achievementTrophyKey(k);
        if (have.contains(key)) continue;
        if (db.unlockTrophy(pid, key, now)) {
            fresh << key;
            if (const AchievementDef *d = Achievements::find(k))
                db.addXp(pid, d->xpBonus, QStringLiteral("achievement"), k, now);
        }
    }
    // league trophies after bonuses, so a bonus that crosses a threshold counts
    const int league = Leagues::indexForXp(db.rankXp(pid));
    for (int i = 0; i <= league; ++i) {
        const QString key = Achievements::leagueTrophyKey(i);
        if (!have.contains(key) && db.unlockTrophy(pid, key, now)) fresh << key;
    }
    return fresh;
}

// ---------------------------------------------------------------- finishing a workout

SessionResult WorkoutPipeline::finish(Database &db, int pid, ActiveWorkout w, const QDateTime &now)
{
    SessionResult r;
    auto prof = db.profile(pid);
    if (!prof) { r.error = QStringLiteral("profile not found"); return r; }
    if (w.done.isEmpty()) { r.error = QStringLiteral("no sets logged"); return r; }
    const QHash<int, Exercise> exById = db.exercisesById();
    const QDate today = now.date();

    r.oldXp = db.rankXp(pid);
    r.oldLeague = Leagues::indexForXp(r.oldXp);
    r.oldProgress = Leagues::progressInLeague(r.oldXp);

    WorkoutSession s;
    s.uuid = w.uuid.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : w.uuid;
    s.profileId = pid;
    s.mode = w.mode;
    s.startedAt = w.startedAt.isValid() ? w.startedAt : now;
    s.endedAt = now;
    int idx = 0;
    for (SetEntry set : w.done) {
        const Exercise ex = exById.value(set.exerciseId);
        if (ex.id < 0) continue;
        set.setIndex = idx++;
        set.score = RankingEngine::exerciseScore(ex, set.reps, 1, set.weightKg, set.formScore, prof->weightKg);
        r.baseScore += set.score;
        s.totalVolumeKg += ex.timed ? 0.0 : set.reps * RankingEngine::weightEquivalentKg(ex, set.weightKg, prof->weightKg);
        r.worked |= ex.allMuscles();
        s.sets.push_back(set);
    }

    QVector<QDate> days = db.activeDays(pid);
    days.push_back(today);
    const StreakInfo streak = computeStreak(days, today);
    const int active = activeDaysInWindow(days, today, RankingEngine::kConsistencyWindow);
    r.streak = streak.current;
    r.streakMult = RankingEngine::streakMultiplier(streak.current);
    r.consistency = RankingEngine::consistencyBonus(active);
    r.sessionXp = RankingEngine::sessionXp(r.baseScore, streak.current, active);
    s.xp = r.sessionXp;
    s.streakMultiplier = r.streakMult;
    s.consistencyBonus = r.consistency;

    if (db.insertSession(s) < 0) { r.error = db.lastError(); return r; }
    db.addXp(pid, r.sessionXp, QStringLiteral("session"), s.uuid, now);

    // quests completed by this session
    for (const QuestStatus &q : RankingService::questStatuses(db, pid, today, exById)) {
        if (!q.completed && q.progress >= q.def.target && db.claimQuest(pid, q.def.key, q.periodStart, q.def.xpReward)) {
            r.quests.push_back({q.def.title, q.def.xpReward});
            r.bonusXp += q.def.xpReward;
        }
    }
    const qint64 beforeTrophies = db.rankXp(pid);
    r.newTrophies = TrophyService::evaluateAndUnlock(db, pid, today);
    r.bonusXp += db.rankXp(pid) - beforeTrophies;

    r.newXp = db.rankXp(pid);
    r.newLeague = Leagues::indexForXp(r.newXp);
    r.newProgress = Leagues::progressInLeague(r.newXp);

    Profile p = *prof;
    p.look = art::evolveLook(p.look, r.newLeague);
    if (r.newLeague > r.oldLeague) p.look.poseId = art::maxPoseForLeague(r.newLeague);   // show off the new pose
    db.updateProfile(p);
    db.clearDraft(pid);
    r.session = s;
    r.ok = true;
    return r;
}

} // namespace mom
