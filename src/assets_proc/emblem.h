// src/assets_proc/emblem.h — procedural league emblems: 13 family silhouettes × numeral
// variations (pips, rings, feathers, facets, shards) × per-tier palettes = 55 unique badges.
#pragma once

#include <QPainter>
#include <QPixmap>

namespace mom::art {

struct EmblemOptions {
    double phase = 0.0;        // 0..1 idle animation (shine sweep, glow pulse, orbiting shards)
    bool locked = false;       // greyed out with a padlock
    bool showNumeral = true;   // ribbon with the Roman numeral
    bool glow = true;
    double spin = 0.0;         // radians around the vertical axis (rank-up flip, hover tilt)
    double bob = 0.0;          // 0..1 amplitude of the idle float
    bool particles = true;     // embers / sparkles for high leagues
};

void paintEmblem(QPainter *p, const QRectF &r, int leagueIndex, const EmblemOptions &o = {});
QPixmap emblemPixmap(int leagueIndex, int size, const EmblemOptions &o = {}, qreal dpr = 1.0);

// Shared helpers used by trophies too.
void paintShineSweep(QPainter *p, const QPainterPath &clip, double phase, double strength = 0.45);
void paintPadlock(QPainter *p, const QPointF &c, double size, const QColor &color);
void paintSparkles(QPainter *p, double phase, int count, double radius, const QColor &color, int seed = 0);
QPainterPath starPath(const QPointF &c, int points, double outer, double inner, double rotDeg = -90);

} // namespace mom::art
