// src/db/database.cpp
#include "database.h"
#include "exercisecatalog.h"

#include <QFile>
#include <QJsonDocument>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

namespace mom {

namespace {
QString dateStr(const QDate &d) { return d.toString(Qt::ISODate); }
QDate dateFrom(const QVariant &v) { return QDate::fromString(v.toString(), Qt::ISODate); }
QVariant nullable(const QDate &d) { return d.isValid() ? QVariant(dateStr(d)) : QVariant(); }
// A default-constructed QString binds as SQL NULL; NOT NULL text columns need "".
QString nn(const QString &s) { return s.isNull() ? QStringLiteral("") : s; }
}

QString Database::iso(const QDateTime &dt) { return dt.toString(Qt::ISODateWithMs); }
QDateTime Database::fromIso(const QString &s) { return QDateTime::fromString(s, Qt::ISODateWithMs); }

Database::Database(const QString &connectionName) : m_connection(connectionName) {}

Database::~Database() { close(); }

bool Database::isOpen() const
{
    return QSqlDatabase::contains(m_connection) && QSqlDatabase::database(m_connection, false).isOpen();
}

bool Database::open(const QString &path, QString *error)
{
    if (isOpen()) return true;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connection);
        db.setDatabaseName(path);
        if (!db.open()) {
            m_lastError = db.lastError().text();
            if (error) *error = m_lastError;
            return false;
        }
    }
    exec(QStringLiteral("PRAGMA foreign_keys = ON"));
    exec(QStringLiteral("PRAGMA journal_mode = WAL"));    // crash-safe, readers don't block writer
    exec(QStringLiteral("PRAGMA synchronous = NORMAL"));
    if (!runSchema()) {
        if (error) *error = m_lastError;
        return false;
    }
    return true;
}

void Database::close()
{
    if (!QSqlDatabase::contains(m_connection)) return;
    {
        QSqlDatabase db = QSqlDatabase::database(m_connection, false);
        if (db.isOpen()) db.close();
    }
    QSqlDatabase::removeDatabase(m_connection);
}

bool Database::exec(const QString &sql)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    if (!q.exec(sql)) {
        m_lastError = q.lastError().text();
        return false;
    }
    return true;
}

bool Database::runSchema()
{
    QFile f(QStringLiteral(":/db/schema.sql"));
    if (!f.open(QIODevice::ReadOnly)) {
        m_lastError = QStringLiteral("schema.sql resource missing");
        return false;
    }
    QString sql = QString::fromUtf8(f.readAll());
    QStringList lines;
    for (const QString &line : sql.split('\n'))
        if (!line.trimmed().startsWith(QLatin1String("--"))) lines << line;
    sql = lines.join('\n');

    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    for (const QString &stmt : sql.split(';')) {
        const QString s = stmt.trimmed();
        if (s.isEmpty()) continue;
        if (!exec(s)) {
            db.rollback();
            return false;
        }
    }
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO meta(key, value) VALUES('schema_version', ?)"));
    q.addBindValue(kSchemaVersion);
    q.exec();
    return db.commit();
}

int Database::schemaVersion()
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    if (q.exec(QStringLiteral("SELECT value FROM meta WHERE key='schema_version'")) && q.next())
        return q.value(0).toInt();
    return 0;
}

// ---------------------------------------------------------------- profiles

static const char *kProfileCols =
    "id, username, display_name, password_hash, sync_id, birth_date, height_cm, weight_kg, goal, "
    "weekly_target, language, avatar_json, muscle_def_level, aura_level, pose_id, outfit_id, "
    "decay_checked_on, created_at";

Profile Database::readProfile(const QSqlQuery &q)
{
    Profile p;
    p.id = q.value(0).toInt();
    p.username = q.value(1).toString();
    p.displayName = q.value(2).toString();
    p.passwordHash = q.value(3).toString();
    p.syncId = q.value(4).toString();
    p.birthDate = dateFrom(q.value(5));
    p.heightCm = q.value(6).toDouble();
    p.weightKg = q.value(7).toDouble();
    p.goal = Goal(qBound(0, q.value(8).toInt(), 4));
    p.weeklyTargetDays = q.value(9).toInt();
    p.language = q.value(10).toString();
    p.look = AvatarLook::fromJson(QJsonDocument::fromJson(q.value(11).toByteArray()).object());
    p.look.muscleDefLevel = q.value(12).toInt();
    p.look.auraLevel = q.value(13).toInt();
    p.look.poseId = q.value(14).toInt();
    p.look.outfitId = q.value(15).toInt();
    p.decayCheckedOn = dateFrom(q.value(16));
    p.createdAt = fromIso(q.value(17).toString());
    return p;
}

