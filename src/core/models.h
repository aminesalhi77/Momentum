// src/core/models.h — plain value types shared by every layer (Qt Core/Gui only).
#pragma once

#include <QDate>
#include <QDateTime>
#include <QJsonObject>
#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QVector>

namespace mom {

enum class ExerciseCategory : int { Compound = 0, Isolation, Bodyweight, Cardio, Mobility };
enum class TrainingMode : int { Gym = 0, Home = 1, Both = 2 };

// Bit flags so an exercise can hit several groups and the rig can highlight them.
enum Muscle : quint32 {
    MChest      = 1u << 0,  MLats       = 1u << 1,  MTraps     = 1u << 2,
    MFrontDelt  = 1u << 3,  MSideDelt   = 1u << 4,  MRearDelt  = 1u << 5,
    MBiceps     = 1u << 6,  MTriceps    = 1u << 7,  MForearms  = 1u << 8,
    MAbs        = 1u << 9,  MObliques   = 1u << 10, MLowerBack = 1u << 11,
    MGlutes     = 1u << 12, MQuads      = 1u << 13, MHamstrings = 1u << 14,
    MCalves     = 1u << 15, MCardio     = 1u << 16
};
using MuscleMask = quint32;

enum class MuscleRegion : int { Push = 0, Pull, Legs, Core, Conditioning };

struct Exercise {
    int id = -1;                       // DB id (catalog entries get one on seeding)
    QString slug;                      // stable key, also the pose id
    QString name;
    ExerciseCategory category = ExerciseCategory::Compound;
    TrainingMode mode = TrainingMode::Gym;
    MuscleMask primary = 0;
    MuscleMask secondary = 0;
    bool weighted = false;             // shows the weight field by default
    bool timed = false;                // "reps" are seconds
    double bodyweightFactor = 0.0;     // share of body mass moved per rep
    double difficultyOverride = 0.0;   // 0 = use the category multiplier
    double defaultWeightKg = 0.0;
    int defaultReps = 10;
    int defaultSets = 3;
    double weightStepKg = 2.5;         // progressive-overload increment
    QString poseId;                    // usually == slug; custom exercises borrow one
    bool custom = false;
    QString description;

    MuscleMask allMuscles() const { return primary | secondary; }
};

struct SetEntry {
    int id = -1;
    int exerciseId = -1;
    QString exerciseSlug;
    int setIndex = 0;
    int reps = 0;                      // or seconds when the exercise is timed
    double weightKg = 0.0;
    int formScore = 0;                 // 0 = not rated, 1..5 self-rating
    double score = 0.0;                // exerciseScore for this set (pre-multipliers)
    QDateTime completedAt;
};

struct WorkoutSession {
    int id = -1;
    QString uuid;
    int profileId = -1;
    TrainingMode mode = TrainingMode::Gym;
    QDateTime startedAt;
    QDateTime endedAt;
    qint64 xp = 0;
    double streakMultiplier = 1.0;
    double consistencyBonus = 1.0;
    double totalVolumeKg = 0.0;
    QVector<SetEntry> sets;
    QString notes;
};

struct AvatarLook {
    // cosmetic choices (avatar editor)
    int skinTone = 3;                  // 0..9
    int eyeColor = 0;                  // 0..7
    int hairStyle = 2;                 // 0..7
    int hairColor = 0;                 // 0..9
    int beard = 0;                     // 0..5
    int glasses = 0;                   // 0..4
    double heightCm = 178.0;           // 150..210, scales the skeleton
    double weightKg = 78.0;            // 45..150, with height → body fat
    int outfitId = 0;                  // unlocked per league family
    int outfitColor = 0;               // 0..5 fabric colours
    // portrait (portrait.h): species and the items worn; unlocks are checked by evolveLook()
    int species = 0;                   // 0 human … 15 alien
    int headwear = 0;
    int facePaint = 0;
    int neckwear = 0;
    int background = 0;
    // face shaping (human-style heads: human, orc, cyborg)
    int eyeShape = 0;                  // almond, round, narrow, hooded, wide
    int noseShape = 0;                 // straight, button, broad, hooked, small
    int cheekShape = 0;                // soft, high cheekbones, round, hollow
    int jawShape = 0;                  // square, oval, round, pointed, wide
    int browStyle = 0;                 // straight, arched, thick, thin, angled
    int seasonRewards = 0;             // bits: 1 season Challenger, 2 season Champion (seasons.h)
    // derived from rank (persisted so rank cards / friends render the same avatar)
    int muscleDefLevel = 0;            // 0..5
    int auraLevel = 0;                 // 0..4
    int poseId = 0;                    // 0..5

    QJsonObject toJson() const;
    static AvatarLook fromJson(const QJsonObject &o);
};

enum class Goal : int { Strength = 0, Muscle, FatLoss, Endurance, General };

struct Profile {
    int id = -1;
    QString username;
    QString displayName;
    QString passwordHash;
    QString syncId;                    // UUID used by sync backends / friends
    QDate birthDate;
    double heightCm = 175.0;
    double weightKg = 75.0;
    Goal goal = Goal::General;
    AvatarLook look;
    QDateTime createdAt;
    QDate decayCheckedOn;
    int weeklyTargetDays = 4;
    QString language;                  // "en", "ro"

    int age(const QDate &today = QDate::currentDate()) const;
};

struct Measurement {
    int id = -1;
    QDate date;
    double weightKg = 0;
    double waistCm = 0;
    double armCm = 0;
    double chestCm = 0;
    double bodyFatPct = 0;
};

struct FriendEntry {
    QString syncId;
    QString displayName;
    int leagueIndex = 0;
    qint64 rankXp = 0;
    int streak = 0;
    AvatarLook look;
    QDateTime updatedAt;
    bool localProfile = false;         // another profile on this machine
};

struct XpLedgerEntry {
    QDateTime at;
    qint64 delta = 0;
    QString reason;                    // "session", "quest:<key>", "decay", "achievement"
};

QString categoryKey(ExerciseCategory c);
ExerciseCategory categoryFromKey(const QString &k);
QString categoryName(ExerciseCategory c);
QString modeKey(TrainingMode m);
TrainingMode modeFromKey(const QString &k);
QString modeName(TrainingMode m);
QString goalName(Goal g);
QStringList muscleNames(MuscleMask m);
QString muscleName(Muscle m);
MuscleRegion regionOf(MuscleMask m);

} // namespace mom

Q_DECLARE_METATYPE(mom::Exercise)
Q_DECLARE_METATYPE(mom::WorkoutSession)
Q_DECLARE_METATYPE(mom::Profile)
