// src/core/poselibrary.cpp — authored joint-angle keyframes (degrees, metres).
#include "poselibrary.h"

#include <cstring>

namespace mom {

namespace {

constexpr float kAnkleH = 0.07f;

template <class T> void sym(T (&arr)[2], T v) { arr[0] = v; arr[1] = v; }

RigPose standing()
{
    RigPose p;
    std::memset(&p, 0, sizeof p);
    p.rootY = 0.0f;
    sym(p.shAbd, 7.0f);
    sym(p.elbow, 10.0f);
    sym(p.hipAbd, 4.0f);
    sym(p.footY, kAnkleH);
    p.handY = 0.84f;
    return p;
}

template <class F> RigPose pose(F f)
{
    RigPose p = standing();
    f(p);
    return p;
}

RigKeyframe key(float t, const RigPose &p, int ease = RIG_EASE_IN_OUT_SINE)
{
    RigKeyframe k;
    k.t = t;
    k.ease = ease;
    k.pose = p;
    return k;
}

RigSolveParams params(int armBend = -1, int legBend = 1, float ax = 0.0f, float ay = 2.2f)
{
    RigSolveParams p;
    p.anchorX = ax; p.anchorY = ay; p.armBend = armBend; p.legBend = legBend;
    return p;
}

QVector<ExerciseRig> g_rigs;

void add(const char *id, float seconds, unsigned flags, RigProp prop, int view,
         const QVector<RigKeyframe> &keys, const RigSolveParams &prm = params())
{
    ExerciseRig r;
    r.poseId = QString::fromLatin1(id);
    r.loopSeconds = seconds;
    r.flags = flags;
    r.params = prm;
    r.prop = prop;
    r.preferredView = view;
    r.keys = keys;
    g_rigs.push_back(r);
}

// ---- reusable sub-poses ------------------------------------------------------

// Rooted stance with leg IK: pelvis at (x, y), both ankles at (fx, ankle height).
void rootedLegs(RigPose &p, float x, float y, float lean, float fx = 0.0f, float abd = 7.0f)
{
    p.rootX = x; p.rootY = y; p.lean = lean;
    sym(p.footX, fx); sym(p.footY, kAnkleH);
    sym(p.hipAbd, abd);
    sym(p.ankle, 0.0f);
}

// Arms hang straight down regardless of trunk lean.
void armsHang(RigPose &p, float elbow = 6.0f)
{
    sym(p.shFlex, p.lean);
    sym(p.elbow, elbow);
}

void build()
{
    const unsigned ROOT_IKL = RIG_ANCHOR_ROOT | RIG_IK_LEGS;

    // 1 — Barbell squat (fully authored) ------------------------------------------------
    add("barbell_squat", 3.0f, ROOT_IKL | RIG_IK_ARMS_BACKBAR, RigProp::BarbellBack, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { rootedLegs(p, -0.02f, 0.905f, 6, 0, 9); p.neck = -4; sym(p.shAbd, 38.0f); })),
        key(0.48f, pose([](RigPose &p) { rootedLegs(p, -0.24f, 0.47f, 38, 0, 11); p.neck = -18; sym(p.shAbd, 38.0f); }), RIG_EASE_LINEAR),
        key(0.58f, pose([](RigPose &p) { rootedLegs(p, -0.24f, 0.46f, 39, 0, 11); p.neck = -18; sym(p.shAbd, 38.0f); }), RIG_EASE_IN_OUT_CUBIC),
    }, params(+1, +1));

    // 2 — Deadlift (fully authored) -------------------------------------------------------
    add("deadlift", 3.2f, ROOT_IKL | RIG_IK_ARMS, RigProp::Barbell, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { rootedLegs(p, -0.33f, 0.56f, 60, 0, 6); p.neck = -25; p.handX = 0.07f; p.handY = 0.235f; sym(p.shAbd, 6.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.42f, pose([](RigPose &p) { rootedLegs(p, -0.03f, 0.905f, -2, 0, 6); p.neck = 0; p.handX = 0.07f; p.handY = 0.83f; sym(p.shAbd, 6.0f); })),
        key(0.55f, pose([](RigPose &p) { rootedLegs(p, -0.03f, 0.905f, -2, 0, 6); p.neck = 0; p.handX = 0.07f; p.handY = 0.83f; sym(p.shAbd, 6.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.92f, pose([](RigPose &p) { rootedLegs(p, -0.33f, 0.56f, 60, 0, 6); p.neck = -25; p.handX = 0.07f; p.handY = 0.235f; sym(p.shAbd, 6.0f); })),
    });

    // 3 — Bench press (fully authored) ----------------------------------------------------
    add("bench_press", 2.6f, ROOT_IKL | RIG_IK_ARMS, RigProp::BenchBarbell, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { p.rootX = 0.22f; p.rootY = 0.56f; p.lean = -90; p.neck = 0;
                                         sym(p.footX, 0.66f); sym(p.footY, kAnkleH); sym(p.hipAbd, 16.0f);
                                         p.handX = -0.20f; p.handY = 1.10f; sym(p.shAbd, 12.0f); })),
        key(0.45f, pose([](RigPose &p) { p.rootX = 0.22f; p.rootY = 0.56f; p.lean = -90; p.neck = 0;
                                         sym(p.footX, 0.66f); sym(p.footY, kAnkleH); sym(p.hipAbd, 16.0f);
                                         p.handX = -0.10f; p.handY = 0.74f; sym(p.shAbd, 12.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.55f, pose([](RigPose &p) { p.rootX = 0.22f; p.rootY = 0.56f; p.lean = -90; p.neck = 0;
                                         sym(p.footX, 0.66f); sym(p.footY, kAnkleH); sym(p.hipAbd, 16.0f);
                                         p.handX = -0.10f; p.handY = 0.74f; sym(p.shAbd, 12.0f); })),
    });

    // 4 — Overhead press (fully authored) -------------------------------------------------
    add("overhead_press", 2.6f, ROOT_IKL | RIG_IK_ARMS, RigProp::Barbell, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { rootedLegs(p, 0, 0.905f, 0, 0, 7); p.handX = 0.14f; p.handY = 1.43f; sym(p.shAbd, 14.0f); p.neck = -6; }), RIG_EASE_IN_OUT_CUBIC),
        key(0.42f, pose([](RigPose &p) { rootedLegs(p, 0, 0.905f, -4, 0, 7); p.handX = 0.0f; p.handY = 1.93f; sym(p.shAbd, 14.0f); p.neck = 6; })),
        key(0.55f, pose([](RigPose &p) { rootedLegs(p, 0, 0.905f, -4, 0, 7); p.handX = 0.0f; p.handY = 1.93f; sym(p.shAbd, 14.0f); p.neck = 6; }), RIG_EASE_IN_OUT_CUBIC),
    });

    // 5 — Barbell row (fully authored) ----------------------------------------------------
    add("barbell_row", 2.2f, ROOT_IKL | RIG_IK_ARMS, RigProp::Barbell, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { rootedLegs(p, -0.17f, 0.80f, 52, 0, 7); p.neck = -30; p.handX = 0.19f; p.handY = 0.56f; sym(p.shAbd, 10.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.40f, pose([](RigPose &p) { rootedLegs(p, -0.17f, 0.80f, 50, 0, 7); p.neck = -30; p.handX = 0.08f; p.handY = 0.80f; sym(p.shAbd, 10.0f); })),
        key(0.52f, pose([](RigPose &p) { rootedLegs(p, -0.17f, 0.80f, 50, 0, 7); p.neck = -30; p.handX = 0.08f; p.handY = 0.80f; sym(p.shAbd, 10.0f); }), RIG_EASE_IN_OUT_CUBIC),
    });

    // 6 — Pull-up (fully authored, hands pinned to the bar) -------------------------------
    add("pull_up", 2.6f, RIG_ANCHOR_HANDS, RigProp::PullupBar, RIG_VIEW_FRONT, {
        key(0.00f, pose([](RigPose &p) { sym(p.shFlex, 6.0f); sym(p.shAbd, 158.0f); sym(p.elbow, 4.0f); sym(p.elbowAbd, 0.0f);
                                         sym(p.hipFlex, 12.0f); sym(p.knee, 35.0f); sym(p.hipAbd, 3.0f); sym(p.ankle, -25.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.40f, pose([](RigPose &p) { sym(p.shFlex, 18.0f); sym(p.shAbd, 42.0f); sym(p.elbow, 20.0f); sym(p.elbowAbd, 120.0f);
                                         sym(p.hipFlex, 18.0f); sym(p.knee, 45.0f); sym(p.hipAbd, 3.0f); sym(p.ankle, -25.0f); p.neck = -12; })),
        key(0.52f, pose([](RigPose &p) { sym(p.shFlex, 18.0f); sym(p.shAbd, 42.0f); sym(p.elbow, 20.0f); sym(p.elbowAbd, 120.0f);
                                         sym(p.hipFlex, 18.0f); sym(p.knee, 45.0f); sym(p.hipAbd, 3.0f); sym(p.ankle, -25.0f); p.neck = -12; }), RIG_EASE_IN_OUT_CUBIC),
    }, params(-1, 1, 0.0f, 2.25f));

    // ---- remaining exercises: same schema, compact authoring --------------------------

    add("chin_up", 2.6f, RIG_ANCHOR_HANDS, RigProp::PullupBar, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { sym(p.shFlex, 172.0f); sym(p.shAbd, 9.0f); sym(p.elbow, 4.0f); sym(p.hipFlex, 14.0f); sym(p.knee, 40.0f); sym(p.ankle, -25.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.40f, pose([](RigPose &p) { sym(p.shFlex, 28.0f); sym(p.shAbd, 9.0f); sym(p.elbow, 138.0f); sym(p.hipFlex, 22.0f); sym(p.knee, 50.0f); sym(p.ankle, -25.0f); p.neck = -16; })),
        key(0.52f, pose([](RigPose &p) { sym(p.shFlex, 28.0f); sym(p.shAbd, 9.0f); sym(p.elbow, 138.0f); sym(p.hipFlex, 22.0f); sym(p.knee, 50.0f); sym(p.ankle, -25.0f); p.neck = -16; }), RIG_EASE_IN_OUT_CUBIC),
    }, params(-1, 1, 0.12f, 2.25f));

    add("dip", 2.4f, RIG_ANCHOR_HANDS, RigProp::DipBars, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { p.lean = 10; sym(p.shFlex, -2.0f); sym(p.shAbd, 12.0f); sym(p.elbow, 4.0f); sym(p.hipFlex, 25.0f); sym(p.knee, 85.0f); sym(p.ankle, -20.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.45f, pose([](RigPose &p) { p.lean = 26; sym(p.shFlex, -62.0f); sym(p.shAbd, 12.0f); sym(p.elbow, 92.0f); sym(p.hipFlex, 30.0f); sym(p.knee, 90.0f); sym(p.ankle, -20.0f); p.neck = -8; })),
        key(0.55f, pose([](RigPose &p) { p.lean = 26; sym(p.shFlex, -62.0f); sym(p.shAbd, 12.0f); sym(p.elbow, 92.0f); sym(p.hipFlex, 30.0f); sym(p.knee, 90.0f); sym(p.ankle, -20.0f); p.neck = -8; }), RIG_EASE_IN_OUT_CUBIC),
    }, params(-1, 1, 0.0f, 1.30f));

    add("push_up", 2.0f, RIG_ANCHOR_FEET | RIG_IK_ARMS, RigProp::Mat, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { p.lean = 70.5f; p.neck = 8; sym(p.ankle, -18.0f); sym(p.hipAbd, 3.0f); p.handX = 1.24f; p.handY = 0.045f; sym(p.shAbd, 16.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.45f, pose([](RigPose &p) { p.lean = 86.5f; p.neck = 8; sym(p.ankle, -2.0f); sym(p.hipAbd, 3.0f); p.handX = 1.24f; p.handY = 0.045f; sym(p.shAbd, 16.0f); })),
        key(0.55f, pose([](RigPose &p) { p.lean = 86.5f; p.neck = 8; sym(p.ankle, -2.0f); sym(p.hipAbd, 3.0f); p.handX = 1.24f; p.handY = 0.045f; sym(p.shAbd, 16.0f); }), RIG_EASE_IN_OUT_CUBIC),
    });

    add("plank", 3.0f, RIG_ANCHOR_FEET, RigProp::Mat, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { p.lean = 82.5f; p.neck = 5; sym(p.shFlex, 82.5f); sym(p.elbow, 90.0f); sym(p.shAbd, 8.0f); sym(p.ankle, -12.0f); sym(p.hipFlex, 0.0f); })),
        key(0.50f, pose([](RigPose &p) { p.lean = 82.0f; p.neck = 5; sym(p.shFlex, 82.0f); sym(p.elbow, 90.0f); sym(p.shAbd, 8.0f); sym(p.ankle, -12.0f); sym(p.hipFlex, 4.0f); p.lift = 0.008f; })),
    });

    add("lunge", 2.6f, ROOT_IKL, RigProp::Dumbbells, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { p.rootX = 0.0f; p.rootY = 0.80f; p.lean = 4; p.footX[0] = 0.42f; p.footX[1] = -0.42f; p.footY[0] = kAnkleH; p.footY[1] = 0.115f;
                                         p.ankle[0] = 0; p.ankle[1] = -42; sym(p.hipAbd, 5.0f); armsHang(p); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.45f, pose([](RigPose &p) { p.rootX = -0.02f; p.rootY = 0.47f; p.lean = 6; p.footX[0] = 0.42f; p.footX[1] = -0.42f; p.footY[0] = kAnkleH; p.footY[1] = 0.12f;
                                         p.ankle[0] = 0; p.ankle[1] = -55; sym(p.hipAbd, 5.0f); armsHang(p); })),
        key(0.55f, pose([](RigPose &p) { p.rootX = -0.02f; p.rootY = 0.47f; p.lean = 6; p.footX[0] = 0.42f; p.footX[1] = -0.42f; p.footY[0] = kAnkleH; p.footY[1] = 0.12f;
                                         p.ankle[0] = 0; p.ankle[1] = -55; sym(p.hipAbd, 5.0f); armsHang(p); }), RIG_EASE_IN_OUT_CUBIC),
    });

    add("romanian_deadlift", 3.0f, ROOT_IKL | RIG_IK_ARMS, RigProp::Barbell, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { rootedLegs(p, -0.03f, 0.90f, -1, 0, 6); p.handX = 0.07f; p.handY = 0.83f; sym(p.shAbd, 6.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.45f, pose([](RigPose &p) { rootedLegs(p, -0.30f, 0.82f, 76, 0, 6); p.neck = -20; p.handX = 0.08f; p.handY = 0.40f; sym(p.shAbd, 6.0f); })),
        key(0.55f, pose([](RigPose &p) { rootedLegs(p, -0.30f, 0.82f, 76, 0, 6); p.neck = -20; p.handX = 0.08f; p.handY = 0.40f; sym(p.shAbd, 6.0f); }), RIG_EASE_IN_OUT_CUBIC),
    });

    add("bicep_curl", 2.4f, RIG_ANCHOR_FEET, RigProp::Dumbbells, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { sym(p.shFlex, 0.0f); sym(p.elbow, 6.0f); sym(p.shAbd, 9.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.40f, pose([](RigPose &p) { sym(p.shFlex, 12.0f); sym(p.elbow, 142.0f); sym(p.shAbd, 9.0f); })),
        key(0.50f, pose([](RigPose &p) { sym(p.shFlex, 12.0f); sym(p.elbow, 142.0f); sym(p.shAbd, 9.0f); }), RIG_EASE_IN_OUT_CUBIC),
    });

    add("tricep_extension", 2.4f, RIG_ANCHOR_FEET, RigProp::DumbbellTwoHand, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { sym(p.shFlex, 168.0f); sym(p.shAbd, 7.0f); sym(p.elbow, 8.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.45f, pose([](RigPose &p) { sym(p.shFlex, 172.0f); sym(p.shAbd, 7.0f); sym(p.elbow, 138.0f); p.neck = -6; })),
        key(0.55f, pose([](RigPose &p) { sym(p.shFlex, 172.0f); sym(p.shAbd, 7.0f); sym(p.elbow, 138.0f); p.neck = -6; }), RIG_EASE_IN_OUT_CUBIC),
    });

    add("lateral_raise", 2.4f, RIG_ANCHOR_FEET, RigProp::Dumbbells, RIG_VIEW_FRONT, {
        key(0.00f, pose([](RigPose &p) { sym(p.shFlex, 8.0f); sym(p.shAbd, 10.0f); sym(p.elbow, 14.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.42f, pose([](RigPose &p) { sym(p.shFlex, 12.0f); sym(p.shAbd, 86.0f); sym(p.elbow, 16.0f); })),
        key(0.52f, pose([](RigPose &p) { sym(p.shFlex, 12.0f); sym(p.shAbd, 86.0f); sym(p.elbow, 16.0f); }), RIG_EASE_IN_OUT_CUBIC),
    });

    add("front_raise", 2.4f, RIG_ANCHOR_FEET, RigProp::Dumbbells, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { sym(p.shFlex, 2.0f); sym(p.shAbd, 9.0f); sym(p.elbow, 6.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.42f, pose([](RigPose &p) { sym(p.shFlex, 96.0f); sym(p.shAbd, 9.0f); sym(p.elbow, 6.0f); })),
        key(0.52f, pose([](RigPose &p) { sym(p.shFlex, 96.0f); sym(p.shAbd, 9.0f); sym(p.elbow, 6.0f); }), RIG_EASE_IN_OUT_CUBIC),
    });

    add("face_pull", 2.4f, RIG_ANCHOR_FEET, RigProp::CableFace, RIG_VIEW_FRONT, {
        key(0.00f, pose([](RigPose &p) { p.lean = -4; sym(p.shFlex, 88.0f); sym(p.shAbd, 14.0f); sym(p.elbow, 6.0f); sym(p.elbowAbd, -6.0f); sym(p.hipAbd, 8.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.45f, pose([](RigPose &p) { p.lean = -6; sym(p.shFlex, 92.0f); sym(p.shAbd, 74.0f); sym(p.elbow, 112.0f); sym(p.elbowAbd, -108.0f); sym(p.hipAbd, 8.0f); })),
        key(0.55f, pose([](RigPose &p) { p.lean = -6; sym(p.shFlex, 92.0f); sym(p.shAbd, 74.0f); sym(p.elbow, 112.0f); sym(p.elbowAbd, -108.0f); sym(p.hipAbd, 8.0f); }), RIG_EASE_IN_OUT_CUBIC),
    });

    add("cable_crunch", 2.6f, RIG_ANCHOR_ROOT, RigProp::CableHigh, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { p.rootX = 0; p.rootY = 0.50f; p.lean = 12; sym(p.hipFlex, 12.0f); sym(p.knee, 90.0f); sym(p.ankle, -90.0f);
                                         sym(p.shFlex, 168.0f); sym(p.elbow, 135.0f); sym(p.shAbd, 16.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.45f, pose([](RigPose &p) { p.rootX = -0.04f; p.rootY = 0.49f; p.lean = 62; sym(p.hipFlex, 58.0f); sym(p.knee, 90.0f); sym(p.ankle, -90.0f);
                                         sym(p.shFlex, 165.0f); sym(p.elbow, 135.0f); sym(p.shAbd, 16.0f); p.neck = 20; })),
        key(0.55f, pose([](RigPose &p) { p.rootX = -0.04f; p.rootY = 0.49f; p.lean = 62; sym(p.hipFlex, 58.0f); sym(p.knee, 90.0f); sym(p.ankle, -90.0f);
                                         sym(p.shFlex, 165.0f); sym(p.elbow, 135.0f); sym(p.shAbd, 16.0f); p.neck = 20; }), RIG_EASE_IN_OUT_CUBIC),
    });

    add("leg_press", 2.8f, ROOT_IKL, RigProp::LegPress, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { p.rootX = -0.20f; p.rootY = 0.52f; p.lean = -48; sym(p.footX, 0.47f); sym(p.footY, 1.00f); sym(p.ankle, 125.0f);
                                         sym(p.hipAbd, 13.0f); sym(p.shFlex, 20.0f); sym(p.elbow, 40.0f); sym(p.shAbd, 22.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.45f, pose([](RigPose &p) { p.rootX = -0.20f; p.rootY = 0.52f; p.lean = -48; sym(p.footX, 0.15f); sym(p.footY, 0.78f); sym(p.ankle, 125.0f);
                                         sym(p.hipAbd, 13.0f); sym(p.shFlex, 20.0f); sym(p.elbow, 40.0f); sym(p.shAbd, 22.0f); })),
        key(0.55f, pose([](RigPose &p) { p.rootX = -0.20f; p.rootY = 0.52f; p.lean = -48; sym(p.footX, 0.15f); sym(p.footY, 0.78f); sym(p.ankle, 125.0f);
                                         sym(p.hipAbd, 13.0f); sym(p.shFlex, 20.0f); sym(p.elbow, 40.0f); sym(p.shAbd, 22.0f); }), RIG_EASE_IN_OUT_CUBIC),
    });

    add("leg_curl", 2.4f, RIG_ANCHOR_ROOT, RigProp::LegCurl, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { p.rootX = 0; p.rootY = 0.60f; p.lean = 90; p.neck = -10; sym(p.hipFlex, 0.0f); sym(p.knee, 4.0f); sym(p.ankle, 0.0f);
                                         sym(p.shFlex, 90.0f); sym(p.elbow, 28.0f); sym(p.shAbd, 14.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.42f, pose([](RigPose &p) { p.rootX = 0; p.rootY = 0.60f; p.lean = 90; p.neck = -10; sym(p.hipFlex, 0.0f); sym(p.knee, 112.0f); sym(p.ankle, 0.0f);
                                         sym(p.shFlex, 90.0f); sym(p.elbow, 28.0f); sym(p.shAbd, 14.0f); })),
        key(0.52f, pose([](RigPose &p) { p.rootX = 0; p.rootY = 0.60f; p.lean = 90; p.neck = -10; sym(p.hipFlex, 0.0f); sym(p.knee, 112.0f); sym(p.ankle, 0.0f);
                                         sym(p.shFlex, 90.0f); sym(p.elbow, 28.0f); sym(p.shAbd, 14.0f); }), RIG_EASE_IN_OUT_CUBIC),
    });

    add("calf_raise", 1.8f, RIG_ANCHOR_FEET, RigProp::None, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { sym(p.ankle, 4.0f); sym(p.shFlex, 0.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.40f, pose([](RigPose &p) { sym(p.ankle, -38.0f); sym(p.shFlex, 0.0f); })),
        key(0.55f, pose([](RigPose &p) { sym(p.ankle, -38.0f); sym(p.shFlex, 0.0f); }), RIG_EASE_IN_OUT_CUBIC),
    });

    add("burpee", 3.2f, ROOT_IKL | RIG_IK_ARMS, RigProp::Mat, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { rootedLegs(p, 0, 0.905f, 0, 0, 5); p.handX = 0.03f; p.handY = 0.84f; })),
        key(0.16f, pose([](RigPose &p) { rootedLegs(p, -0.15f, 0.40f, 70, 0, 8); p.neck = -10; p.handX = 0.40f; p.handY = 0.045f; }), RIG_EASE_IN_OUT_CUBIC),
        key(0.30f, pose([](RigPose &p) { p.rootX = -0.05f; p.rootY = 0.44f; p.lean = 70.6f; p.neck = 5; sym(p.footX, -0.85f); sym(p.footY, 0.16f); sym(p.ankle, -70.0f);
                                         sym(p.hipAbd, 4.0f); p.handX = 0.40f; p.handY = 0.045f; })),
        key(0.42f, pose([](RigPose &p) { p.rootX = -0.05f; p.rootY = 0.44f; p.lean = 70.6f; p.neck = 5; sym(p.footX, -0.85f); sym(p.footY, 0.16f); sym(p.ankle, -70.0f);
                                         sym(p.hipAbd, 4.0f); p.handX = 0.40f; p.handY = 0.045f; }), RIG_EASE_IN_OUT_CUBIC),
        key(0.56f, pose([](RigPose &p) { rootedLegs(p, -0.15f, 0.40f, 70, 0, 8); p.neck = -10; p.handX = 0.40f; p.handY = 0.045f; }), RIG_EASE_OUT_BACK),
        key(0.72f, pose([](RigPose &p) { rootedLegs(p, 0, 0.905f, -2, 0, 5); sym(p.ankle, -28.0f); p.lift = 0.22f; p.handX = 0.0f; p.handY = 1.92f; sym(p.shAbd, 12.0f); })),
        key(0.86f, pose([](RigPose &p) { rootedLegs(p, -0.04f, 0.84f, 8, 0, 5); p.handX = 0.08f; p.handY = 0.86f; })),
    });

    add("mountain_climber", 1.1f, RIG_ANCHOR_ROOT | RIG_IK_ARMS, RigProp::Mat, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { p.rootX = 0; p.rootY = 0.46f; p.lean = 72; p.neck = 6; p.handX = 0.45f; p.handY = 0.045f;
                                         p.hipFlex[0] = 100; p.knee[0] = 118; p.ankle[0] = -30;
                                         p.hipFlex[1] = -2;  p.knee[1] = 0;   p.ankle[1] = -30; sym(p.hipAbd, 5.0f); }), RIG_EASE_IN_OUT_SINE),
        key(0.50f, pose([](RigPose &p) { p.rootX = 0; p.rootY = 0.46f; p.lean = 72; p.neck = 6; p.handX = 0.45f; p.handY = 0.045f;
                                         p.hipFlex[1] = 100; p.knee[1] = 118; p.ankle[1] = -30;
                                         p.hipFlex[0] = -2;  p.knee[0] = 0;   p.ankle[0] = -30; sym(p.hipAbd, 5.0f); }), RIG_EASE_IN_OUT_SINE),
    });

    add("jumping_jack", 1.2f, RIG_ANCHOR_FEET, RigProp::None, RIG_VIEW_FRONT, {
        key(0.00f, pose([](RigPose &p) { sym(p.hipAbd, 3.0f); sym(p.shAbd, 12.0f); sym(p.elbow, 8.0f); sym(p.knee, 4.0f); })),
        key(0.25f, pose([](RigPose &p) { sym(p.hipAbd, 12.0f); sym(p.shAbd, 92.0f); sym(p.elbow, 10.0f); sym(p.knee, 2.0f); sym(p.ankle, -20.0f); p.lift = 0.09f; })),
        key(0.50f, pose([](RigPose &p) { sym(p.hipAbd, 21.0f); sym(p.shAbd, 168.0f); sym(p.elbow, 6.0f); sym(p.knee, 6.0f); })),
        key(0.75f, pose([](RigPose &p) { sym(p.hipAbd, 12.0f); sym(p.shAbd, 92.0f); sym(p.elbow, 10.0f); sym(p.knee, 2.0f); sym(p.ankle, -20.0f); p.lift = 0.09f; })),
    });

    add("jump_rope", 0.6f, RIG_ANCHOR_FEET, RigProp::JumpRope, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { sym(p.shFlex, 12.0f); sym(p.shAbd, 24.0f); sym(p.elbow, 62.0f); sym(p.knee, 10.0f); sym(p.hipFlex, 6.0f); sym(p.ankle, -14.0f); p.prop = 0; }), RIG_EASE_IN_OUT_SINE),
        key(0.50f, pose([](RigPose &p) { sym(p.shFlex, 12.0f); sym(p.shAbd, 26.0f); sym(p.elbow, 58.0f); sym(p.knee, 6.0f); sym(p.hipFlex, 4.0f); sym(p.ankle, -30.0f); p.lift = 0.065f; p.prop = 180; }), RIG_EASE_IN_OUT_SINE),
        key(1.00f, pose([](RigPose &p) { sym(p.shFlex, 12.0f); sym(p.shAbd, 24.0f); sym(p.elbow, 62.0f); sym(p.knee, 10.0f); sym(p.hipFlex, 6.0f); sym(p.ankle, -14.0f); p.prop = 360; })),
    });

    add("bodyweight_squat", 2.6f, ROOT_IKL, RigProp::None, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { rootedLegs(p, -0.02f, 0.905f, 4, 0, 9); sym(p.shFlex, 4.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.45f, pose([](RigPose &p) { rootedLegs(p, -0.22f, 0.45f, 34, 0, 11); sym(p.shFlex, 124.0f); sym(p.elbow, 4.0f); p.neck = -14; })),
        key(0.55f, pose([](RigPose &p) { rootedLegs(p, -0.22f, 0.45f, 34, 0, 11); sym(p.shFlex, 124.0f); sym(p.elbow, 4.0f); p.neck = -14; }), RIG_EASE_IN_OUT_CUBIC),
    });

    add("glute_bridge", 2.6f, ROOT_IKL, RigProp::Mat, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { p.rootX = 0; p.rootY = 0.115f; p.lean = -90; p.neck = 0; sym(p.footX, 0.42f); sym(p.footY, kAnkleH); sym(p.hipAbd, 10.0f);
                                         sym(p.shFlex, 0.0f); sym(p.elbow, 0.0f); sym(p.shAbd, 12.0f); }), RIG_EASE_IN_OUT_CUBIC),
        key(0.42f, pose([](RigPose &p) { p.rootX = 0.02f; p.rootY = 0.40f; p.lean = -124; p.neck = 34; sym(p.footX, 0.42f); sym(p.footY, kAnkleH); sym(p.hipAbd, 10.0f);
                                         sym(p.shFlex, -34.0f); sym(p.elbow, 0.0f); sym(p.shAbd, 12.0f); })),
        key(0.55f, pose([](RigPose &p) { p.rootX = 0.02f; p.rootY = 0.40f; p.lean = -124; p.neck = 34; sym(p.footX, 0.42f); sym(p.footY, kAnkleH); sym(p.hipAbd, 10.0f);
                                         sym(p.shFlex, -34.0f); sym(p.elbow, 0.0f); sym(p.shAbd, 12.0f); }), RIG_EASE_IN_OUT_CUBIC),
    });

    add("toe_touch", 4.0f, RIG_ANCHOR_FEET, RigProp::None, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { p.lean = 0; sym(p.shFlex, 0.0f); sym(p.knee, 4.0f); }), RIG_EASE_IN_OUT_SINE),
        // hipFlex = lean keeps the legs vertical while the trunk hinges
        key(0.40f, pose([](RigPose &p) { p.lean = 104; p.neck = 25; sym(p.hipFlex, 104.0f); sym(p.shFlex, 104.0f); sym(p.elbow, 4.0f); sym(p.knee, 6.0f); })),
        key(0.65f, pose([](RigPose &p) { p.lean = 108; p.neck = 28; sym(p.hipFlex, 108.0f); sym(p.shFlex, 108.0f); sym(p.elbow, 4.0f); sym(p.knee, 6.0f); }), RIG_EASE_IN_OUT_SINE),
    });

    add("cat_cow", 4.0f, RIG_ANCHOR_ROOT | RIG_IK_ARMS, RigProp::Mat, RIG_VIEW_SIDE, {
        key(0.00f, pose([](RigPose &p) { p.rootX = 0; p.rootY = 0.53f; p.lean = 82; p.neck = 38; sym(p.hipFlex, 82.0f); sym(p.knee, 92.0f); sym(p.ankle, -92.0f);
                                         p.handX = 0.48f; p.handY = 0.045f; sym(p.shAbd, 8.0f); }), RIG_EASE_IN_OUT_SINE),
        key(0.50f, pose([](RigPose &p) { p.rootX = 0; p.rootY = 0.55f; p.lean = 98; p.neck = -34; sym(p.hipFlex, 98.0f); sym(p.knee, 92.0f); sym(p.ankle, -92.0f);
                                         p.handX = 0.48f; p.handY = 0.045f; sym(p.shAbd, 8.0f); }), RIG_EASE_IN_OUT_SINE),
    });

    add("arm_circles", 1.6f, RIG_ANCHOR_FEET, RigProp::None, RIG_VIEW_FRONT, {
        key(0.00f, pose([](RigPose &p) { sym(p.shFlex, 16.0f); sym(p.shAbd, 90.0f); sym(p.elbow, 4.0f); sym(p.hipAbd, 8.0f); }), RIG_EASE_IN_OUT_SINE),
        key(0.25f, pose([](RigPose &p) { sym(p.shFlex, 0.0f); sym(p.shAbd, 104.0f); sym(p.elbow, 4.0f); sym(p.hipAbd, 8.0f); }), RIG_EASE_IN_OUT_SINE),
        key(0.50f, pose([](RigPose &p) { sym(p.shFlex, -16.0f); sym(p.shAbd, 90.0f); sym(p.elbow, 4.0f); sym(p.hipAbd, 8.0f); }), RIG_EASE_IN_OUT_SINE),
        key(0.75f, pose([](RigPose &p) { sym(p.shFlex, 0.0f); sym(p.shAbd, 76.0f); sym(p.elbow, 4.0f); sym(p.hipAbd, 8.0f); }), RIG_EASE_IN_OUT_SINE),
    });
}

