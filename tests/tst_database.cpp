// tests/tst_database.cpp — schema, CRUD, ledger, quests, drafts on an in-memory SQLite DB.
#include "database.h"
#include "exercisecatalog.h"

#include <QtTest>

using namespace mom;

class TstDatabase : public QObject {
    Q_OBJECT
private slots:
    void init();
    void cleanup();
    void schemaCreated();
    void profileCrud();
    void catalogSeededOnce();
    void sessionRoundTrip();
    void ledgerAndDeleteSession();
    void questClaimIsIdempotent();
    void trophies();
    void measurementsUpsert();
    void friendsAndDrafts();
    void customExerciseCannotShadowBuiltin();

private:
    Database *db = nullptr;
    int makeProfile(const QString &name = QStringLiteral("ana"));
};

void TstDatabase::init()
{
    db = new Database(QStringLiteral("test_%1").arg(QRandomGenerator::global()->generate()));
    QString err;
    QVERIFY2(db->open(QStringLiteral(":memory:"), &err), qPrintable(err));
    QVERIFY(db->syncCatalog(ExerciseCatalog::builtins()));
}

void TstDatabase::cleanup() { delete db; db = nullptr; }

int TstDatabase::makeProfile(const QString &name)
{
    Profile p;
    p.username = name;
    p.displayName = name.toUpper();
    p.passwordHash = QStringLiteral("x");
    p.weightKg = 80;
    return db->createProfile(p);
}

void TstDatabase::schemaCreated() { QCOMPARE(db->schemaVersion(), Database::kSchemaVersion); }

void TstDatabase::profileCrud()
{
    const int id = makeProfile();
    QVERIFY2(id > 0, qPrintable(db->lastError()));
    QCOMPARE(makeProfile(QStringLiteral("ANA")), -1);            // usernames are case-insensitive unique
    auto p = db->profileByUsername(QStringLiteral("Ana"));
    QVERIFY(p.has_value());
    QVERIFY(!p->syncId.isEmpty());
    p->look.muscleDefLevel = 3;
    p->look.hairStyle = 4;
    p->weightKg = 82.5;
    QVERIFY(db->updateProfile(*p));
    const auto again = db->profile(id);
    QCOMPARE(again->look.muscleDefLevel, 3);
    QCOMPARE(again->look.hairStyle, 4);
    QCOMPARE(again->weightKg, 82.5);
    QVERIFY(db->deleteProfile(id));
    QVERIFY(!db->profile(id).has_value());
}

void TstDatabase::catalogSeededOnce()
{
    const int n = int(ExerciseCatalog::builtins().size());
    QCOMPARE(db->exercises().size(), n);
    QVERIFY(db->syncCatalog(ExerciseCatalog::builtins()));
    QCOMPARE(db->exercises().size(), n);
}

void TstDatabase::sessionRoundTrip()
{
    const int pid = makeProfile();
    const auto ex = db->exercises();
    WorkoutSession s;
    s.profileId = pid;
    s.mode = TrainingMode::Gym;
    s.startedAt = QDateTime(QDate(2026, 11, 19), QTime(18, 0));
    s.endedAt = s.startedAt.addSecs(3000);
    s.xp = 420;
    s.totalVolumeKg = 2500;
    for (int i = 0; i < 4; ++i) {
        SetEntry e; e.exerciseId = ex[0].id; e.setIndex = i; e.reps = 5; e.weightKg = 100; e.formScore = 4; e.score = 750;
        s.sets << e;
    }
    QVERIFY(db->insertSession(s) > 0);
    const auto list = db->sessions(pid);
    QCOMPARE(list.size(), 1);
    QCOMPARE(list[0].sets.size(), 4);
    QCOMPARE(list[0].sets[2].weightKg, 100.0);
    QCOMPARE(list[0].sets[2].exerciseSlug, ex[0].slug);
    QCOMPARE(db->activeDays(pid), QVector<QDate>{QDate(2026, 11, 19)});
    QCOMPARE(db->lastSetsFor(pid, ex[0].id).size(), 4);
    QCOMPARE(db->sessions(pid, QDate(2026, 11, 20)).size(), 0);
    QCOMPARE(db->xpByDay(pid, QDate(2026, 11, 1)).value(QDate(2026, 11, 19)), 420);
}

