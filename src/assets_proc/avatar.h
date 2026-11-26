// src/assets_proc/avatar.h — the evolving avatar. Built on the same anatomical figure
// renderer and C pose solver as the exercise previews, so poses are real joint angles.
//   muscle definition : Wood 0 · Bronze 1 · Silver 2 · Gold 3 · Platinum 4 · Diamond+ 5
//   poses             : relaxed → hands on hips → fist up → flex → double biceps → hero
//   aura              : none < Diamond · glow · sparks (Master–Mythic) · flames (Obsidian) · crystals
// Idle animation (breathing, weight shift, blinking, pose-specific squeezes) comes from `phase`.
#pragma once

#include "models.h"

#include <QPainter>
#include <QPixmap>

namespace mom::art {

struct AvatarSpec {
    AvatarLook look;
    int leagueIndex = 0;
    double phase = 0.0;          // idle loop 0..1 (≈ 4 s)
    double time = 0.0;           // seconds, drives blinking independent of the loop
    bool aura = true;
    bool platform = true;
    double celebrate = 0.0;      // 0..1 rank-up "pose hit"
    int poseOverride = -1;       // editor preview of a specific pose
    int poseFrom = -1;           // animated pose change: blend from this pose …
    double poseBlend = 1.0;      // … 0 = poseFrom, 1 = target pose
    int mood = 0;                // portrait mood (portrait.h PortraitMood)
};

void paintAvatar(QPainter *p, const QRectF &r, const AvatarSpec &s);
QPixmap avatarPixmap(const AvatarSpec &s, const QSize &size, qreal dpr = 1.0);

// Rank-derived look (keeps cosmetic choices, clamps pose/outfit to what's unlocked).
AvatarLook evolveLook(AvatarLook base, int leagueIndex);
int muscleDefForLeague(int leagueIndex);
int auraForLeague(int leagueIndex);
int maxPoseForLeague(int leagueIndex);
double bodyFat(const AvatarLook &look);

int outfitCount();
QString outfitName(int outfitId);
int outfitUnlockLeague(int outfitId);
int poseCount();
QString poseName(int poseId);
int poseUnlockLeague(int poseId);

int skinToneCount();
QColor skinColor(int tone);
int eyeColorCount();
QColor eyeColor(int idx);
QString eyeColorName(int idx);
int hairColorCount();
QColor hairColor(int idx);
int hairStyleCount();
QString hairStyleName(int idx);
int beardCount();
QString beardName(int idx);
int glassesCount();
QString glassesName(int idx);
QColor outfitBaseColor(int idx);

} // namespace mom::art
