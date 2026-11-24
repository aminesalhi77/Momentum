// tools/rigexport.cpp — dumps every exercise rig as solved 3D joint positions (JSON) for the
// Blender render pipeline in tools/render/. The rig is solved with the proportions of the
// render character so feet anchoring and hand IK land exactly on the 3D body.
//
//   momentum_rigexport out.json [framesPerSecond=16]
#include "poselibrary.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cmath>

using namespace mom;

static RigDims renderDims()
{
    RigDims d;
    rig_default_dims(&d);
    // Measured on the render character (metres, 1.79 m tall).
    d.trunk = 0.50f; d.neck = 0.10f; d.headR = 0.11f;
    d.upperArm = 0.278f; d.foreArm = 0.34f;          // elbow -> grip centre
    d.thigh = 0.443f; d.shin = 0.445f;
    d.footFwd = 0.20f; d.footBack = 0.06f; d.ankleH = 0.084f;
    d.shoulderHalf = 0.152f; d.hipHalf = 0.082f;
    return d;
}

static const char *propName(RigProp p)
{
    switch (p) {
    case RigProp::None: return "none";
    case RigProp::Barbell: return "barbell";
    case RigProp::BarbellBack: return "barbell_back";
    case RigProp::BenchBarbell: return "bench_barbell";
    case RigProp::Dumbbells: return "dumbbells";
    case RigProp::DumbbellTwoHand: return "dumbbell_two_hand";
    case RigProp::PullupBar: return "pullup_bar";
    case RigProp::DipBars: return "dip_bars";
    case RigProp::CableFace: return "cable_face";
    case RigProp::CableHigh: return "cable_high";
    case RigProp::LegPress: return "leg_press";
    case RigProp::LegCurl: return "leg_curl";
    case RigProp::JumpRope: return "jump_rope";
    case RigProp::Mat: return "mat";
    }
    return "none";
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QString out = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral("rigs.json");
    const double fps = argc > 2 ? QString::fromLocal8Bit(argv[2]).toDouble() : 16.0;
    const RigDims dims = renderDims();

    QJsonArray rigs;
    for (const ExerciseRig &r : PoseLibrary::all()) {
        // Short loops still get enough frames for smooth playback; long holds are capped.
        const int frames = qBound(16, int(std::lround(r.loopSeconds * fps)), 48);
        QJsonArray fr;
        for (int i = 0; i < frames; ++i) {
            const float phase = float(i) / float(frames);
            RigSkeleton s;
            RigPose pose;
            r.solve(phase, dims, &s, &pose);
            QJsonArray joints;
            for (int j = 0; j < RJ_COUNT; ++j)
                joints.append(QJsonArray{s.j[j].x, s.j[j].y, s.j[j].z});
            fr.append(QJsonObject{{"joints", joints}, {"trunk", s.trunkAngle}, {"head", s.headAngle},
                                  {"prop", pose.prop}});
        }
        rigs.append(QJsonObject{{"id", r.poseId}, {"loopSeconds", r.loopSeconds}, {"prop", propName(r.prop)},
                                {"view", r.preferredView}, {"anchorX", r.params.anchorX},
                                {"anchorY", r.params.anchorY}, {"frames", fr}});
    }
    QFile f(out);
    if (!f.open(QIODevice::WriteOnly)) return 1;
    f.write(QJsonDocument(QJsonObject{{"rigs", rigs}}).toJson(QJsonDocument::Indented));
    return 0;
}
