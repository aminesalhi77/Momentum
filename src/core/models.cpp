// src/core/models.cpp
#include "models.h"

#include <QCoreApplication>

namespace mom {

QJsonObject AvatarLook::toJson() const
{
    return QJsonObject{
        {"skinTone", skinTone}, {"eyeColor", eyeColor}, {"hairStyle", hairStyle}, {"hairColor", hairColor},
        {"beard", beard}, {"glasses", glasses}, {"heightCm", heightCm}, {"weightKg", weightKg},
        {"outfitId", outfitId}, {"outfitColor", outfitColor},
        {"species", species}, {"headwear", headwear}, {"facePaint", facePaint}, {"neckwear", neckwear}, {"background", background},
        {"eyeShape", eyeShape}, {"noseShape", noseShape}, {"cheekShape", cheekShape}, {"jawShape", jawShape}, {"browStyle", browStyle}, {"seasonRewards", seasonRewards},
        {"muscleDefLevel", muscleDefLevel}, {"auraLevel", auraLevel}, {"poseId", poseId}};
}

AvatarLook AvatarLook::fromJson(const QJsonObject &o)
{
    AvatarLook a;
    a.skinTone = qBound(0, o.value("skinTone").toInt(a.skinTone), 9);
    a.eyeColor = qBound(0, o.value("eyeColor").toInt(a.eyeColor), 7);
    a.hairStyle = qBound(0, o.value("hairStyle").toInt(a.hairStyle), 7);
    a.hairColor = qBound(0, o.value("hairColor").toInt(a.hairColor), 9);
    a.beard = qBound(0, o.value("beard").toInt(a.beard), 5);
    a.glasses = qBound(0, o.value("glasses").toInt(a.glasses), 7);
    a.heightCm = qBound(150.0, o.value("heightCm").toDouble(a.heightCm), 210.0);
    a.weightKg = qBound(45.0, o.value("weightKg").toDouble(a.weightKg), 150.0);
    a.outfitId = qBound(0, o.value("outfitId").toInt(a.outfitId), 8);
    a.outfitColor = qBound(0, o.value("outfitColor").toInt(a.outfitColor), 5);
    a.species = qBound(0, o.value("species").toInt(0), 15);
    a.headwear = qBound(0, o.value("headwear").toInt(0), 15);
    a.facePaint = qBound(0, o.value("facePaint").toInt(0), 15);
    a.neckwear = qBound(0, o.value("neckwear").toInt(0), 15);
    a.background = qBound(0, o.value("background").toInt(0), 15);
    a.eyeShape = qBound(0, o.value("eyeShape").toInt(0), 4);
    a.noseShape = qBound(0, o.value("noseShape").toInt(0), 4);
    a.cheekShape = qBound(0, o.value("cheekShape").toInt(0), 3);
    a.jawShape = qBound(0, o.value("jawShape").toInt(0), 4);
    a.browStyle = qBound(0, o.value("browStyle").toInt(0), 4);
    a.seasonRewards = o.value("seasonRewards").toInt(0) & 3;
    a.muscleDefLevel = qBound(0, o.value("muscleDefLevel").toInt(0), 5);
    a.auraLevel = qBound(0, o.value("auraLevel").toInt(0), 4);
    a.poseId = qBound(0, o.value("poseId").toInt(0), 5);
    return a;
}

int Profile::age(const QDate &today) const
{
    if (!birthDate.isValid()) return 0;
    int a = today.year() - birthDate.year();
    if (today < birthDate.addYears(a)) --a;
    return a;
}

QString categoryKey(ExerciseCategory c)
{
    switch (c) {
    case ExerciseCategory::Compound: return "compound";
    case ExerciseCategory::Isolation: return "isolation";
    case ExerciseCategory::Bodyweight: return "bodyweight";
    case ExerciseCategory::Cardio: return "cardio";
    case ExerciseCategory::Mobility: return "mobility";
    }
    return "compound";
}

ExerciseCategory categoryFromKey(const QString &k)
{
    const QString s = k.trimmed().toLower();
    if (s == "isolation") return ExerciseCategory::Isolation;
    if (s == "bodyweight") return ExerciseCategory::Bodyweight;
    if (s == "cardio") return ExerciseCategory::Cardio;
    if (s == "mobility") return ExerciseCategory::Mobility;
    return ExerciseCategory::Compound;
}

QString categoryName(ExerciseCategory c)
{
    switch (c) {
    case ExerciseCategory::Compound: return QCoreApplication::translate("Models", "Compound");
    case ExerciseCategory::Isolation: return QCoreApplication::translate("Models", "Isolation");
    case ExerciseCategory::Bodyweight: return QCoreApplication::translate("Models", "Bodyweight");
    case ExerciseCategory::Cardio: return QCoreApplication::translate("Models", "Cardio");
    case ExerciseCategory::Mobility: return QCoreApplication::translate("Models", "Mobility");
    }
    return {};
}

QString modeKey(TrainingMode m)
{
    return m == TrainingMode::Gym ? "gym" : m == TrainingMode::Home ? "home" : "both";
}

TrainingMode modeFromKey(const QString &k)
{
    const QString s = k.trimmed().toLower();
    if (s == "home") return TrainingMode::Home;
    if (s == "both") return TrainingMode::Both;
    return TrainingMode::Gym;
}

QString modeName(TrainingMode m)
{
    switch (m) {
    case TrainingMode::Gym: return QCoreApplication::translate("Models", "Gym");
    case TrainingMode::Home: return QCoreApplication::translate("Models", "Home");
    case TrainingMode::Both: return QCoreApplication::translate("Models", "Gym & Home");
    }
    return {};
}

QString goalName(Goal g)
{
    switch (g) {
    case Goal::Strength: return QCoreApplication::translate("Models", "Get stronger");
    case Goal::Muscle: return QCoreApplication::translate("Models", "Build muscle");
    case Goal::FatLoss: return QCoreApplication::translate("Models", "Lose fat");
    case Goal::Endurance: return QCoreApplication::translate("Models", "Endurance");
    case Goal::General: return QCoreApplication::translate("Models", "General fitness");
    }
    return {};
}

QString muscleName(Muscle m)
{
    switch (m) {
    case MChest: return QCoreApplication::translate("Models", "Chest");
    case MLats: return QCoreApplication::translate("Models", "Lats");
    case MTraps: return QCoreApplication::translate("Models", "Traps");
    case MFrontDelt: return QCoreApplication::translate("Models", "Front delts");
    case MSideDelt: return QCoreApplication::translate("Models", "Side delts");
    case MRearDelt: return QCoreApplication::translate("Models", "Rear delts");
    case MBiceps: return QCoreApplication::translate("Models", "Biceps");
    case MTriceps: return QCoreApplication::translate("Models", "Triceps");
    case MForearms: return QCoreApplication::translate("Models", "Forearms");
    case MAbs: return QCoreApplication::translate("Models", "Abs");
    case MObliques: return QCoreApplication::translate("Models", "Obliques");
    case MLowerBack: return QCoreApplication::translate("Models", "Lower back");
    case MGlutes: return QCoreApplication::translate("Models", "Glutes");
    case MQuads: return QCoreApplication::translate("Models", "Quads");
    case MHamstrings: return QCoreApplication::translate("Models", "Hamstrings");
    case MCalves: return QCoreApplication::translate("Models", "Calves");
    case MCardio: return QCoreApplication::translate("Models", "Cardio");
    }
    return {};
}

QStringList muscleNames(MuscleMask m)
{
    QStringList out;
    for (int b = 0; b < 17; ++b)
        if (m & (1u << b)) out << muscleName(Muscle(1u << b));
    return out;
}

MuscleRegion regionOf(MuscleMask m)
{
    if (m & (MQuads | MHamstrings | MGlutes | MCalves)) return MuscleRegion::Legs;
    if (m & (MLats | MTraps | MRearDelt | MBiceps)) return MuscleRegion::Pull;
    if (m & (MChest | MFrontDelt | MSideDelt | MTriceps)) return MuscleRegion::Push;
    if (m & (MAbs | MObliques | MLowerBack)) return MuscleRegion::Core;
    return MuscleRegion::Conditioning;
}

} // namespace mom