QVector<Profile> Database::profiles()
{
    QVector<Profile> out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    if (!q.exec(QStringLiteral("SELECT %1 FROM profiles ORDER BY display_name COLLATE NOCASE")
                    .arg(QLatin1String(kProfileCols))))
        return out;
    while (q.next()) out.push_back(readProfile(q));
    return out;
}

std::optional<Profile> Database::profile(int id)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT %1 FROM profiles WHERE id = ?").arg(QLatin1String(kProfileCols)));
    q.addBindValue(id);
    if (q.exec() && q.next()) return readProfile(q);
    return std::nullopt;
}

std::optional<Profile> Database::profileByUsername(const QString &username)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT %1 FROM profiles WHERE username = ? COLLATE NOCASE")
                  .arg(QLatin1String(kProfileCols)));
    q.addBindValue(username.trimmed());
    if (q.exec() && q.next()) return readProfile(q);
    return std::nullopt;
}

int Database::createProfile(Profile p)
{
    if (p.syncId.isEmpty()) p.syncId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString now = iso(QDateTime::currentDateTime());
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral(
        "INSERT INTO profiles (username, display_name, password_hash, sync_id, birth_date, height_cm, "
        "weight_kg, goal, weekly_target, language, avatar_json, muscle_def_level, aura_level, pose_id, "
        "outfit_id, decay_checked_on, created_at, updated_at) "
        "VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)"));
    q.addBindValue(p.username.trimmed());
    q.addBindValue(nn(p.displayName.isEmpty() ? p.username.trimmed() : p.displayName));
    q.addBindValue(nn(p.passwordHash));
    q.addBindValue(p.syncId);
    q.addBindValue(nullable(p.birthDate));
    q.addBindValue(p.heightCm);
    q.addBindValue(p.weightKg);
    q.addBindValue(int(p.goal));
    q.addBindValue(p.weeklyTargetDays);
    q.addBindValue(nn(p.language));
    q.addBindValue(QString::fromUtf8(QJsonDocument(p.look.toJson()).toJson(QJsonDocument::Compact)));
    q.addBindValue(p.look.muscleDefLevel);
    q.addBindValue(p.look.auraLevel);
    q.addBindValue(p.look.poseId);
    q.addBindValue(p.look.outfitId);
    q.addBindValue(nullable(p.decayCheckedOn));
    q.addBindValue(now);
    q.addBindValue(now);
    if (!q.exec()) {
        m_lastError = q.lastError().text();
        return -1;
    }
    return q.lastInsertId().toInt();
}

bool Database::updateProfile(const Profile &p)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral(
        "UPDATE profiles SET display_name=?, password_hash=?, birth_date=?, height_cm=?, weight_kg=?, "
        "goal=?, weekly_target=?, language=?, avatar_json=?, muscle_def_level=?, aura_level=?, "
        "pose_id=?, outfit_id=?, decay_checked_on=?, updated_at=? WHERE id=?"));
    q.addBindValue(nn(p.displayName));
    q.addBindValue(nn(p.passwordHash));
    q.addBindValue(nullable(p.birthDate));
    q.addBindValue(p.heightCm);
    q.addBindValue(p.weightKg);
    q.addBindValue(int(p.goal));
    q.addBindValue(p.weeklyTargetDays);
    q.addBindValue(nn(p.language));
    q.addBindValue(QString::fromUtf8(QJsonDocument(p.look.toJson()).toJson(QJsonDocument::Compact)));
    q.addBindValue(p.look.muscleDefLevel);
    q.addBindValue(p.look.auraLevel);
    q.addBindValue(p.look.poseId);
    q.addBindValue(p.look.outfitId);
    q.addBindValue(nullable(p.decayCheckedOn));
    q.addBindValue(iso(QDateTime::currentDateTime()));
    q.addBindValue(p.id);
    if (!q.exec()) { m_lastError = q.lastError().text(); return false; }
    return q.numRowsAffected() == 1;
}

