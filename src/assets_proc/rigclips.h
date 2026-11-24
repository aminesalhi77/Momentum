// src/assets_proc/rigclips.h — pre-rendered exercise clips (tools/render → assets/rigs).
//
// Each built-in pose ships as a 3D-rendered frame sequence per view plus a muscle mask per frame:
//   :/rigs/<poseId>/meta.json         { loopSeconds, frames, views: { "0": { joints: [[[x,y]...]] } } }
//   :/rigs/<poseId>/v<view>/f###.jpg  studio frame
//   :/rigs/<poseId>/v<view>/m###.png  muscle mask (grey = muscle index * 15, alpha = coverage)
// Poses without clips (imported packs) fall back to the vector RigRenderer.
#pragma once

#include "models.h"

#include <QCache>
#include <QHash>
#include <QImage>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QVector>

namespace mom::art {

class RigClips {
public:
    static RigClips &instance();

    bool has(const QString &poseId);
    int frameCount(const QString &poseId);
    double loopSeconds(const QString &poseId);

    QImage frame(const QString &poseId, int view, int index);
    // Tinted overlay (premultiplied ARGB) for the given muscles; null image when nothing to show.
    QImage muscleOverlay(const QString &poseId, int view, int index, MuscleMask primary, MuscleMask secondary,
                         const QColor &primaryColor, const QColor &secondaryColor);
    // Joint positions in 0..1 image coordinates, in RigJoint order.
    QVector<QPointF> joints(const QString &poseId, int view, int index);
    // Union of all joints over the loop (0..1), padded for the head, hands and props.
    QRectF subjectBounds(const QString &poseId, int view);

private:
    struct Meta {
        bool ok = false;
        int frames = 0;
        double loopSeconds = 2.0;
        QVector<QVector<QVector<QPointF>>> joints;   // [view][frame][joint]
        QRectF bounds[2];
    };
    const Meta &meta(const QString &poseId);
    QImage load(const QString &path);

    QHash<QString, Meta> m_meta;
    QCache<QString, QImage> m_images{140};      // decoded frames + masks (cost = 1 each)
    QCache<QString, QImage> m_overlays{48};
};

} // namespace mom::art
