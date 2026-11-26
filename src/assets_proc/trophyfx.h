// src/assets_proc/trophyfx.h — living light around a trophy that itself stays still.
//
// Every effect is a pure function of time, so the trophy room, the unlock moment and the
// share cards draw the same thing with no particle state to keep:
//   back layer  : spotlight cone, glow halo, slow light rays (rare trophies), shelf reflection
//   front layer : the family's own particles — warm motes (wood, bronze), a cool glint (silver),
//                 rising embers + star twinkles (gold), prism sparkles (platinum, diamond),
//                 orbiting sparks (master … legend), an energy aura (mythic, obsidian, black crystal)
#pragma once

#include <QColor>
#include <QPainter>
#include <QRectF>
#include <QString>

namespace mom::art {

enum class TrophyFxKind { Warm, Cool, Gold, Prism, Royal, Mythic };

struct TrophyFxStyle {
    TrophyFxKind kind = TrophyFxKind::Warm;
    QColor glow, spark, deep;      // halo colour, particle colour, aura's dark core
    int rarity = 0;                // 0 common … 4 legendary: more light, more particles, rays from 3
};

// Style for "league:<key>" / "ach:<key>" trophy keys.
TrophyFxStyle trophyFxStyle(const QString &key);

// art = the square the trophy is drawn in. t = seconds. intensity 0..1 (hover / unlock push it to 1).
void paintTrophyFxBack(QPainter *p, const QRectF &art, const TrophyFxStyle &s, double t, double intensity);
void paintTrophyFxFront(QPainter *p, const QRectF &art, const TrophyFxStyle &s, double t, double intensity);

// Locked trophies: a quiet ring around the silhouette showing how close it is (0..1; < 0 = no ring).
void paintTrophyProgressRing(QPainter *p, const QRectF &art, double progress, const QColor &color);

// Unlock moment, k = 0 → 1 over ~1.2 s: light floods in from behind, a shockwave ring runs out.
void paintTrophyUnlockBurst(QPainter *p, const QPointF &c, double size, const TrophyFxStyle &s, double k);

} // namespace mom::art
