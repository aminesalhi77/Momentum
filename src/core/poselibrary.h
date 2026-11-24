// src/core/poselibrary.h — keyframed rig animations for every built-in exercise.
//
// Data schema (one entry per exercise):
//   ExerciseRig { poseId, loopSeconds, solve flags, solve params, prop, preferred view,
//                 QVector<RigKeyframe>{ {t, ease, RigPose}, ... } }
// Template for a new exercise (3 lines):
//   add("my_move", 2.0f, RIG_ANCHOR_FEET, RigProp::Dumbbells, RIG_VIEW_SIDE, {
//       key(0.0f, pose([](RigPose &p) { sym(p.shFlex, 0); })),
//       key(0.5f, pose([](RigPose &p) { sym(p.shFlex, 90); })) });
#pragma once

#include "rig_interp.h"

#include <QString>
#include <QStringList>
#include <QVector>

namespace mom {

enum class RigProp : int {
    None = 0,
    Barbell,          // bar in the hands
    BarbellBack,      // bar resting on the upper back (squat)
    BenchBarbell,     // flat bench + bar in the hands
    Dumbbells,        // one dumbbell per hand
    DumbbellTwoHand,  // one dumbbell held by both hands
    PullupBar,
    DipBars,
    CableFace,        // low-ish cable at face height, rope
    CableHigh,        // high pulley (cable crunch)
    LegPress,
    LegCurl,
    JumpRope,
    Mat
};

struct ExerciseRig {
    QString poseId;
    float loopSeconds = 2.0f;
    unsigned flags = RIG_ANCHOR_FEET;
    RigSolveParams params{};
    RigProp prop = RigProp::None;
    int preferredView = RIG_VIEW_SIDE;
    QVector<RigKeyframe> keys;

    void sample(float phase, RigPose *pose) const;
    void solve(float phase, const RigDims &dims, RigSkeleton *out, RigPose *poseOut = nullptr) const;
};

class PoseLibrary {
public:
    static const QVector<ExerciseRig> &all();
    static const ExerciseRig *find(const QString &poseId);
    static const ExerciseRig &fallback();          // generic "stand and breathe"
    static QStringList ids();
    static RigPose standingPose();
};

} // namespace mom
