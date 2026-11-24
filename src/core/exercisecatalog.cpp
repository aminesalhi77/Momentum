// src/core/exercisecatalog.cpp
#include "exercisecatalog.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>

namespace mom {

namespace {

struct Def {
    const char *slug;
    const char *name;
    ExerciseCategory cat;
    TrainingMode mode;
    MuscleMask primary, secondary;
    bool weighted, timed;
    double bwFactor, diffOverride, defWeight;
    int reps, sets;
    double step;
    const char *description;
};

using C = ExerciseCategory;
using M = TrainingMode;

const Def kDefs[] = {
    {"barbell_squat", QT_TRANSLATE_NOOP("Exercises", "Barbell Squat"), C::Compound, M::Gym,
     MQuads | MGlutes, MHamstrings | MLowerBack | MAbs, true, false, 0.0, 0.0, 60, 5, 5, 2.5,
     QT_TRANSLATE_NOOP("Exercises", "Bar on the upper back, sit down between the heels, drive up through mid-foot.")},
    {"deadlift", QT_TRANSLATE_NOOP("Exercises", "Deadlift"), C::Compound, M::Gym,
     MHamstrings | MGlutes | MLowerBack, MLats | MTraps | MForearms | MQuads, true, false, 0.0, 1.6, 80, 5, 3, 5.0,
     QT_TRANSLATE_NOOP("Exercises", "Neutral spine, bar over mid-foot, push the floor away and lock out with the hips.")},
    {"bench_press", QT_TRANSLATE_NOOP("Exercises", "Bench Press"), C::Compound, M::Gym,
     MChest, MTriceps | MFrontDelt, true, false, 0.0, 0.0, 50, 8, 4, 2.5,
     QT_TRANSLATE_NOOP("Exercises", "Shoulder blades pinned, lower to the sternum, press back over the shoulders.")},
    {"overhead_press", QT_TRANSLATE_NOOP("Exercises", "Overhead Press"), C::Compound, M::Gym,
     MFrontDelt | MSideDelt, MTriceps | MTraps | MAbs, true, false, 0.0, 0.0, 35, 6, 4, 2.5,
     QT_TRANSLATE_NOOP("Exercises", "Brace, press the bar in a straight line and move the head through at the top.")},
    {"barbell_row", QT_TRANSLATE_NOOP("Exercises", "Barbell Row"), C::Compound, M::Gym,
     MLats | MRearDelt, MBiceps | MTraps | MLowerBack, true, false, 0.0, 0.0, 50, 8, 4, 2.5,
     QT_TRANSLATE_NOOP("Exercises", "Hinge to ~45°, row the bar to the lower ribs, control the descent.")},
    {"pull_up", QT_TRANSLATE_NOOP("Exercises", "Pull-Up"), C::Bodyweight, M::Both,
     MLats, MBiceps | MRearDelt | MForearms, false, false, 1.0, 1.4, 0, 8, 3, 2.5,
     QT_TRANSLATE_NOOP("Exercises", "Overhand grip, pull the chest to the bar, full hang at the bottom.")},
    {"chin_up", QT_TRANSLATE_NOOP("Exercises", "Chin-Up"), C::Bodyweight, M::Both,
     MBiceps | MLats, MForearms, false, false, 1.0, 1.35, 0, 8, 3, 2.5,
     QT_TRANSLATE_NOOP("Exercises", "Underhand grip, chin over the bar, elbows drive to the ribs.")},
    {"dip", QT_TRANSLATE_NOOP("Exercises", "Dip"), C::Bodyweight, M::Both,
     MTriceps | MChest, MFrontDelt, false, false, 0.95, 1.3, 0, 10, 3, 2.5,
     QT_TRANSLATE_NOOP("Exercises", "Lower until the upper arm is parallel, slight forward lean, press to lockout.")},
    {"push_up", QT_TRANSLATE_NOOP("Exercises", "Push-Up"), C::Bodyweight, M::Home,
     MChest | MTriceps, MFrontDelt | MAbs, false, false, 0.64, 0.0, 0, 15, 3, 0.0,
     QT_TRANSLATE_NOOP("Exercises", "Rigid plank, chest to a fist above the floor, elbows ~45° from the body.")},
    {"plank", QT_TRANSLATE_NOOP("Exercises", "Plank"), C::Bodyweight, M::Home,
     MAbs | MObliques, MFrontDelt | MGlutes, false, true, 0.15, 0.0, 0, 45, 3, 0.0,
     QT_TRANSLATE_NOOP("Exercises", "Forearms under shoulders, squeeze glutes, breathe behind the brace.")},
    {"lunge", QT_TRANSLATE_NOOP("Exercises", "Lunge"), C::Compound, M::Both,
     MQuads | MGlutes, MHamstrings | MCalves, false, false, 0.7, 0.0, 0, 10, 3, 2.0,
     QT_TRANSLATE_NOOP("Exercises", "Long step, back knee kisses the floor, front shin stays near vertical.")},
    {"romanian_deadlift", QT_TRANSLATE_NOOP("Exercises", "Romanian Deadlift"), C::Compound, M::Gym,
     MHamstrings | MGlutes, MLowerBack | MForearms, true, false, 0.0, 0.0, 50, 10, 3, 2.5,
     QT_TRANSLATE_NOOP("Exercises", "Soft knees, push the hips back until the hamstrings load, stand tall.")},
    {"bicep_curl", QT_TRANSLATE_NOOP("Exercises", "Bicep Curl"), C::Isolation, M::Both,
     MBiceps, MForearms, true, false, 0.0, 0.0, 10, 12, 3, 1.0,
     QT_TRANSLATE_NOOP("Exercises", "Elbows pinned to the sides, curl up, lower for three seconds.")},
    {"tricep_extension", QT_TRANSLATE_NOOP("Exercises", "Tricep Extension"), C::Isolation, M::Both,
     MTriceps, 0, true, false, 0.0, 0.0, 12, 12, 3, 1.0,
     QT_TRANSLATE_NOOP("Exercises", "Dumbbell overhead, elbows point up, lower behind the head and extend.")},
    {"lateral_raise", QT_TRANSLATE_NOOP("Exercises", "Lateral Raise"), C::Isolation, M::Both,
     MSideDelt, MTraps, true, false, 0.0, 0.0, 6, 15, 3, 1.0,
     QT_TRANSLATE_NOOP("Exercises", "Raise out to the sides to shoulder height, lead with the elbows.")},
    {"front_raise", QT_TRANSLATE_NOOP("Exercises", "Front Raise"), C::Isolation, M::Both,
     MFrontDelt, MSideDelt, true, false, 0.0, 0.0, 6, 12, 3, 1.0,
     QT_TRANSLATE_NOOP("Exercises", "Raise straight in front to eye level, no swinging.")},
    {"face_pull", QT_TRANSLATE_NOOP("Exercises", "Face Pull"), C::Isolation, M::Gym,
     MRearDelt | MTraps, MBiceps, true, false, 0.0, 0.0, 15, 15, 3, 2.5,
     QT_TRANSLATE_NOOP("Exercises", "Rope at face height, pull to the eyes with elbows high and wide.")},
    {"cable_crunch", QT_TRANSLATE_NOOP("Exercises", "Cable Crunch"), C::Isolation, M::Gym,
     MAbs, MObliques, true, false, 0.0, 0.0, 25, 15, 3, 2.5,
     QT_TRANSLATE_NOOP("Exercises", "Kneel, rope beside the head, curl the ribs toward the pelvis.")},
    {"leg_press", QT_TRANSLATE_NOOP("Exercises", "Leg Press"), C::Compound, M::Gym,
     MQuads | MGlutes, MHamstrings, true, false, 0.0, 1.1, 100, 10, 4, 5.0,
     QT_TRANSLATE_NOOP("Exercises", "Feet shoulder width, lower until the hips start to tuck, press without locking.")},
    {"leg_curl", QT_TRANSLATE_NOOP("Exercises", "Leg Curl"), C::Isolation, M::Gym,
     MHamstrings, MCalves, true, false, 0.0, 0.0, 30, 12, 3, 2.5,
     QT_TRANSLATE_NOOP("Exercises", "Hips pressed into the pad, curl the heels to the glutes.")},
    {"calf_raise", QT_TRANSLATE_NOOP("Exercises", "Calf Raise"), C::Isolation, M::Both,
     MCalves, 0, false, false, 0.5, 0.0, 0, 20, 3, 2.5,
     QT_TRANSLATE_NOOP("Exercises", "Rise onto the balls of the feet, pause at the top, full stretch at the bottom.")},
    {"burpee", QT_TRANSLATE_NOOP("Exercises", "Burpee"), C::Bodyweight, M::Home,
     MQuads | MChest | MCardio, MAbs | MTriceps | MGlutes, false, false, 0.35, 0.0, 0, 12, 3, 0.0,
     QT_TRANSLATE_NOOP("Exercises", "Squat, kick back to a plank, jump the feet in, explode up.")},
    {"mountain_climber", QT_TRANSLATE_NOOP("Exercises", "Mountain Climber"), C::Cardio, M::Home,
     MAbs | MCardio, MQuads | MFrontDelt, false, false, 0.2, 0.0, 0, 30, 3, 0.0,
     QT_TRANSLATE_NOOP("Exercises", "High plank, drive the knees to the chest one after the other.")},
    {"jumping_jack", QT_TRANSLATE_NOOP("Exercises", "Jumping Jack"), C::Cardio, M::Home,
     MCardio | MCalves, MSideDelt | MGlutes, false, false, 0.08, 0.0, 0, 40, 3, 0.0,
     QT_TRANSLATE_NOOP("Exercises", "Jump the feet wide while the arms sweep overhead, then back.")},
    {"jump_rope", QT_TRANSLATE_NOOP("Exercises", "Jump Rope"), C::Cardio, M::Home,
     MCardio | MCalves, MForearms, false, true, 0.12, 0.0, 0, 60, 3, 0.0,
     QT_TRANSLATE_NOOP("Exercises", "Small hops on the balls of the feet, wrists turn the rope.")},
    // Home & mobility extras used by the warm-up / cool-down recommender.
    {"bodyweight_squat", QT_TRANSLATE_NOOP("Exercises", "Bodyweight Squat"), C::Bodyweight, M::Home,
     MQuads | MGlutes, MHamstrings, false, false, 0.7, 0.0, 0, 20, 3, 0.0,
     QT_TRANSLATE_NOOP("Exercises", "Arms forward for balance, hips below the knees, stand tall.")},
    {"glute_bridge", QT_TRANSLATE_NOOP("Exercises", "Glute Bridge"), C::Bodyweight, M::Home,
     MGlutes, MHamstrings | MLowerBack, false, false, 0.45, 0.0, 0, 15, 3, 0.0,
     QT_TRANSLATE_NOOP("Exercises", "Feet flat, drive the hips up until knees, hips and shoulders line up.")},
    {"toe_touch", QT_TRANSLATE_NOOP("Exercises", "Toe Touch Stretch"), C::Mobility, M::Both,
     MHamstrings, MLowerBack | MCalves, false, true, 0.05, 0.0, 0, 30, 2, 0.0,
     QT_TRANSLATE_NOOP("Exercises", "Soft knees, hinge and let the hands hang toward the toes. Breathe.")},
    {"cat_cow", QT_TRANSLATE_NOOP("Exercises", "Cat-Cow"), C::Mobility, M::Both,
     MLowerBack | MAbs, MTraps, false, false, 0.05, 0.0, 0, 10, 2, 0.0,
     QT_TRANSLATE_NOOP("Exercises", "On hands and knees, round the spine up, then let it sag and look up.")},
    {"arm_circles", QT_TRANSLATE_NOOP("Exercises", "Arm Circles"), C::Mobility, M::Both,
     MSideDelt | MFrontDelt, MRearDelt, false, true, 0.03, 0.0, 0, 30, 2, 0.0,
     QT_TRANSLATE_NOOP("Exercises", "Arms out to the sides, small circles growing into big ones.")},
};

const struct { Muscle m; const char *key; } kMuscleKeys[] = {
    {MChest, "chest"}, {MLats, "lats"}, {MTraps, "traps"}, {MFrontDelt, "front_delts"},
    {MSideDelt, "side_delts"}, {MRearDelt, "rear_delts"}, {MBiceps, "biceps"},
    {MTriceps, "triceps"}, {MForearms, "forearms"}, {MAbs, "abs"}, {MObliques, "obliques"},
    {MLowerBack, "lower_back"}, {MGlutes, "glutes"}, {MQuads, "quads"},
    {MHamstrings, "hamstrings"}, {MCalves, "calves"}, {MCardio, "cardio"},
};

QVector<Exercise> build()
{
    QVector<Exercise> out;
    for (const Def &d : kDefs) {
        Exercise e;
        e.slug = QString::fromLatin1(d.slug);
        e.name = QCoreApplication::translate("Exercises", d.name);
        e.category = d.cat;
        e.mode = d.mode;
        e.primary = d.primary;
        e.secondary = d.secondary;
        e.weighted = d.weighted;
        e.timed = d.timed;
        e.bodyweightFactor = d.bwFactor;
        e.difficultyOverride = d.diffOverride;
        e.defaultWeightKg = d.defWeight;
        e.defaultReps = d.reps;
        e.defaultSets = d.sets;
        e.weightStepKg = d.step;
        e.poseId = e.slug;
        e.description = QCoreApplication::translate("Exercises", d.description);
        out.push_back(e);
    }
    return out;
}

QJsonArray musclesToJson(MuscleMask m)
{
    QJsonArray a;
    for (const auto &k : kMuscleKeys)
        if (m & k.m) a.append(QString::fromLatin1(k.key));
    return a;
}

MuscleMask musclesFromJson(const QJsonValue &v)
{
    MuscleMask m = 0;
    for (const QJsonValue &x : v.toArray()) m |= ExerciseCatalog::muscleFromKey(x.toString());
    return m;
}

} // namespace

const QVector<Exercise> &ExerciseCatalog::builtins()
{
    static const QVector<Exercise> list = build();
    return list;
}

const Exercise *ExerciseCatalog::builtin(const QString &slug)
{
    for (const Exercise &e : builtins())
        if (e.slug == slug) return &e;
    return nullptr;
}

MuscleMask ExerciseCatalog::muscleFromKey(const QString &key)
{
    const QString k = key.trimmed().toLower();
    for (const auto &m : kMuscleKeys)
        if (k == QLatin1String(m.key)) return m.m;
    return 0;
}

QString ExerciseCatalog::muscleKey(Muscle m)
{
    for (const auto &k : kMuscleKeys)
        if (k.m == m) return QString::fromLatin1(k.key);
    return {};
}

QJsonObject ExerciseCatalog::toJson(const Exercise &e)
{
    return QJsonObject{
        {"slug", e.slug}, {"name", e.name}, {"category", categoryKey(e.category)},
        {"mode", modeKey(e.mode)}, {"primary", musclesToJson(e.primary)},
        {"secondary", musclesToJson(e.secondary)}, {"weighted", e.weighted}, {"timed", e.timed},
        {"bodyweightFactor", e.bodyweightFactor}, {"difficulty", e.difficultyOverride},
        {"defaultWeightKg", e.defaultWeightKg}, {"defaultReps", e.defaultReps},
        {"defaultSets", e.defaultSets}, {"weightStepKg", e.weightStepKg},
        {"pose", e.poseId}, {"description", e.description}};
}

bool ExerciseCatalog::fromJson(const QJsonObject &o, Exercise *out, QString *error)
{
    auto fail = [&](const QString &msg) { if (error) *error = msg; return false; };
    Exercise e;
    e.slug = o.value("slug").toString().trimmed().toLower();
    e.name = o.value("name").toString().trimmed();
    if (e.slug.isEmpty()) return fail(QStringLiteral("missing \"slug\""));
    static const QRegularExpression slugRx(QStringLiteral("^[a-z0-9_]{2,48}$"));
    if (!slugRx.match(e.slug).hasMatch()) return fail(QStringLiteral("slug must be a-z, 0-9, _"));
    if (e.name.isEmpty()) return fail(QStringLiteral("missing \"name\" for %1").arg(e.slug));
    e.category = categoryFromKey(o.value("category").toString("isolation"));
    e.mode = modeFromKey(o.value("mode").toString("both"));
    e.primary = musclesFromJson(o.value("primary"));
    e.secondary = musclesFromJson(o.value("secondary"));
    if (!e.primary) return fail(QStringLiteral("\"primary\" muscles empty for %1").arg(e.slug));
    e.weighted = o.value("weighted").toBool(false);
    e.timed = o.value("timed").toBool(false);
    e.bodyweightFactor = qBound(0.0, o.value("bodyweightFactor").toDouble(0.0), 1.5);
    e.difficultyOverride = qBound(0.0, o.value("difficulty").toDouble(0.0), 3.0);
    e.defaultWeightKg = qMax(0.0, o.value("defaultWeightKg").toDouble(0.0));
    e.defaultReps = qBound(1, o.value("defaultReps").toInt(10), 1000);
    e.defaultSets = qBound(1, o.value("defaultSets").toInt(3), 20);
    e.weightStepKg = qBound(0.0, o.value("weightStepKg").toDouble(2.5), 50.0);
    e.poseId = o.value("pose").toString(e.slug);
    e.description = o.value("description").toString();
    if (!e.weighted && e.bodyweightFactor <= 0.0 && !e.timed)
        return fail(QStringLiteral("%1 has no load: set weighted=true or bodyweightFactor>0").arg(e.slug));
    e.custom = true;
    *out = e;
    return true;
}

QVector<Exercise> ExerciseCatalog::loadPluginFile(const QString &path, QStringList *errors)
{
    QVector<Exercise> out;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (errors) *errors << QStringLiteral("cannot open %1").arg(path);
        return out;
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (pe.error != QJsonParseError::NoError) {
        if (errors) *errors << pe.errorString();
        return out;
    }
    const QJsonArray arr = doc.isArray() ? doc.array() : doc.object().value("exercises").toArray();
    for (const QJsonValue &v : arr) {
        Exercise e;
        QString err;
        if (fromJson(v.toObject(), &e, &err)) {
            if (builtin(e.slug)) {
                if (errors) *errors << QStringLiteral("%1 clashes with a built-in exercise").arg(e.slug);
                continue;
            }
            out.push_back(e);
        } else if (errors) {
            *errors << err;
        }
    }
    return out;
}

bool ExerciseCatalog::savePluginFile(const QString &path, const QVector<Exercise> &list, QString *error)
{
    QJsonArray arr;
    for (const Exercise &e : list) arr.append(toJson(e));
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) *error = f.errorString();
        return false;
    }
    f.write(QJsonDocument(QJsonObject{{"momentumExercises", 1}, {"exercises", arr}}).toJson());
    return true;
}

} // namespace mom
