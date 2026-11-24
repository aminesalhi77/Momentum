// src/assets_proc/rendered.h — pre-rendered 3D art (tools/render, Blender) bundled under :/art.
//
//   :/art/emblems/<leagueKey>.png        league emblem with the 3D tier numeral
//   :/art/emblems/plain_<familyKey>.png  same without the ribbon
//   :/art/trophies/<familyKey>.png       league cup with a blank plaque (the app engraves the numeral)
//   :/art/medals/medal_<tier>.png        achievement medal blank (the app embosses the glyph)
//   :/art/avatar/pose<N>.png + _parts.png  avatar shading + body-part mask (tinted live)
//   :/art/meta.json                      plaque rectangles, medal face centre/radius
//
// Every function returns a null image when the art is missing; callers then fall back to the
// vector painters, so the app still runs from a build without the asset pack.
#pragma once

#include "leagues.h"
#include "models.h"

#include <QImage>
#include <QPainter>
#include <QRectF>

namespace mom::art {

QImage renderedEmblem(int leagueIndex, bool withNumeral);
QImage renderedTrophy(LeagueFamily family);
QRectF trophyPlaqueRect(LeagueFamily family);          // 0..1 image coordinates
QImage renderedMedal(int tier);
// Medal with the achievement title engraved in 3D (English). Null when the UI language is not
// English, so translated builds fall back to the blank tier medal + embossed glyph.
QImage renderedAchievementMedal(const QString &key);
QPointF medalFaceCenter();                             // 0..1 image coordinates
double medalFaceRadius();                              // fraction of the image width

// Avatar: neutral render tinted per body part. parts: 1 torso, 2 upper arm, 3 forearm, 4 hand,
// 5 pelvis, 6 thigh, 7 shin, 8 foot, 9 head.
struct AvatarTint {
    QColor skin;
    QColor top, topTrim;       // invalid colour = part not covered (skin shows)
    QColor bottom;
    QColor shoes;
    bool sleevesUpper = true, sleevesLower = false, longBottoms = false;
    double definition = 0.0;   // 0..1 extra contrast for muscle definition
};
QImage renderedAvatar(int pose, const AvatarTint &tint);
bool hasRenderedAvatar();

struct ArtFx {
    double sheen = -1.0;       // phase 0..1 of a diagonal shine sweep; < 0 = none
    double sheenStrength = 0.45;
    bool grey = false;         // locked: desaturated + dimmed
    double darken = 0.0;       // 0..1 black overlay (back face while flipping)
};
// Draws img into target (painter coordinates), scaled once per device size and cached under key.
void drawArt(QPainter *p, const QRectF &target, const QString &key, const QImage &img, const ArtFx &fx = {});

} // namespace mom::art
