// src/assets_proc/figure.h — anatomical figure renderer shared by the exercise previews and
// the avatar. Input is a solved RigSkeleton; output is a list of depth-tagged draw items so
// props (bars, benches, ropes) interleave correctly with near/far limbs.
//
// Style: continuous silhouettes built from per-bone muscle profiles (anterior / posterior /
// lateral / medial half-widths) smoothed with Catmull-Rom splines, three-tone key lighting
// and a coloured rim light. Faces are drawn in head space (metres) through a QTransform.
#pragma once

#include "models.h"
#include "rig_interp.h"

#include <QPainter>
#include <QPainterPath>
#include <QVector>
#include <functional>

namespace mom::art {

struct Projector {
    int view = RIG_VIEW_SIDE;
    double scale = 100.0;      // px per metre
    QPointF origin;            // screen position of world (0, 0)
    QPointF pt(const RigVec3 &w, double *depth = nullptr) const;
    double depth(const RigVec3 &w) const;
};

struct DrawItem {
    double depth;              // larger = nearer the camera
    std::function<void(QPainter *)> draw;
};

struct FigureStyle {
    QColor skin = QColor(0xC9D2DE);
    int muscleDef = 2;                 // 0..5: bulk + definition lines
    double fat = 0.0;                  // -0.4 (lean) .. 1.2 (heavy), from weight & height
    // face
    bool face = true;
    QColor eye = QColor(0x5B3A1E);
    int glasses = 0;                   // 0 none, 1 round, 2 rectangular, 3 sport shades, 4 aviator
    int beard = 0;                     // 0 none, 1 stubble, 2 short, 3 full, 4 goatee, 5 moustache
    double blink = 1.0;                // 1 open … 0 closed
    double smile = 0.3;
    int hairStyle = 2;                 // see avatar.h hairStyleName()
    QColor hair = QColor(0x1E2430);
    // clothing
    bool shirt = false;
    int sleeves = 1;                   // 0 tank, 1 short, 2 long
    QColor top = QColor(0x334155);
    QColor bottom = QColor(0x1E293B);
    QColor shoe = QColor(0x1F2937);
    QColor sole = QColor(0xE2E8F0);
    QColor trim = QColor(0xF59E0B);
    int pattern = 0;                   // 0 none, 1 side stripes, 2 crystal seams, 3 chevron
    bool shoulderPads = false, belt = false, wristbands = false;
    // light
    QColor rim = QColor(0x93C5FD);
    double rimStrength = 0.45;
    // muscle highlight (exercise previews)
    MuscleMask primary = 0, secondary = 0;
    double pulse = 1.0;
};

void buildFigure(QVector<DrawItem> &items, const Projector &pr, const RigSkeleton &sk,
                 const RigDims &dims, const FigureStyle &st);

// Catmull-Rom spline through the points, as a closed cubic path.
QPainterPath smoothClosed(const QVector<QPointF> &pts, double tension = 1.0);

} // namespace mom::art
