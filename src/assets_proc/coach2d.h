// src/assets_proc/coach2d.h — the Momentum coach: a flat 2D illustrated athlete (faceless,
// short hair, black cap, black t-shirt, red shorts, black trainers) on a clean white card.
//
// He is drawn live from the solved exercise rig (poselibrary / rig_interp), so every exercise,
// rep tempo and custom movement gets the same character with no image assets. Each body part is
// the silhouette of a few 3D "balls" projected through a three-quarter camera; parts that belong
// together (thigh + shin, upper arm + forearm) are merged into one shape, so joints never show
// seams. Flat two-tone shading (a shade crescent away from the key light) gives the form.
#pragma once

#include "models.h"
#include "poselibrary.h"

#include <QColor>
#include <QPainter>
#include <QRectF>

namespace mom::art {

struct CoachLook {
    QColor skin = QColor(0xEDB792), skinShade = QColor(0xD69473);
    QColor hair = QColor(0x2B201A), hairShade = QColor(0x1C1511);
    QColor cap = QColor(0x1E2026), capShade = QColor(0x111216), capBrimUnder = QColor(0x0B0C0E);
    QColor shirt = QColor(0x24262D), shirtShade = QColor(0x15161A);
    QColor shorts = QColor(0xE3283A), shortsShade = QColor(0xB31B2B);
    QColor shoe = QColor(0x1D1F24), shoeShade = QColor(0x0F1013), sole = QColor(0xEDEEF1);
    QColor accent = QColor(0xE3283A);           // brand crimson: cap button, waistband trim
    QColor outline = QColor(0x15161A);
};

struct CoachScene {
    int view = RIG_VIEW_SIDE;                   // SIDE = three-quarter, FRONT = near-front
    bool props = true;
    bool shadow = true;
    bool background = true;                     // white card fill
    bool skeleton = false;
    MuscleMask primary = 0, secondary = 0;      // glowing worked muscles
    double pulse = 1.0;
    QColor cardTop = QColor(0xFFFFFF), cardBottom = QColor(0xF3F4F7);
};

// Paints one frame of the exercise loop into r. phase in [0, 1).
void paintCoach(QPainter *p, const QRectF &r, const ExerciseRig &rig, float phase, const CoachScene &scene,
                const CoachLook &look = CoachLook());

// Camera yaw (degrees from the pure side view) used for a rig and view.
double coachYaw(const ExerciseRig &rig, int view);

} // namespace mom::art