bool Database::deleteProfile(int id)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("DELETE FROM profiles WHERE id = ?"));
    q.addBindValue(id);
    return q.exec() && q.numRowsAffected() == 1;
}

// ---------------------------------------------------------------- exercises

bool Database::syncCatalog(const QVector<Exercise> &builtins)
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    QSqlQuery q(db);
    // Built-ins are re-written every launch so renamed/retuned entries propagate; ids stay stable.
    q.prepare(QStringLiteral(
        "INSERT INTO exercises(slug, json, custom) VALUES(?, ?, 0) "
        "ON CONFLICT(slug) DO UPDATE SET json = excluded.json WHERE custom = 0"));
    for (const Exercise &e : builtins) {
        q.addBindValue(e.slug);
        q.addBindValue(QString::fromUtf8(QJsonDocument(ExerciseCatalog::toJson(e)).toJson(QJsonDocument::Compact)));
        if (!q.exec()) {
            m_lastError = q.lastError().text();
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

QVector<Exercise> Database::exercises()
{
    QVector<Exercise> out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    if (!q.exec(QStringLiteral("SELECT id, slug, json, custom FROM exercises ORDER BY id"))) return out;
    while (q.next()) {
        Exercise e;
        const QString slug = q.value(1).toString();
        const bool custom = q.value(3).toBool();
        if (!custom && ExerciseCatalog::builtin(slug)) {
            e = *ExerciseCatalog::builtin(slug);     // translated names come from code
        } else {
            QString err;
            if (!ExerciseCatalog::fromJson(QJsonDocument::fromJson(q.value(2).toByteArray()).object(), &e, &err))
                continue;
        }
        e.id = q.value(0).toInt();
        e.custom = custom;
        out.push_back(e);
    }
    return out;
}

QHash<int, Exercise> Database::exercisesById()
{
    QHash<int, Exercise> map;
    for (const Exercise &e : exercises()) map.insert(e.id, e);
    return map;
}

bool Database::upsertCustomExercise(Exercise &e)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral(
        "INSERT INTO exercises(slug, json, custom) VALUES(?, ?, 1) "
        "ON CONFLICT(slug) DO UPDATE SET json = excluded.json WHERE custom = 1"));
    q.addBindValue(e.slug);
    q.addBindValue(QString::fromUtf8(QJsonDocument(ExerciseCatalog::toJson(e)).toJson(QJsonDocument::Compact)));
    if (!q.exec()) { m_lastError = q.lastError().text(); return false; }
    QSqlQuery id(QSqlDatabase::database(m_connection));
    id.prepare(QStringLiteral("SELECT id FROM exercises WHERE slug = ? AND custom = 1"));
    id.addBindValue(e.slug);
    if (id.exec() && id.next()) { e.id = id.value(0).toInt(); return true; }
    m_lastError = QStringLiteral("slug %1 is reserved by a built-in exercise").arg(e.slug);
    return false;
}

// ---------------------------------------------------------------- sessions

