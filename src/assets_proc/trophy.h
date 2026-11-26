// src/assets_proc/trophy.h — procedural trophies: a cup/statue per league family carrying the
// league emblem, and a medal per achievement with a hand-drawn glyph. All animate by `phase`.
#pragma once

#include "achievements.h"

#include <QPainter>
#include <QPixmap>

namespace mom::art {

struct TrophyOptions {
    double phase = 0.0;      // idle loop: shine sweep, glow pulse, bobbing / rotation
    bool locked = false;
    double hover = 0.0;      // 0..1 lift + glow on hover
    double spin = 0.0;       // radians: turntable spin (hover) / coin flip (medals)
    double appear = 1.0;     // 0..1 unlock drop-in (scale overshoot)
    bool still = false;      // the trophy itself stays put; only light and effects move (trophyfx.h)
};

void paintLeagueTrophy(QPainter *p, const QRectF &r, int leagueIndex, const TrophyOptions &o = {});
void paintAchievementTrophy(QPainter *p, const QRectF &r, const AchievementDef &a, const TrophyOptions &o = {});
// key = "league:<key>" or "ach:<key>"
void paintTrophyByKey(QPainter *p, const QRectF &r, const QString &key, const TrophyOptions &o = {});
void paintAchievementGlyph(QPainter *p, const QPointF &c, double size, AchievementIcon icon, const QColor &color);

QPixmap trophyPixmap(const QString &key, int size, const TrophyOptions &o = {}, qreal dpr = 1.0);

} // namespace mom::art
