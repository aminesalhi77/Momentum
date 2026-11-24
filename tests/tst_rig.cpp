// tests/tst_rig.cpp — C module (extern "C") interpolation, IK and anchoring.
#include "exercisecatalog.h"
#include "poselibrary.h"
#include "rig_interp.h"

#include <QtTest>
#include <cmath>

using namespace mom;

class TstRig : public QObject {
    Q_OBJECT
private slots:
    void easingEndpoints();
    void interpBone();
    void interpWrapsAndIsContinuous();
    void ikReachesTarget();
    void feetAnchorTouchesGround();
    void handsAnchorPinsBar();
    void legIkKeepsFeetPlanted();
    void everyBuiltinHasARig();
};

void TstRig::easingEndpoints()
{
    for (int m = 0; m <= RIG_EASE_OUT_BACK; ++m) {
        QCOMPARE(rig_ease(m, 0.0f), 0.0f);
        QCOMPARE(rig_ease(m, 1.0f), 1.0f);
    }
    QVERIFY(std::fabs(rig_ease(RIG_EASE_IN_OUT_CUBIC, 0.5f) - 0.5f) < 1e-5f);
}

void TstRig::interpBone()
{
    QCOMPARE(rig_interp_bone(10.0f, 30.0f, 0.5f, RIG_EASE_LINEAR), 20.0f);
    QCOMPARE(rig_interp_bone(10.0f, 30.0f, 1.0f, RIG_EASE_IN_OUT_SINE), 30.0f);
}

void TstRig::interpWrapsAndIsContinuous()
{
    const ExerciseRig *r = PoseLibrary::find(QStringLiteral("barbell_squat"));
    QVERIFY(r);
    RigPose a, b;
    r->sample(0.999f, &a);
    r->sample(0.0f, &b);
    QVERIFY(std::fabs(a.rootY - b.rootY) < 0.01f);    // loop closes smoothly
    RigPose mid;
    r->sample(0.48f, &mid);
    QVERIFY(mid.rootY < 0.5f);
}

void TstRig::ikReachesTarget()
{
    float a1 = 0, a2 = 0;
    const int ok = rig_ik_two_bone(0, 0, 0.3f, -0.4f, 0.3f, 0.3f, 1, &a1, &a2);
    QCOMPARE(ok, 1);
    const float ex = 0.3f * std::cos(a1 * float(M_PI) / 180.f), ey = 0.3f * std::sin(a1 * float(M_PI) / 180.f);
    const float hx = ex + 0.3f * std::cos(a2 * float(M_PI) / 180.f), hy = ey + 0.3f * std::sin(a2 * float(M_PI) / 180.f);
    QVERIFY(std::fabs(hx - 0.3f) < 1e-3f);
    QVERIFY(std::fabs(hy + 0.4f) < 1e-3f);
    QCOMPARE(rig_ik_two_bone(0, 0, 5, 0, 0.3f, 0.3f, 1, &a1, &a2), 0);   // out of reach → clamped
}

void TstRig::feetAnchorTouchesGround()
{
    RigDims d; rig_default_dims(&d);
    for (const char *id : {"bicep_curl", "calf_raise", "push_up", "toe_touch"}) {
        const ExerciseRig *r = PoseLibrary::find(QString::fromLatin1(id));
        QVERIFY(r);
        RigSkeleton s;
        RigPose p;
        r->solve(0.3f, d, &s, &p);
        const float minY = std::min({s.j[RJ_HEEL_L].y, s.j[RJ_TOE_L].y, s.j[RJ_HEEL_R].y, s.j[RJ_TOE_R].y});
        QVERIFY2(std::fabs(minY - p.lift) < 1e-4f, id);
    }
}

void TstRig::handsAnchorPinsBar()
{
    RigDims d; rig_default_dims(&d);
    const ExerciseRig *r = PoseLibrary::find(QStringLiteral("pull_up"));
    for (float t : {0.0f, 0.25f, 0.45f, 0.8f}) {
        RigSkeleton s;
        r->solve(t, d, &s);
        const float hy = 0.5f * (s.j[RJ_HAND_L].y + s.j[RJ_HAND_R].y);
        QVERIFY(std::fabs(hy - r->params.anchorY) < 1e-4f);
    }
}

void TstRig::legIkKeepsFeetPlanted()
{
    RigDims d; rig_default_dims(&d);
    const ExerciseRig *r = PoseLibrary::find(QStringLiteral("barbell_squat"));
    for (float t : {0.0f, 0.2f, 0.5f, 0.7f}) {
        RigSkeleton s;
        r->solve(t, d, &s);
        QVERIFY(std::fabs(s.j[RJ_ANKLE_L].x) < 1e-3f);
        QVERIFY(std::fabs(s.j[RJ_ANKLE_L].y - d.ankleH) < 1e-3f);
        QVERIFY(s.j[RJ_KNEE_L].x > s.j[RJ_ANKLE_L].x - 0.05f);   // knees bend forward
    }
}

void TstRig::everyBuiltinHasARig()
{
    for (const Exercise &e : ExerciseCatalog::builtins())
        QVERIFY2(PoseLibrary::find(e.poseId) != nullptr, qPrintable(e.slug));
    QVERIFY(PoseLibrary::all().size() >= 25);
}

QTEST_GUILESS_MAIN(TstRig)
#include "tst_rig.moc"