int Database::insertSession(WorkoutSession &s)
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    if (s.uuid.isEmpty()) s.uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    db.transaction();
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO sessions(uuid, profile_id, mode, started_at, ended_at, xp, streak_mult, "
        "consistency_bonus, volume_kg, notes, updated_at) VALUES(?,?,?,?,?,?,?,?,?,?,?)"));
    q.addBindValue(s.uuid);
    q.addBindValue(s.profileId);
    q.addBindValue(modeKey(s.mode));
    q.addBindValue(iso(s.startedAt));
    q.addBindValue(s.endedAt.isValid() ? QVariant(iso(s.endedAt)) : QVariant());
    q.addBindValue(s.xp);
    q.addBindValue(s.streakMultiplier);
    q.addBindValue(s.consistencyBonus);
    q.addBindValue(s.totalVolumeKg);
    q.addBindValue(nn(s.notes));
    q.addBindValue(iso(QDateTime::currentDateTime()));
    if (!q.exec()) {
        m_lastError = q.lastError().text();
        db.rollback();
        return -1;
    }
    s.id = q.lastInsertId().toInt();

    QSqlQuery ins(db);
    ins.prepare(QStringLiteral(
        "INSERT INTO session_sets(session_id, exercise_id, set_index, reps, weight_kg, form_score, "
        "score, completed_at) VALUES(?,?,?,?,?,?,?,?)"));
    for (SetEntry &set : s.sets) {
        ins.addBindValue(s.id);
        ins.addBindValue(set.exerciseId);
        ins.addBindValue(set.setIndex);
        ins.addBindValue(set.reps);
        ins.addBindValue(set.weightKg);
        ins.addBindValue(set.formScore);
        ins.addBindValue(set.score);
        ins.addBindValue(iso(set.completedAt.isValid() ? set.completedAt : s.startedAt));
        if (!ins.exec()) {
            m_lastError = ins.lastError().text();
            db.rollback();
            return -1;
        }
        set.id = ins.lastInsertId().toInt();
    }
    if (!db.commit()) { m_lastError = db.lastError().text(); return -1; }
    return s.id;
}

QVector<WorkoutSession> Database::sessions(int profileId, const QDate &from, const QDate &to, bool withSets)
{
    QVector<WorkoutSession> out;
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    QSqlQuery q(db);
    QString sql = QStringLiteral(
        "SELECT id, uuid, mode, started_at, ended_at, xp, streak_mult, consistency_bonus, volume_kg, notes "
        "FROM sessions WHERE profile_id = ?");
    if (from.isValid()) sql += QStringLiteral(" AND started_at >= ?");
    if (to.isValid()) sql += QStringLiteral(" AND started_at < ?");
    sql += QStringLiteral(" ORDER BY started_at");
    q.prepare(sql);
    q.addBindValue(profileId);
    if (from.isValid()) q.addBindValue(dateStr(from));
    if (to.isValid()) q.addBindValue(dateStr(to.addDays(1)));
    if (!q.exec()) { m_lastError = q.lastError().text(); return out; }

    QHash<int, int> indexById;
    while (q.next()) {
        WorkoutSession s;
        s.id = q.value(0).toInt();
        s.uuid = q.value(1).toString();
        s.profileId = profileId;
        s.mode = modeFromKey(q.value(2).toString());
        s.startedAt = fromIso(q.value(3).toString());
        s.endedAt = fromIso(q.value(4).toString());
        s.xp = q.value(5).toLongLong();
        s.streakMultiplier = q.value(6).toDouble();
        s.consistencyBonus = q.value(7).toDouble();
        s.totalVolumeKg = q.value(8).toDouble();
        s.notes = q.value(9).toString();
        indexById.insert(s.id, int(out.size()));
        out.push_back(s);
    }
    if (!withSets || out.isEmpty()) return out;

    QSqlQuery sq(db);
    QString setSql = QStringLiteral(
        "SELECT ss.id, ss.session_id, ss.exercise_id, e.slug, ss.set_index, ss.reps, ss.weight_kg, "
        "ss.form_score, ss.score, ss.completed_at FROM session_sets ss "
        "JOIN sessions s ON s.id = ss.session_id JOIN exercises e ON e.id = ss.exercise_id "
        "WHERE s.profile_id = ?");
    if (from.isValid()) setSql += QStringLiteral(" AND s.started_at >= ?");
    if (to.isValid()) setSql += QStringLiteral(" AND s.started_at < ?");
    setSql += QStringLiteral(" ORDER BY ss.session_id, ss.set_index");
    sq.prepare(setSql);
    sq.addBindValue(profileId);
    if (from.isValid()) sq.addBindValue(dateStr(from));
    if (to.isValid()) sq.addBindValue(dateStr(to.addDays(1)));
    if (!sq.exec()) return out;
    while (sq.next()) {
        const int sid = sq.value(1).toInt();
        if (!indexById.contains(sid)) continue;
        SetEntry e;
        e.id = sq.value(0).toInt();
        e.exerciseId = sq.value(2).toInt();
        e.exerciseSlug = sq.value(3).toString();
        e.setIndex = sq.value(4).toInt();
        e.reps = sq.value(5).toInt();
        e.weightKg = sq.value(6).toDouble();
        e.formScore = sq.value(7).toInt();
        e.score = sq.value(8).toDouble();
        e.completedAt = fromIso(sq.value(9).toString());
        out[indexById.value(sid)].sets.push_back(e);
    }
    return out;
}

