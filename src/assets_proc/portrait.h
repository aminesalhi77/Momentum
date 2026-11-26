// src/assets_proc/portrait.h — the player's portrait: a bold, game-style head-and-shoulders
// picture in a league frame (it replaces the full-body avatar everywhere).
//
//   species   : human, wolf, bear, fox, panda, lion, gorilla, bull, eagle, orc, skeleton,
//               cyborg, yeti, dragon, demon, alien — new ones unlock as you climb
//   items     : hair (humans, orcs), beard, eyewear, headwear, face paint, neckwear, background
//   from rank : the frame (league colours) and the aura (Diamond and up)
//   mood      : determined · fired up (7+ day streak) · sweaty (trained today) · tired (decaying)
//
// Everything is vector, drawn on a 1000 × 1000 canvas and scaled, so it is crisp at 32 px and at
// 512 px and costs no image assets. Colours come from the look, so every choice previews live.
#pragma once

#include "models.h"

#include <QPainter>
#include <QPixmap>
#include <QString>

namespace mom::art {

enum class PortraitMood { Determined = 0, FiredUp, Sweaty, Tired };
enum class PortraitSlot { Species = 0, Headwear, Eyewear, FacePaint, Neckwear, Background, Hair, Beard,
                          EyeShape, Nose, Cheeks, Jaw, Brows, Count };

struct PortraitSpec {
    AvatarLook look;
    int leagueIndex = 0;
    PortraitMood mood = PortraitMood::Determined;
    double time = 0.0;           // seconds: blinking, aura, fired-up flames
    bool frame = true;           // league frame ring
    bool background = true;
    double zoom = 1.0;           // > 1 = close-up on the face (editor thumbnails for face shapes)
};

void paintPortrait(QPainter *p, const QRectF &r, const PortraitSpec &s);
QPixmap portraitPixmap(const PortraitSpec &s, int size, qreal dpr = 1.0);

// Catalogue per slot: how many choices, their names, and the league index that unlocks each.
int slotCount(PortraitSlot slot);
QString slotItemName(PortraitSlot slot, int index);
int slotUnlockLeague(PortraitSlot slot, int index);
QString slotName(PortraitSlot slot);
// Which slots make sense for a species (hair and beards only on humanoid heads).
bool slotApplies(PortraitSlot slot, int species);

// Whether this item is available: league unlocks, plus season rewards (look.seasonRewards).
bool itemUnlocked(PortraitSlot slot, int index, const AvatarLook &look, int leagueIndex);
// Season-reward bit an item needs (0 = a normal league unlock).
int seasonRewardBit(PortraitSlot slot, int index);
// Clamps every item to what the league has unlocked (keeps the user's picks otherwise).
AvatarLook clampPortrait(AvatarLook look, int leagueIndex);
// Mood from the player's state.
PortraitMood moodFor(int streakDays, bool trainedToday, bool decaying);

} // namespace mom::art
