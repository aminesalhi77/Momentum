// src/services/appcontext.cpp — AccountService, WorkoutService and AppContext.
#include "appcontext.h"
#include "cloudservice.h"
#include "appsettings.h"
#include "achievements.h"
#include "leagues.h"
#include "passwordhasher.h"
#include "rankingservice.h"
#include "soundservice.h"
#include "syncservice.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QFileInfo>
#include <QCoreApplication>
#include <QUuid>

namespace mom {

// ================================================================ AccountService

AccountService::AccountService(DbExecutor *db, QObject *parent) : QObject(parent), m_db(db) {}

QString AccountService::validateUsername(const QString &u)
{
    static const QRegularExpression rx(QStringLiteral("^[A-Za-z0-9_.-]{3,24}$"));
    if (!rx.match(u.trimmed()).hasMatch()) return tr("Username: 3–24 letters, digits, dot, dash or underscore.");
    return {};
}

QString AccountService::validatePassword(const QString &pw)
{
    if (pw.size() < 8) return tr("Password must be at least 8 characters.");
    return {};
}

QFuture<QVector<Profile>> AccountService::profiles()
{
    return m_db->run([](Database &db) { return db.profiles(); });
}

QFuture<QPair<int, QString>> AccountService::create(Profile p, const QString &password)
{
    return m_db->run([p, password](Database &db) mutable -> QPair<int, QString> {
        if (QString e = validateUsername(p.username); !e.isEmpty()) return {-1, e};
        if (QString e = validatePassword(password); !e.isEmpty()) return {-1, e};
        if (db.profileByUsername(p.username)) return {-1, tr("That username is already used on this device.")};
        p.passwordHash = PasswordHasher::hash(password);
        p.decayCheckedOn = QDate::currentDate();
        const int id = db.createProfile(p);
        if (id < 0) return {-1, db.lastError()};
        db.unlockTrophy(id, Achievements::leagueTrophyKey(0), QDateTime::currentDateTime());
        return {id, QString()};
    });
}

QFuture<std::optional<Profile>> AccountService::login(const QString &username, const QString &password)
{
    return m_db->run([username, password](Database &db) -> std::optional<Profile> {
        auto p = db.profileByUsername(username);
        if (!p) return std::nullopt;
        if (p->passwordHash.isEmpty()) return p;                 // local profile without a password
        if (!PasswordHasher::verify(password, p->passwordHash)) return std::nullopt;
        return p;
    });
}

QFuture<std::optional<Profile>> AccountService::startupProfile(const QString &lastUser, bool trustDevice)
{
    return m_db->run([lastUser, trustDevice](Database &db) -> std::optional<Profile> {
        const QVector<Profile> all = db.profiles();
        auto open = [&](const Profile &p) { return trustDevice || p.passwordHash.isEmpty(); };
        for (const Profile &p : all)
            if (p.username == lastUser) return open(p) ? std::optional<Profile>(p) : std::nullopt;
        if (all.size() == 1) return open(all.first()) ? std::optional<Profile>(all.first()) : std::nullopt;
        if (!all.isEmpty()) return std::nullopt;
        // first launch: a local profile, no password; the user can personalise it later
        Profile p;
        p.username = QStringLiteral("athlete");
        p.displayName = tr("Athlete");
        p.decayCheckedOn = QDate::currentDate();
        const int id = db.createProfile(p);
        if (id < 0) return std::nullopt;
        db.unlockTrophy(id, Achievements::leagueTrophyKey(0), QDateTime::currentDateTime());
        return db.profileByUsername(p.username);
    });
}

QFuture<QString> AccountService::setPassword(int profileId, const QString &password)
{
    return m_db->run([profileId, password](Database &db) -> QString {
        auto p = db.profile(profileId);
        if (!p) return tr("Profile not found.");
        if (!password.isEmpty())
            if (QString e = validatePassword(password); !e.isEmpty()) return e;
        p->passwordHash = password.isEmpty() ? QString() : PasswordHasher::hash(password);
        return db.updateProfile(*p) ? QString() : db.lastError();
    });
}

QFuture<bool> AccountService::update(const Profile &p)
{
    return m_db->run([p](Database &db) { return db.updateProfile(p); });
}

QFuture<bool> AccountService::remove(int id)
{
    return m_db->run([id](Database &db) { return db.deleteProfile(id); });
}

QFuture<QString> AccountService::exportProfile(int id, const QString &path)
{
    return m_db->run([id, path](Database &db) -> QString {
        auto p = db.profile(id);
        if (!p) return tr("Profile not found.");
        QJsonArray sessions, measurements, trophies;
        const auto exById = db.exercisesById();
        for (const WorkoutSession &s : db.sessions(id)) {
            QJsonArray sets;
            for (const SetEntry &e : s.sets)
                sets.append(QJsonObject{{"exercise", exById.value(e.exerciseId).slug}, {"reps", e.reps},
                                        {"weightKg", e.weightKg}, {"form", e.formScore}});
            sessions.append(QJsonObject{{"uuid", s.uuid}, {"mode", modeKey(s.mode)},
                                        {"startedAt", s.startedAt.toString(Qt::ISODate)},
                                        {"endedAt", s.endedAt.toString(Qt::ISODate)}, {"xp", double(s.xp)},
                                        {"volumeKg", s.totalVolumeKg}, {"sets", sets}});
        }
        for (const Measurement &m : db.measurements(id))
            measurements.append(QJsonObject{{"date", m.date.toString(Qt::ISODate)}, {"weightKg", m.weightKg},
                                            {"waistCm", m.waistCm}, {"armCm", m.armCm}, {"chestCm", m.chestCm},
                                            {"bodyFat", m.bodyFatPct}});
        const auto tro = db.trophies(id);
        for (auto it = tro.begin(); it != tro.end(); ++it)
            trophies.append(QJsonObject{{"key", it.key()}, {"at", it.value().toString(Qt::ISODate)}});
        const QJsonObject root{
            {"fitprofile", 1}, {"app", "Momentum"}, {"exportedAt", QDateTime::currentDateTime().toString(Qt::ISODate)},
            {"profile", QJsonObject{{"username", p->username}, {"displayName", p->displayName},
                                    {"heightCm", p->heightCm}, {"weightKg", p->weightKg}, {"goal", int(p->goal)},
                                    {"birthDate", p->birthDate.toString(Qt::ISODate)}, {"look", p->look.toJson()},
                                    {"rankXp", double(db.rankXp(id))}}},
            {"sessions", sessions}, {"measurements", measurements}, {"trophies", trophies}};
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return f.errorString();
        f.write(QJsonDocument(root).toJson());
        return {};
    });
}

QFuture<QPair<int, QString>> AccountService::importProfile(const QString &path, const QString &newPassword)
{
    return m_db->run([path, newPassword](Database &db) -> QPair<int, QString> {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return {-1, f.errorString()};
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        if (root.value("fitprofile").toInt() != 1) return {-1, tr("Not a .fitprofile file.")};
        if (!newPassword.isEmpty())                                   // passwords are optional
            if (QString e = validatePassword(newPassword); !e.isEmpty()) return {-1, e};
        const QJsonObject po = root.value("profile").toObject();
        Profile p;
        p.username = po.value("username").toString();
        if (!validateUsername(p.username).isEmpty()) p.username = QStringLiteral("imported");
        for (int n = 2; db.profileByUsername(p.username); ++n) p.username = po.value("username").toString() + QString::number(n);
        p.displayName = po.value("displayName").toString(p.username);
        p.heightCm = po.value("heightCm").toDouble(175);
        p.weightKg = po.value("weightKg").toDouble(75);
        p.goal = Goal(qBound(0, po.value("goal").toInt(4), 4));
        p.birthDate = QDate::fromString(po.value("birthDate").toString(), Qt::ISODate);
        p.look = AvatarLook::fromJson(po.value("look").toObject());
        p.passwordHash = newPassword.isEmpty() ? QString() : PasswordHasher::hash(newPassword);
        p.decayCheckedOn = QDate::currentDate();
        const int id = db.createProfile(p);
        if (id < 0) return {-1, db.lastError()};
        QHash<QString, int> idBySlug;
        for (const Exercise &e : db.exercises()) idBySlug.insert(e.slug, e.id);
        for (const QJsonValue &v : root.value("sessions").toArray()) {
            const QJsonObject so = v.toObject();
            WorkoutSession s;
            s.profileId = id;
            s.mode = modeFromKey(so.value("mode").toString());
            s.startedAt = QDateTime::fromString(so.value("startedAt").toString(), Qt::ISODate);
            s.endedAt = QDateTime::fromString(so.value("endedAt").toString(), Qt::ISODate);
            s.xp = qint64(so.value("xp").toDouble());
            s.totalVolumeKg = so.value("volumeKg").toDouble();
            for (const QJsonValue &sv : so.value("sets").toArray()) {
                const QJsonObject e = sv.toObject();
                if (!idBySlug.contains(e.value("exercise").toString())) continue;
                SetEntry set;
                set.exerciseId = idBySlug.value(e.value("exercise").toString());
                set.reps = e.value("reps").toInt();
                set.weightKg = e.value("weightKg").toDouble();
                set.formScore = e.value("form").toInt();
                set.completedAt = s.startedAt;
                s.sets.push_back(set);
            }
            if (db.insertSession(s) > 0) db.addXp(id, s.xp, QStringLiteral("session"), s.uuid, s.startedAt);
        }
        for (const QJsonValue &v : root.value("measurements").toArray()) {
            const QJsonObject m = v.toObject();
            Measurement x;
            x.date = QDate::fromString(m.value("date").toString(), Qt::ISODate);
            x.weightKg = m.value("weightKg").toDouble();
            x.waistCm = m.value("waistCm").toDouble();
            x.armCm = m.value("armCm").toDouble();
            x.chestCm = m.value("chestCm").toDouble();
            x.bodyFatPct = m.value("bodyFat").toDouble();
            if (x.date.isValid()) db.upsertMeasurement(id, x);
        }
        TrophyService::evaluateAndUnlock(db, id, QDate::currentDate());
        db.markTrophiesSeen(id);
        return {id, QString()};
    });
}

// ================================================================ WorkoutService

WorkoutService::WorkoutService(DbExecutor *db, QObject *parent) : QObject(parent), m_db(db) {}

void WorkoutService::start(int profileId, const ActiveWorkout &w)
{
    m_profileId = profileId;
    m_active = w;
    if (m_active.uuid.isEmpty()) m_active.uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (!m_active.startedAt.isValid()) m_active.startedAt = QDateTime::currentDateTime();
    autosave();
    emit changed();
}

void WorkoutService::resume(int profileId, const ActiveWorkout &w)
{
    m_profileId = profileId;
    m_active = w;
    emit changed();
}

void WorkoutService::logSet(const SetEntry &s)
{
    m_active.done.push_back(s);
    autosave();
    emit changed();
}

void WorkoutService::undoLastSet()
{
    if (m_active.done.isEmpty()) return;
    m_active.done.removeLast();
    autosave();
    emit changed();
}

void WorkoutService::setCurrentItem(int i)
{
    m_active.currentItem = qBound(0, i, int(m_active.plan.size()) - 1);
    autosave();
    emit changed();
}

void WorkoutService::autosave()
{
    if (m_profileId < 0 || !m_active.isValid()) return;
    const QByteArray json = QJsonDocument(m_active.toJson()).toJson(QJsonDocument::Compact);
    const int pid = m_profileId;
    m_db->run([pid, json](Database &db) { return db.saveDraft(pid, json); });
}

void WorkoutService::discard()
{
    const int pid = m_profileId;
    m_active = ActiveWorkout();
    if (pid >= 0) m_db->run([pid](Database &db) { return db.clearDraft(pid); });
    emit changed();
}

QFuture<ActiveWorkout> WorkoutService::loadDraft(int profileId)
{
    return m_db->run([profileId](Database &db) {
        const QByteArray json = db.draft(profileId);
        return json.isEmpty() ? ActiveWorkout() : ActiveWorkout::fromJson(QJsonDocument::fromJson(json).object());
    });
}

QFuture<SessionResult> WorkoutService::finish()
{
    const ActiveWorkout w = m_active;
    const int pid = m_profileId;
    m_active = ActiveWorkout();
    emit changed();
    return m_db->run([w, pid](Database &db) { return WorkoutPipeline::finish(db, pid, w, QDateTime::currentDateTime()); });
}

// ================================================================ AppContext

AppContext::AppContext(QObject *parent) : QObject(parent)
{
    qRegisterMetaType<mom::SessionResult>("mom::SessionResult");
    m_settings = new AppSettings(this);
    m_db = std::make_unique<DbExecutor>();
    m_accounts = new AccountService(m_db.get(), this);
    m_workouts = new WorkoutService(m_db.get(), this);
    m_sync = new SyncService(this);
    m_sync->setBackend(std::make_shared<LocalFileSyncBackend>(m_settings->syncFolder()));
    m_cloud = new CloudService(m_settings, this);
    connect(m_cloud, &CloudService::message, this, &AppContext::toast);
    connect(m_cloud, &CloudService::signedInChanged, this, [this] { refreshSyncBackend([this] { publishCard(); }); });
    m_sound = new SoundService(dataDir(), this);
    m_sound->setEnabled(m_settings->sound());
    m_sound->setVolume(m_settings->volume());
    m_sound->setVoiceEnabled(m_settings->coachVoice());
    m_sound->setDuckMusic(m_settings->duckMusic());
    m_sound->setVoiceLocale(m_settings->language());
    connect(m_settings, &AppSettings::changed, this, [this](const QString &key) {
        if (key == QLatin1String("sync/folder") && !m_cloud->signedIn())
            m_sync->setBackend(std::make_shared<LocalFileSyncBackend>(m_settings->syncFolder()));
        if (key.startsWith(QLatin1String("sound/")) || key.startsWith(QLatin1String("audio/"))) {
            m_sound->setEnabled(m_settings->sound());
            m_sound->setVolume(m_settings->volume());
            m_sound->setVoiceEnabled(m_settings->coachVoice());
            m_sound->setDuckMusic(m_settings->duckMusic());
        }
    });
}

AppContext::~AppContext()
{
    if (m_workouts->active()) m_workouts->autosave();
    m_db->flush();
}

QString AppContext::dataDir() const
{
    const QString d = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Momentum");
    QDir().mkpath(d);
    return d;
}

QFuture<bool> AppContext::open(const QString &dbPath)
{
    backupBeforeUpgrade(dbPath);
    return m_db->open(dbPath);
}

// Before a new app version touches the database for the first time, keep a copy of it
// (<data>/backups, newest three kept). A bad migration can then never lose anyone's history.
QString AppContext::backupBeforeUpgrade(const QString &dbPath)
{
    const QString current = QCoreApplication::applicationVersion();
    const QString seen = m_settings->appVersionSeen();
    if (seen == current) return {};
    m_settings->setAppVersionSeen(current);
    if (!QFile::exists(dbPath) || QFileInfo(dbPath).size() == 0) return {};
    const QString dir = dataDir() + QStringLiteral("/backups");
    QDir().mkpath(dir);
    const QString target = QStringLiteral("%1/momentum-%2-%3.db")
                               .arg(dir, seen.isEmpty() ? QStringLiteral("before-") + current : seen,
                                    QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmm")));
    if (!QFile::copy(dbPath, target)) return {};
    QFileInfoList old = QDir(dir).entryInfoList({QStringLiteral("momentum-*.db")}, QDir::Files, QDir::Time);
    for (int i = 3; i < old.size(); ++i) QFile::remove(old[i].absoluteFilePath());
    return target;
}

void AppContext::signIn(const Profile &p)
{
    m_profileId = p.id;
    m_snapshot = RankSnapshot();
    m_snapshot.profile = p;
    m_settings->setLastUser(p.username);
    emit signedInChanged(true);
    refresh();
}

void AppContext::signOut()
{
    if (m_workouts->active()) m_workouts->autosave();
    m_profileId = -1;
    m_snapshot = RankSnapshot();
    emit signedInChanged(false);
}

void AppContext::refresh()
{
    if (m_profileId < 0) return;
    const int pid = m_profileId;
    const quint64 serial = ++m_refreshSerial;
    m_db->run([pid](Database &db) { return RankingService::loadSnapshot(db, pid, QDate::currentDate()); })
        .then(this, [this, serial, pid](const RankSnapshot &s) {
            if (serial != m_refreshSerial || pid != m_profileId || !s.valid) return;   // stale
            const bool firstLoad = !m_snapshot.valid;
            m_snapshot = s;
            emit snapshotChanged();
            if (firstLoad && s.decayLost > 0)
                emit toast(tr("%1 XP decayed after %2 days away. Train today to stop the slide.").arg(s.decayLost).arg(s.daysInactive));
        });
}

void AppContext::saveProfile(const Profile &p)
{
    m_accounts->update(p).then(this, [this](bool) { refresh(); });
}

void AppContext::markTrophiesSeen()
{
    const int pid = m_profileId;
    if (pid < 0) return;
    m_db->run([pid](Database &db) { return db.markTrophiesSeen(pid); });
    m_snapshot.unseenTrophies.clear();
}

RankCardData AppContext::card() const
{
    RankCardData c;
    c.syncId = m_snapshot.profile.syncId;
    c.displayName = m_snapshot.profile.displayName;
    c.leagueIndex = m_snapshot.leagueIndex;
    c.rankXp = m_snapshot.rankXp;
    c.streak = m_snapshot.streak.current;
    c.bestStreak = m_snapshot.streak.best;
    c.trophies = int(m_snapshot.trophies.size());
    c.look = m_snapshot.profile.look;
    c.updatedAt = QDateTime::currentDateTime();
    return c;
}

void AppContext::publishCard()
{
    if (!m_snapshot.valid) return;
    if (m_cloud->signedIn()) refreshSyncBackend([this] { m_sync->publish(card()); });
    else m_sync->publish(card());
}

void AppContext::refreshSyncBackend(std::function<void()> then)
{
    if (m_cloud->configured() && m_cloud->signedIn()) {
        m_cloud->withFreshToken([this, then] {
            m_sync->setBackend(m_cloud->syncBackend());
            if (then) then();
        });
        return;
    }
    m_sync->setBackend(std::make_shared<LocalFileSyncBackend>(m_settings->syncFolder()));
    if (then) then();
}

} // namespace mom