bool Database::deleteSession(int sessionId)
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT profile_id, uuid FROM sessions WHERE id = ?"));
    q.addBindValue(sessionId);
    if (!q.exec() || !q.next()) { db.rollback(); return false; }
    const int profileId = q.value(0).toInt();
    const QString uuid = q.value(1).toString();
    QSqlQuery d(db);
    d.prepare(QStringLiteral("DELETE FROM xp_ledger WHERE profile_id = ? AND reason = 'session' AND ref = ?"));
    d.addBindValue(profileId);
    d.addBindValue(uuid);
    d.exec();
    QSqlQuery del(db);
    del.prepare(QStringLiteral("DELETE FROM sessions WHERE id = ?"));
    del.addBindValue(sessionId);
    if (!del.exec()) { db.rollback(); return false; }
    return db.commit();
}

QVector<QDate> Database::activeDays(int profileId)
{
    QVector<QDate> out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT DISTINCT substr(started_at, 1, 10) FROM sessions WHERE profile_id = ? ORDER BY 1"));
    q.addBindValue(profileId);
    if (!q.exec()) return out;
    while (q.next()) out.push_back(QDate::fromString(q.value(0).toString(), Qt::ISODate));
    return out;
}

QVector<SetEntry> Database::lastSetsFor(int profileId, int exerciseId)
{
    QVector<SetEntry> out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral(
        "SELECT ss.id, ss.set_index, ss.reps, ss.weight_kg, ss.form_score, ss.score, ss.completed_at "
        "FROM session_sets ss WHERE ss.exercise_id = ? AND ss.session_id = ("
        "  SELECT s.id FROM sessions s JOIN session_sets x ON x.session_id = s.id "
        "  WHERE s.profile_id = ? AND x.exercise_id = ? ORDER BY s.started_at DESC LIMIT 1) "
        "ORDER BY ss.set_index"));
    q.addBindValue(exerciseId);
    q.addBindValue(profileId);
    q.addBindValue(exerciseId);
    if (!q.exec()) return out;
    while (q.next()) {
        SetEntry e;
        e.id = q.value(0).toInt();
        e.exerciseId = exerciseId;
        e.setIndex = q.value(1).toInt();
        e.reps = q.value(2).toInt();
        e.weightKg = q.value(3).toDouble();
        e.formScore = q.value(4).toInt();
        e.score = q.value(5).toDouble();
        e.completedAt = fromIso(q.value(6).toString());
        out.push_back(e);
    }
    return out;
}

QMap<QDate, qint64> Database::xpByDay(int profileId, const QDate &from)
{
    QMap<QDate, qint64> out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral(
        "SELECT substr(started_at, 1, 10), SUM(xp) FROM sessions WHERE profile_id = ? AND started_at >= ? GROUP BY 1"));
    q.addBindValue(profileId);
    q.addBindValue(dateStr(from));
    if (!q.exec()) return out;
    while (q.next()) out.insert(QDate::fromString(q.value(0).toString(), Qt::ISODate), q.value(1).toLongLong());
    return out;
}

// ---------------------------------------------------------------- ledger

bool Database::addXp(int profileId, qint64 delta, const QString &reason, const QString &ref, const QDateTime &at)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT INTO xp_ledger(profile_id, at, delta, reason, ref) VALUES(?,?,?,?,?)"));
    q.addBindValue(profileId);
    q.addBindValue(iso(at));
    q.addBindValue(delta);
    q.addBindValue(nn(reason));
    q.addBindValue(nn(ref));
    if (!q.exec()) { m_lastError = q.lastError().text(); return false; }
    return true;
}

qint64 Database::rankXp(int profileId)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT COALESCE(SUM(delta), 0) FROM xp_ledger WHERE profile_id = ?"));
    q.addBindValue(profileId);
    if (q.exec() && q.next()) return qMax<qint64>(0, q.value(0).toLongLong());
    return 0;
}