void TstDatabase::ledgerAndDeleteSession()
{
    const int pid = makeProfile();
    WorkoutSession s;
    s.profileId = pid;
    s.startedAt = QDateTime::currentDateTime();
    QVERIFY(db->insertSession(s) > 0);
    QVERIFY(db->addXp(pid, 300, QStringLiteral("session"), s.uuid));
    QVERIFY(db->addXp(pid, 50, QStringLiteral("achievement"), QStringLiteral("first_workout")));
    QCOMPARE(db->rankXp(pid), 350);
    QVERIFY(db->deleteSession(s.id));
    QCOMPARE(db->rankXp(pid), 50);                 // session XP is reversed with the session
    QVERIFY(db->addXp(pid, -500, QStringLiteral("decay")));
    QCOMPARE(db->rankXp(pid), 0);                  // never negative
}

void TstDatabase::questClaimIsIdempotent()
{
    const int pid = makeProfile();
    const QDate d(2026, 11, 20);
    QVERIFY(db->claimQuest(pid, QStringLiteral("d_sets15"), d, 120));
    QVERIFY(!db->claimQuest(pid, QStringLiteral("d_sets15"), d, 120));
    QCOMPARE(db->rankXp(pid), 120);
    QVERIFY(db->questClaims(pid, d).contains(QStringLiteral("d_sets15")));
    QCOMPARE(db->questClaimCount(pid), 1);
}

void TstDatabase::trophies()
{
    const int pid = makeProfile();
    QVERIFY(db->unlockTrophy(pid, QStringLiteral("league:wood_2"), QDateTime::currentDateTime()));
    QVERIFY(!db->unlockTrophy(pid, QStringLiteral("league:wood_2"), QDateTime::currentDateTime()));
    QCOMPARE(db->unseenTrophies(pid), QStringList{QStringLiteral("league:wood_2")});
    QVERIFY(db->markTrophiesSeen(pid));
    QVERIFY(db->unseenTrophies(pid).isEmpty());
    QCOMPARE(db->trophies(pid).size(), 1);
}

void TstDatabase::measurementsUpsert()
{
    const int pid = makeProfile();
    Measurement m; m.date = QDate(2026, 11, 1); m.weightKg = 80; m.waistCm = 85;
    QVERIFY(db->upsertMeasurement(pid, m));
    m.weightKg = 79.5;
    QVERIFY(db->upsertMeasurement(pid, m));
    const auto list = db->measurements(pid);
    QCOMPARE(list.size(), 1);
    QCOMPARE(list[0].weightKg, 79.5);
}

void TstDatabase::friendsAndDrafts()
{
    const int pid = makeProfile();
    FriendEntry f; f.syncId = QStringLiteral("abc"); f.displayName = QStringLiteral("Mihai"); f.rankXp = 9000; f.leagueIndex = 9;
    QVERIFY(db->upsertFriend(pid, f));
    f.rankXp = 9500;
    QVERIFY(db->upsertFriend(pid, f));
    QCOMPARE(db->friends(pid).size(), 1);
    QCOMPARE(db->friends(pid)[0].rankXp, 9500);
    QVERIFY(db->saveDraft(pid, QByteArrayLiteral("{\"a\":1}")));
    QCOMPARE(db->draft(pid), QByteArrayLiteral("{\"a\":1}"));
    QVERIFY(db->clearDraft(pid));
    QVERIFY(db->draft(pid).isEmpty());
}

void TstDatabase::customExerciseCannotShadowBuiltin()
{
    Exercise e = *ExerciseCatalog::builtin("deadlift");
    e.custom = true;
    QVERIFY(!db->upsertCustomExercise(e));
    Exercise mine;
    QString err;
    QVERIFY2(ExerciseCatalog::fromJson(QJsonObject{{"slug", "kettlebell_swing"}, {"name", "Kettlebell Swing"},
                                                   {"category", "compound"}, {"primary", QJsonArray{"glutes", "hamstrings"}},
                                                   {"weighted", true}, {"pose", "romanian_deadlift"}},
                                       &mine, &err), qPrintable(err));
    QVERIFY(db->upsertCustomExercise(mine));
    QVERIFY(mine.id > 0);
    QCOMPARE(db->exercises().size(), ExerciseCatalog::builtins().size() + 1);
}

QTEST_GUILESS_MAIN(TstDatabase)
#include "tst_database.moc"
