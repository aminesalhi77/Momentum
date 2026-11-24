// src/app/demo.cpp
#include "demo.h"
#include "achievements.h"
#include "avatar.h"
#include "emblem.h"
#include "exercisecatalog.h"
#include "exporter.h"
#include "leagues.h"
#include "logo.h"
#include "passwordhasher.h"
#include "rankingservice.h"
#include "trophy.h"

#include <QDir>
#include <QPainter>
#include <QRandomGenerator>
#include <QSvgGenerator>

namespace mom {

int seedDemoProfile(Database &db)
{
    if (db.profileByUsername(QStringLiteral("alex"))) return -1;
    Profile p;
    p.username = QStringLiteral("alex");
    p.displayName = QStringLiteral("Alex");
    p.passwordHash = PasswordHasher::hash(QStringLiteral("momentum123"));
    p.heightCm = 181;
    p.weightKg = 82;
    p.goal = Goal::Muscle;
    p.look.skinTone = 4;
    p.look.hairStyle = 3;
    p.look.hairColor = 1;
    p.look.beard = 2;
    p.look.eyeColor = 5;
    p.look.heightCm = 181;
    p.look.weightKg = 82;
    p.look.outfitColor = 1;
    p.birthDate = QDate(1996, 5, 14);
    const int id = db.createProfile(p);
    if (id < 0) return -1;

    QHash<QString, Exercise> bySlug;
    for (const Exercise &e : db.exercises()) bySlug.insert(e.slug, e);
    const QVector<QStringList> plans{
        {"barbell_squat", "romanian_deadlift", "leg_press", "calf_raise"},
        {"bench_press", "overhead_press", "dip", "lateral_raise", "tricep_extension"},
        {"deadlift", "pull_up", "barbell_row", "face_pull", "bicep_curl"},
        {"push_up", "bodyweight_squat", "lunge", "plank", "burpee", "jumping_jack"},
    };
    QRandomGenerator rng(42);
    const QDate today = QDate::currentDate();
    int planIdx = 0;
    for (int d = 70; d >= 1; --d) {
        const QDate day = today.addDays(-d);
        const bool train = (d < 9) || rng.bounded(100) < 58;
        if (!train) continue;
        ActiveWorkout w;
        const QStringList &plan = plans[planIdx++ % plans.size()];
        w.mode = plan.contains("push_up") ? TrainingMode::Home : TrainingMode::Gym;
        w.startedAt = QDateTime(day, QTime(rng.bounded(2) ? 7 : 18, int(rng.bounded(50))));
        const double progress = 1.0 + (70 - d) / 140.0;
        for (const QString &slug : plan) {
            const Exercise e = bySlug.value(slug);
            for (int s = 0; s < e.defaultSets; ++s) {
                SetEntry set;
                set.exerciseId = e.id;
                set.exerciseSlug = slug;
                set.reps = qMax(1, e.defaultReps + int(rng.bounded(3)) - 1);
                set.weightKg = e.weighted ? std::round(e.defaultWeightKg * progress / 2.5) * 2.5 : 0;
                set.formScore = 3 + int(rng.bounded(3));
                set.completedAt = w.startedAt.addSecs(s * 150);
                w.done << set;
            }
        }
        WorkoutPipeline::finish(db, id, w, w.startedAt.addSecs(55 * 60));
    }
    for (int k = 0; k < 8; ++k) {
        Measurement m;
        m.date = today.addDays(-63 + k * 9);
        m.weightKg = 84.0 - k * 0.35;
        m.waistCm = 88.0 - k * 0.5;
        m.armCm = 36.0 + k * 0.15;
        m.chestCm = 102 + k * 0.3;
        db.upsertMeasurement(id, m);
    }
    struct F { const char *name; int league; qint64 xp; int streak; int skin, hair, hc, beard; };
    for (const F &f : {F{"Ioana", 25, 61000, 22, 1, 6, 6, 0}, F{"Mihai", 16, 21000, 3, 3, 2, 0, 3}, F{"Radu", 34, 182000, 41, 6, 5, 0, 1}}) {
        FriendEntry fe;
        fe.syncId = QStringLiteral("demo-") + QString::fromLatin1(f.name).toLower();
        fe.displayName = QString::fromLatin1(f.name);
        fe.leagueIndex = f.league;
        fe.rankXp = f.xp;
        fe.streak = f.streak;
        fe.look.skinTone = f.skin;
        fe.look.hairStyle = f.hair;
        fe.look.hairColor = f.hc;
        fe.look.beard = f.beard;
        fe.look = art::evolveLook(fe.look, f.league);
        fe.look.poseId = art::maxPoseForLeague(f.league);
        fe.updatedAt = QDateTime::currentDateTime();
        db.upsertFriend(id, fe);
    }
    db.markTrophiesSeen(id);
    return id;
}

bool exportAssets(const QString &dir, QString *error)
{
    if (!QDir().mkpath(dir + "/emblems") || !QDir().mkpath(dir + "/trophies")) {
        if (error) *error = QStringLiteral("cannot create %1").arg(dir);
        return false;
    }
    for (int s : {16, 32, 48, 64, 128, 256, 512}) {
        QImage img(s, s, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter p(&img);
        art::paintLogoIcon(&p, QRectF(0, 0, s, s));
        p.end();
        img.save(QStringLiteral("%1/momentum-icon-%2.png").arg(dir).arg(s));
        if (s == 256) img.save(dir + "/momentum.ico");
    }
    {
        art::LogoOptions o;
        o.wordmark = true;
        QImage img(2000, 1300, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter p(&img);
        art::paintLogo(&p, QRectF(0, 0, 2000, 1300), o);
        p.end();
        img.save(dir + "/momentum-logo.png");
        QSvgGenerator svg;
        svg.setFileName(dir + "/momentum-logo.svg");
        svg.setSize(QSize(1000, 650));
        svg.setViewBox(QRect(0, 0, 1000, 650));
        svg.setTitle(QStringLiteral("Momentum"));
        QPainter sp(&svg);
        art::paintLogo(&sp, QRectF(0, 0, 1000, 650), o);
    }
    for (int i = 0; i < Leagues::kCount; ++i)
        art::emblemPixmap(i, 256).save(QStringLiteral("%1/emblems/%2.png").arg(dir, Leagues::at(i).key()));
    for (int i = 0; i < Leagues::kCount; ++i)
        art::trophyPixmap(Achievements::leagueTrophyKey(i), 256).save(QStringLiteral("%1/trophies/%2.png").arg(dir, Leagues::at(i).key()));
    for (const AchievementDef &a : Achievements::all())
        art::trophyPixmap(Achievements::achievementTrophyKey(a.key), 256).save(QStringLiteral("%1/trophies/ach_%2.png").arg(dir, a.key));
    RankCardData c;
    c.displayName = QStringLiteral("Alex");
    c.leagueIndex = 36;
    c.rankXp = Leagues::thresholdFor(36) + 9000;
    c.streak = 23;
    c.bestStreak = 41;
    c.trophies = 52;
    c.look.skinTone = 4;
    c.look.hairStyle = 3;
    c.look.beard = 2;
    c.look.outfitId = 5;
    c.look = art::evolveLook(c.look, 36);
    c.look.poseId = 4;
    Exporter::renderRankCard(c).save(dir + "/rank-card-sample.png");
    return true;
}

} // namespace mom