QVector<XpLedgerEntry> Database::ledger(int profileId, int limit)
{
    QVector<XpLedgerEntry> out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT at, delta, reason FROM xp_ledger WHERE profile_id = ? ORDER BY at DESC LIMIT ?"));
    q.addBindValue(profileId);
    q.addBindValue(limit);
    if (!q.exec()) return out;
    while (q.next()) out.push_back({fromIso(q.value(0).toString()), q.value(1).toLongLong(), q.value(2).toString()});
    return out;
}

// ---------------------------------------------------------------- measurements

bool Database::upsertMeasurement(int profileId, const Measurement &m)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral(
        "INSERT INTO measurements(profile_id, date, weight_kg, waist_cm, arm_cm, chest_cm, body_fat) "
        "VALUES(?,?,?,?,?,?,?) ON CONFLICT(profile_id, date) DO UPDATE SET weight_kg=excluded.weight_kg, "
        "waist_cm=excluded.waist_cm, arm_cm=excluded.arm_cm, chest_cm=excluded.chest_cm, body_fat=excluded.body_fat"));
    q.addBindValue(profileId);
    q.addBindValue(dateStr(m.date));
    q.addBindValue(m.weightKg);
    q.addBindValue(m.waistCm);
    q.addBindValue(m.armCm);
    q.addBindValue(m.chestCm);
    q.addBindValue(m.bodyFatPct);
    if (!q.exec()) { m_lastError = q.lastError().text(); return false; }
    return true;
}

QVector<Measurement> Database::measurements(int profileId)
{
    QVector<Measurement> out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT id, date, weight_kg, waist_cm, arm_cm, chest_cm, body_fat FROM measurements "
                             "WHERE profile_id = ? ORDER BY date"));
    q.addBindValue(profileId);
    if (!q.exec()) return out;
    while (q.next()) {
        Measurement m;
        m.id = q.value(0).toInt();
        m.date = dateFrom(q.value(1));
        m.weightKg = q.value(2).toDouble();
        m.waistCm = q.value(3).toDouble();
        m.armCm = q.value(4).toDouble();
        m.chestCm = q.value(5).toDouble();
        m.bodyFatPct = q.value(6).toDouble();
        out.push_back(m);
    }
    return out;
}

bool Database::deleteMeasurement(int id)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("DELETE FROM measurements WHERE id = ?"));
    q.addBindValue(id);
    return q.exec();
}

// ---------------------------------------------------------------- trophies

QHash<QString, QDateTime> Database::trophies(int profileId)
{
    QHash<QString, QDateTime> out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT trophy_key, unlocked_at FROM trophies WHERE profile_id = ?"));
    q.addBindValue(profileId);
    if (!q.exec()) return out;
    while (q.next()) out.insert(q.value(0).toString(), fromIso(q.value(1).toString()));
    return out;
}

bool Database::unlockTrophy(int profileId, const QString &key, const QDateTime &at)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT OR IGNORE INTO trophies(profile_id, trophy_key, unlocked_at, seen) VALUES(?,?,?,0)"));
    q.addBindValue(profileId);
    q.addBindValue(key);
    q.addBindValue(iso(at));
    return q.exec() && q.numRowsAffected() == 1;
}

QStringList Database::unseenTrophies(int profileId)
{
    QStringList out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT trophy_key FROM trophies WHERE profile_id = ? AND seen = 0 ORDER BY unlocked_at"));
    q.addBindValue(profileId);
    if (!q.exec()) return out;
    while (q.next()) out << q.value(0).toString();
    return out;
}

bool Database::markTrophiesSeen(int profileId)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("UPDATE trophies SET seen = 1 WHERE profile_id = ?"));
    q.addBindValue(profileId);
    return q.exec();
}

// ---------------------------------------------------------------- quests

QSet<QString> Database::questClaims(int profileId, const QDate &periodStart)
{
    QSet<QString> out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT quest_key FROM quest_claims WHERE profile_id = ? AND period_start = ?"));
    q.addBindValue(profileId);
    q.addBindValue(dateStr(periodStart));
    if (!q.exec()) return out;
    while (q.next()) out.insert(q.value(0).toString());
    return out;
}

