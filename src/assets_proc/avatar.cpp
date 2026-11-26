// src/assets_proc/avatar.cpp
#include "avatar.h"
#include "portrait.h"
#include "rendered.h"
#include "artutil.h"
#include "figure.h"
#include "leagues.h"
#include "rig_interp.h"

#include <QCoreApplication>
#include <QPainterPath>
#include <QtMath>
#include <cstring>

namespace mom::art {

namespace {

using F = LeagueFamily;

struct OutfitDef {
    const char *name;
    int unlockLeague;
    int sleeves;            // 0 tank, 1 short, 2 long
    QRgb trim;
    int pattern;
    bool shoulderPads, belt, wristbands;
    QRgb fixedColor;        // 0 = use the chosen fabric colour
};

const OutfitDef kOutfits[] = {
    {QT_TRANSLATE_NOOP("Avatar", "Starter Tee"),         0,  1, 0x94A3B8, 0, false, false, false, 0},
    {QT_TRANSLATE_NOOP("Avatar", "Bronze Tank"),         7,  0, 0xCD7F32, 1, false, false, false, 0},
    {QT_TRANSLATE_NOOP("Avatar", "Silver Compression"),  14, 2, 0xCFD8E3, 1, false, false, false, 0},
    {QT_TRANSLATE_NOOP("Avatar", "Gold Trim Singlet"),   21, 0, 0xFFD24A, 1, false, false, true,  0},
    {QT_TRANSLATE_NOOP("Avatar", "Platinum Longsleeve"), 28, 2, 0x7FE3C8, 3, false, false, false, 0},
    {QT_TRANSLATE_NOOP("Avatar", "Diamond Singlet"),     33, 0, 0x8FD3FF, 2, false, false, true,  0},
    {QT_TRANSLATE_NOOP("Avatar", "Champion Belt"),       38, 0, 0xFFD24A, 3, false, true,  true,  0},
    {QT_TRANSLATE_NOOP("Avatar", "Obsidian Plate"),      43, 1, 0xA855F7, 2, true,  true,  true,  0x17121F},
    {QT_TRANSLATE_NOOP("Avatar", "Black Crystal Armor"), 48, 1, 0xE879F9, 2, true,  true,  true,  0x0E0A16},
};

const struct { const char *name; int unlock; } kPoses[] = {
    {QT_TRANSLATE_NOOP("Avatar", "Relaxed"), 0},
    {QT_TRANSLATE_NOOP("Avatar", "Hands on hips"), 14},
    {QT_TRANSLATE_NOOP("Avatar", "Fist up"), 21},
    {QT_TRANSLATE_NOOP("Avatar", "Flex"), 28},
    {QT_TRANSLATE_NOOP("Avatar", "Double biceps"), 33},
    {QT_TRANSLATE_NOOP("Avatar", "Hero"), 43},
};

const QRgb kSkin[] = {0xFBE3D0, 0xF3CDB0, 0xE7B48F, 0xD39B74, 0xBF8459, 0xA56D46, 0x8A5636, 0x6E4128, 0x55301D, 0x3D2216};
const QRgb kEyes[] = {0x5B3A1E, 0x2E1C10, 0x4A7A3A, 0x3B6EA8, 0x7A8B99, 0x8A6A2E, 0x2F6F6A, 0x6B4C9A};
const char *kEyeNames[] = {QT_TRANSLATE_NOOP("Avatar", "Brown"), QT_TRANSLATE_NOOP("Avatar", "Dark brown"),
                           QT_TRANSLATE_NOOP("Avatar", "Green"), QT_TRANSLATE_NOOP("Avatar", "Blue"),
                           QT_TRANSLATE_NOOP("Avatar", "Grey"), QT_TRANSLATE_NOOP("Avatar", "Hazel"),
                           QT_TRANSLATE_NOOP("Avatar", "Teal"), QT_TRANSLATE_NOOP("Avatar", "Violet")};
const QRgb kHair[] = {0x16110E, 0x3B2416, 0x6B4226, 0xA0703F, 0xD9B46A, 0xEAD7A7, 0x8E3B22, 0x9CA3AF, 0xE5E7EB, 0x2563EB};
const char *kHairNames[] = {QT_TRANSLATE_NOOP("Avatar", "Bald"), QT_TRANSLATE_NOOP("Avatar", "Buzz cut"),
                            QT_TRANSLATE_NOOP("Avatar", "Crew cut"), QT_TRANSLATE_NOOP("Avatar", "Quiff"),
                            QT_TRANSLATE_NOOP("Avatar", "Side part"), QT_TRANSLATE_NOOP("Avatar", "Curls"),
                            QT_TRANSLATE_NOOP("Avatar", "Long"), QT_TRANSLATE_NOOP("Avatar", "Top knot")};
const char *kBeardNames[] = {QT_TRANSLATE_NOOP("Avatar", "Clean shaven"), QT_TRANSLATE_NOOP("Avatar", "Stubble"),
                             QT_TRANSLATE_NOOP("Avatar", "Short beard"), QT_TRANSLATE_NOOP("Avatar", "Full beard"),
                             QT_TRANSLATE_NOOP("Avatar", "Goatee"), QT_TRANSLATE_NOOP("Avatar", "Moustache")};
const char *kGlassesNames[] = {QT_TRANSLATE_NOOP("Avatar", "None"), QT_TRANSLATE_NOOP("Avatar", "Round"),
                               QT_TRANSLATE_NOOP("Avatar", "Rectangular"), QT_TRANSLATE_NOOP("Avatar", "Sport shades"),
                               QT_TRANSLATE_NOOP("Avatar", "Aviators")};
const QRgb kOutfitBase[] = {0x334155, 0xB91C1C, 0x1D4ED8, 0x047857, 0x6D28D9, 0x0F172A};

template <class T> void both(T (&a)[2], T v) { a[0] = v; a[1] = v; }

// Avatar poses are real rig poses (front view, feet anchored). Idle motion is layered on top.
RigPose avatarPose(int id, double phase, double celebrate)
{
    RigPose p;
    std::memset(&p, 0, sizeof p);
    const double br = std::sin(phase * 2 * M_PI);              // breathing
    const double sway = std::sin(phase * 2 * M_PI + 0.7);      // weight shift
    both(p.hipAbd, float(5));
    both(p.knee, float(3));
    both(p.footY, 0.07f);
    p.lift = float(0.004 * br);
    p.neck = float(-1.0 * br);
    auto relaxed = [&](int s) { p.shAbd[s] = float(9 + 1.6 * br); p.elbow[s] = 14; p.shFlex[s] = 3; };
    auto onHip = [&](int s) { p.shAbd[s] = float(50 + 1.5 * br); p.shFlex[s] = -10; p.elbow[s] = 25; p.elbowAbd[s] = -100; };
    auto flexArm = [&](int s, double squeeze) {
        p.shAbd[s] = float(92 + 3 * squeeze); p.elbowAbd[s] = float(80 + 14 * squeeze); p.elbow[s] = 8; p.shFlex[s] = 6;
    };
    const double squeeze = std::max(0.0, std::sin(phase * 2 * M_PI * 2));   // two flex pulses per loop
    switch (id) {
    case 1: onHip(0); onHip(1); both(p.hipAbd, float(7)); break;
    case 2: relaxed(0); p.shAbd[1] = float(150 + 4 * squeeze); p.elbowAbd[1] = float(24 - 6 * squeeze); p.elbow[1] = 12; both(p.hipAbd, float(7)); break;
    case 3: onHip(0); flexArm(1, squeeze); both(p.hipAbd, float(7)); break;
    case 4: flexArm(0, squeeze); flexArm(1, squeeze); both(p.hipAbd, float(8)); p.neck = float(-3 - br); break;
    case 5: onHip(0); p.shAbd[1] = float(166 + 3 * br); p.elbowAbd[1] = 10; p.elbow[1] = 6; both(p.hipAbd, float(10)); p.neck = -5; break;
    default: relaxed(0); relaxed(1); break;
    }
    // subtle weight shift: one hip drops while the other leg straightens
    p.hipAbd[0] += float(1.2 * sway);
    p.hipAbd[1] -= float(1.2 * sway);
    p.lean = float(0.6 * sway);
    if (celebrate > 0) {
        for (int s = 0; s < 2; ++s) {
            p.shAbd[s] += float((156 - p.shAbd[s]) * celebrate);
            p.elbowAbd[s] += float((12 - p.elbowAbd[s]) * celebrate);
            p.elbow[s] += float((6 - p.elbow[s]) * celebrate);
            p.shFlex[s] += float((0 - p.shFlex[s]) * celebrate);
        }
        p.lift += float(0.05 * std::sin(celebrate * M_PI));
        p.neck += float(-8 * celebrate);
    }
    return p;
}

void paintAura(QPainter *p, const QRectF &body, const QRectF &bounds, const LeaguePalette &pal, int level, double phase, double celebrate)
{
    if (level <= 0 && celebrate <= 0) return;
    const QPointF c = body.center();
    // the glow must fade out completely inside the widget, never be cut by its edges
    const double R = qMin(body.height() * 0.55,
                          qMin(c.y() - bounds.top(), bounds.bottom() - c.y()) + body.height() * 0.08);
    const double sx = qMin(0.75, qMin(c.x() - bounds.left(), bounds.right() - c.x()) / R);
    const double pulse = 0.8 + 0.2 * std::sin(phase * 2 * M_PI);
    QRadialGradient g(QPointF(0, 0), R);
    QColor col = pal.glow;
    col.setAlphaF(qMin(1.0, (0.16 + 0.09 * level) * pulse + 0.45 * celebrate));
    g.setColorAt(0.0, col);
    col.setAlphaF(col.alphaF() * 0.35);
    g.setColorAt(0.55, col);
    g.setColorAt(1.0, Qt::transparent);
    p->save();
    p->translate(c);
    p->scale(sx, 1.0);
    p->setPen(Qt::NoPen);
    p->setBrush(g);
    p->drawEllipse(QPointF(0, 0), R, R);
    p->restore();

    const double floorY = body.bottom();
    if (level >= 3) {   // energy flames licking up from the floor
        for (int i = 0; i < 18; ++i) {
            const double t = i / 17.0;
            const double x = body.left() + body.width() * (-0.15 + 1.3 * t);
            const double h = body.height() * (0.18 + 0.16 * std::sin((phase * 2 + t * 3.1) * 2 * M_PI) + 0.12 * hash01(i * 7));
            const double w = body.width() * 0.06;
            QPainterPath f;
            f.moveTo(x - w, floorY);
            f.cubicTo(x - w, floorY - h * 0.5, x + w * 0.4 * std::sin(phase * 9 + i), floorY - h * 0.8, x, floorY - h);
            f.cubicTo(x + w * 0.2, floorY - h * 0.6, x + w, floorY - h * 0.4, x + w, floorY);
            QLinearGradient fg(QPointF(0, floorY), QPointF(0, floorY - h));
            QColor a = pal.glow;
            a.setAlphaF(0.50);
            fg.setColorAt(0, a);
            a.setAlphaF(0.0);
            fg.setColorAt(1, a);
            p->setBrush(fg);
            p->drawPath(f);
        }
    }
    if (level >= 2) {   // rising embers
        const int n = 12 + level * 8;
        for (int i = 0; i < n; ++i) {
            const double life = std::fmod(phase * (0.7 + hash01(i) * 0.9) + hash01(i * 3), 1.0);
            const double x = body.left() + body.width() * (-0.2 + 1.4 * hash01(i * 11)) + 6 * std::sin((life + i) * 6);
            const double y = floorY - life * body.height() * 1.05;
            QColor sc = (i % 3 == 0) ? pal.accent : pal.glow;
            sc.setAlphaF((1.0 - life) * 0.9);
            p->setBrush(sc);
            const double r = 1.2 + 2.2 * hash01(i * 5);
            p->drawEllipse(QPointF(x, y), r, r);
        }
    }
    if (level >= 4) {   // orbiting black-crystal shards (front half drawn by the caller after the body)
        for (int i = 0; i < 7; ++i) {
            const double a = (phase * 0.5 + i / 7.0) * 2 * M_PI;
            if (std::sin(a) > 0) continue;
            const QPointF sc(c.x() + std::cos(a) * body.width() * 0.75, c.y() - body.height() * 0.05 + std::sin(a) * body.height() * 0.08);
            const double s = body.height() * 0.03;
            QPainterPath shard;
            shard.moveTo(sc + QPointF(0, -s * 1.6)); shard.lineTo(sc + QPointF(s * 0.6, 0));
            shard.lineTo(sc + QPointF(0, s * 1.6)); shard.lineTo(sc + QPointF(-s * 0.6, 0)); shard.closeSubpath();
            p->setPen(QPen(pal.glow, 1));
            p->setBrush(pal.base.lighter(170));
            p->drawPath(shard);
        }
    }
}

void paintFrontShards(QPainter *p, const QRectF &body, const LeaguePalette &pal, double phase)
{
    const QPointF c = body.center();
    for (int i = 0; i < 7; ++i) {
        const double a = (phase * 0.5 + i / 7.0) * 2 * M_PI;
        if (std::sin(a) <= 0) continue;
        const QPointF sc(c.x() + std::cos(a) * body.width() * 0.75, c.y() - body.height() * 0.05 + std::sin(a) * body.height() * 0.08);
        const double s = body.height() * 0.034;
        QPainterPath shard;
        shard.moveTo(sc + QPointF(0, -s * 1.6)); shard.lineTo(sc + QPointF(s * 0.6, 0));
        shard.lineTo(sc + QPointF(0, s * 1.6)); shard.lineTo(sc + QPointF(-s * 0.6, 0)); shard.closeSubpath();
        QLinearGradient g(sc - QPointF(s, s), sc + QPointF(s, s));
        g.setColorAt(0, pal.glow.lighter(150));
        g.setColorAt(1, QColor(0x05030A));
        p->setPen(QPen(pal.glow, 1.2));
        p->setBrush(g);
        p->drawPath(shard);
    }
}

} // namespace

// ---------------------------------------------------------------- rank-derived look

int muscleDefForLeague(int i)
{
    switch (Leagues::at(i).family) {
    case F::Wood: return 0;
    case F::Bronze: return 1;
    case F::Silver: return 2;
    case F::Gold: return 3;
    case F::Platinum: return 4;
    default: return 5;
    }
}

int auraForLeague(int i)
{
    const F f = Leagues::at(i).family;
    if (int(f) < int(F::Diamond)) return 0;
    if (f == F::Diamond) return 1;
    if (int(f) <= int(F::Mythic)) return 2;
    if (f == F::Obsidian) return 3;
    return 4;
}

int maxPoseForLeague(int i)
{
    int best = 0;
    for (int k = 0; k < poseCount(); ++k)
        if (i >= kPoses[k].unlock) best = k;
    return best;
}

AvatarLook evolveLook(AvatarLook base, int leagueIndex)
{
    base.muscleDefLevel = muscleDefForLeague(leagueIndex);
    base.auraLevel = auraForLeague(leagueIndex);
    base.poseId = qBound(0, base.poseId, maxPoseForLeague(leagueIndex));
    if (outfitUnlockLeague(base.outfitId) > leagueIndex) base.outfitId = 0;
    return clampPortrait(base, leagueIndex);
}

double bodyFat(const AvatarLook &l)
{
    const double h = l.heightCm / 100.0;
    const double bmi = l.weightKg / (h * h);
    return qBound(-0.4, (bmi - 23.0) / 7.5, 1.4);
}

int outfitCount() { return int(sizeof kOutfits / sizeof kOutfits[0]); }
QString outfitName(int id) { return QCoreApplication::translate("Avatar", kOutfits[qBound(0, id, outfitCount() - 1)].name); }
int outfitUnlockLeague(int id) { return kOutfits[qBound(0, id, outfitCount() - 1)].unlockLeague; }
int poseCount() { return int(sizeof kPoses / sizeof kPoses[0]); }
QString poseName(int id) { return QCoreApplication::translate("Avatar", kPoses[qBound(0, id, poseCount() - 1)].name); }
int poseUnlockLeague(int id) { return kPoses[qBound(0, id, poseCount() - 1)].unlock; }
int skinToneCount() { return 10; }
QColor skinColor(int t) { return QColor(kSkin[qBound(0, t, 9)]); }
int eyeColorCount() { return 8; }
QColor eyeColor(int i) { return QColor(kEyes[qBound(0, i, 7)]); }
QString eyeColorName(int i) { return QCoreApplication::translate("Avatar", kEyeNames[qBound(0, i, 7)]); }
int hairColorCount() { return 10; }
QColor hairColor(int i) { return QColor(kHair[qBound(0, i, 9)]); }
int hairStyleCount() { return 8; }
QString hairStyleName(int i) { return QCoreApplication::translate("Avatar", kHairNames[qBound(0, i, 7)]); }
int beardCount() { return 6; }
QString beardName(int i) { return QCoreApplication::translate("Avatar", kBeardNames[qBound(0, i, 5)]); }
int glassesCount() { return 5; }
QString glassesName(int i) { return QCoreApplication::translate("Avatar", kGlassesNames[qBound(0, i, 4)]); }
QColor outfitBaseColor(int i) { return QColor(kOutfitBase[qBound(0, i, 5)]); }

// ---------------------------------------------------------------- painting

void paintAvatar(QPainter *p, const QRectF &r, const AvatarSpec &s)
{
    // The avatar is now a portrait (portrait.h): head and shoulders in a league frame.
    // Tall boxes keep the portrait square near the top; a celebration pops it a little.
    PortraitSpec ps;
    ps.look = s.look;
    ps.leagueIndex = s.leagueIndex;
    ps.time = s.time;
    ps.mood = s.celebrate > 0.3 ? PortraitMood::FiredUp : PortraitMood(qBound(0, s.mood, 3));
    ps.background = true;
    const double side = qMin(r.width(), r.height());
    const double grow = 1.0 + 0.06 * std::sin(qBound(0.0, s.celebrate, 1.0) * M_PI);
    const QPointF c(r.center().x(), r.top() + side / 2 + (r.height() - side) * 0.25);
    const double d = side * grow;
    paintPortrait(p, QRectF(c.x() - d / 2, c.y() - d / 2, d, d), ps);
}

QPixmap avatarPixmap(const AvatarSpec &s, const QSize &size, qreal dpr)
{
    QPixmap pm(size * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    paintAvatar(&p, QRectF(QPointF(0, 0), QSizeF(size)), s);
    return pm;
}

} // namespace mom::art
