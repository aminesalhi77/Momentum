// src/assets_proc/rigrenderer.h — animated exercise preview: solved rig → anatomical figure
// (figure.h) + props, with muscle highlights and an optional skeleton overlay.
#pragma once

#include "models.h"
#include "poselibrary.h"

#include <QHash>
#include <QPainter>

namespace mom::art {

struct RigRenderOptions {
    int view = RIG_VIEW_SIDE;
    bool muscles = true;
    bool skeleton = false;
    bool props = true;
    bool floor = true;
    bool useAvatar = false;          // render the user's avatar instead of the studio mannequin
    AvatarLook look;
    QColor rim = QColor(0x93C5FD);
    bool clips = false;              // legacy pre-rendered 3D clips (no longer bundled)
    bool coach = true;               // the 2D illustrated coach (coach2d.h) on a white card
    bool background = true;          // coach: paint the white card behind him
};

class RigRenderer {
public:
    RigRenderer();
    void setExercise(const ExerciseRig *rig, MuscleMask primary, MuscleMask secondary);
    const ExerciseRig *rig() const { return m_rig; }
    void paint(QPainter *p, const QRectF &r, float phase, const RigRenderOptions &o);
    bool hasClip() const;            // a pre-rendered 3D clip exists for this pose

private:
    void paintClip(QPainter *p, const QRectF &r, float phase, const RigRenderOptions &o);
    QRectF stage(int view);
    const ExerciseRig *m_rig = nullptr;
    MuscleMask m_primary = 0, m_secondary = 0;
    RigDims m_dims{};
    QHash<int, QRectF> m_stage;
};

} // namespace mom::art