int Database::questClaimCount(int profileId)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT COUNT(*) FROM quest_claims WHERE profile_id = ?"));
    q.addBindValue(profileId);
    return (q.exec() && q.next()) ? q.value(0).toInt() : 0;
}

bool Database::claimQuest(int profileId, const QString &key, const QDate &periodStart, int xp)
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR IGNORE INTO quest_claims(profile_id, quest_key, period_start, xp, claimed_at) VALUES(?,?,?,?,?)"));
    q.addBindValue(profileId);
    q.addBindValue(key);
    q.addBindValue(dateStr(periodStart));
    q.addBindValue(xp);
    q.addBindValue(iso(QDateTime::currentDateTime()));
    if (!q.exec() || q.numRowsAffected() != 1) { db.rollback(); return false; }
    if (!addXp(profileId, xp, QStringLiteral("quest"), key + QLatin1Char('@') + dateStr(periodStart))) {
        db.rollback();
        return false;
    }
    return db.commit();
}

// ---------------------------------------------------------------- friends

QVector<FriendEntry> Database::friends(int profileId)
{
    QVector<FriendEntry> out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT sync_id, display_name, league_index, rank_xp, streak, avatar_json, updated_at "
                             "FROM friends WHERE profile_id = ? ORDER BY rank_xp DESC"));
    q.addBindValue(profileId);
    if (!q.exec()) return out;
    while (q.next()) {
        FriendEntry f;
        f.syncId = q.value(0).toString();
        f.displayName = q.value(1).toString();
        f.leagueIndex = q.value(2).toInt();
        f.rankXp = q.value(3).toLongLong();
        f.streak = q.value(4).toInt();
        f.look = AvatarLook::fromJson(QJsonDocument::fromJson(q.value(5).toByteArray()).object());
        f.updatedAt = fromIso(q.value(6).toString());
        out.push_back(f);
    }
    return out;
}

bool Database::upsertFriend(int profileId, const FriendEntry &f)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral(
        "INSERT INTO friends(profile_id, sync_id, display_name, league_index, rank_xp, streak, avatar_json, updated_at) "
        "VALUES(?,?,?,?,?,?,?,?) ON CONFLICT(profile_id, sync_id) DO UPDATE SET display_name=excluded.display_name, "
        "league_index=excluded.league_index, rank_xp=excluded.rank_xp, streak=excluded.streak, "
        "avatar_json=excluded.avatar_json, updated_at=excluded.updated_at"));
    q.addBindValue(profileId);
    q.addBindValue(f.syncId);
    q.addBindValue(nn(f.displayName));
    q.addBindValue(f.leagueIndex);
    q.addBindValue(f.rankXp);
    q.addBindValue(f.streak);
    q.addBindValue(QString::fromUtf8(QJsonDocument(f.look.toJson()).toJson(QJsonDocument::Compact)));
    q.addBindValue(iso(f.updatedAt.isValid() ? f.updatedAt : QDateTime::currentDateTime()));
    if (!q.exec()) { m_lastError = q.lastError().text(); return false; }
    return true;
}

bool Database::removeFriend(int profileId, const QString &syncId)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("DELETE FROM friends WHERE profile_id = ? AND sync_id = ?"));
    q.addBindValue(profileId);
    q.addBindValue(syncId);
    return q.exec();
}

// ---------------------------------------------------------------- drafts

bool Database::saveDraft(int profileId, const QByteArray &json)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT INTO session_drafts(profile_id, json, updated_at) VALUES(?,?,?) "
                             "ON CONFLICT(profile_id) DO UPDATE SET json=excluded.json, updated_at=excluded.updated_at"));
    q.addBindValue(profileId);
    q.addBindValue(QString::fromUtf8(json));
    q.addBindValue(iso(QDateTime::currentDateTime()));
    return q.exec();
}

QByteArray Database::draft(int profileId)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT json FROM session_drafts WHERE profile_id = ?"));
    q.addBindValue(profileId);
    if (q.exec() && q.next()) return q.value(0).toString().toUtf8();
    return {};
}

bool Database::clearDraft(int profileId)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("DELETE FROM session_drafts WHERE profile_id = ?"));
    q.addBindValue(profileId);
    return q.exec();
}

} // namespace mom