const QVector<ExerciseRig> &rigs()
{
    if (g_rigs.isEmpty()) build();
    return g_rigs;
}

} // namespace

void ExerciseRig::sample(float phase, RigPose *pose) const
{
    rig_interp_pose(keys.constData(), int(keys.size()), phase, pose);
}

void ExerciseRig::solve(float phase, const RigDims &dims, RigSkeleton *out, RigPose *poseOut) const
{
    RigPose p;
    sample(phase, &p);
    rig_solve(&p, &dims, flags, &params, out);
    if (poseOut) *poseOut = p;
}

const QVector<ExerciseRig> &PoseLibrary::all() { return rigs(); }

const ExerciseRig *PoseLibrary::find(const QString &poseId)
{
    for (const ExerciseRig &r : rigs())
        if (r.poseId == poseId) return &r;
    return nullptr;
}

const ExerciseRig &PoseLibrary::fallback()
{
    static const ExerciseRig idle = [] {
        ExerciseRig r;
        r.poseId = QStringLiteral("idle");
        r.loopSeconds = 3.0f;
        r.flags = RIG_ANCHOR_FEET;
        r.params = params();
        r.keys = {key(0.0f, standing()),
                  key(0.5f, pose([](RigPose &p) { sym(p.shAbd, 9.0f); sym(p.elbow, 14.0f); p.lift = 0.006f; }))};
        return r;
    }();
    return idle;
}

QStringList PoseLibrary::ids()
{
    QStringList out;
    for (const ExerciseRig &r : rigs()) out << r.poseId;
    return out;
}

RigPose PoseLibrary::standingPose() { return standing(); }

} // namespace mom
