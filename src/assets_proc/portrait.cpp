// src/assets_proc/portrait.cpp — see portrait.h
#include "portrait.h"

#include "avatar.h"
#include "emblem.h"
#include "leagues.h"

#include <QCoreApplication>
#include <QPainterPath>
#include <QtMath>

#include <cmath>

namespace mom::art {

namespace {

const QColor kInk(0x15161A);
constexpr double kLine = 13.0;

// ------------------------------------------------------------------ catalogues
struct Item { const char *name; int family; };   // family = league family that unlocks it

const Item kSpecies[] = {
    {QT_TRANSLATE_NOOP("Portrait", "Human"), 0}, {QT_TRANSLATE_NOOP("Portrait", "Wolf"), 0},
    {QT_TRANSLATE_NOOP("Portrait", "Bear"), 0}, {QT_TRANSLATE_NOOP("Portrait", "Fox"), 0},
    {QT_TRANSLATE_NOOP("Portrait", "Panda"), 0}, {QT_TRANSLATE_NOOP("Portrait", "Lion"), 1},
    {QT_TRANSLATE_NOOP("Portrait", "Gorilla"), 1}, {QT_TRANSLATE_NOOP("Portrait", "Bull"), 2},
    {QT_TRANSLATE_NOOP("Portrait", "Eagle"), 2}, {QT_TRANSLATE_NOOP("Portrait", "Orc"), 3},
    {QT_TRANSLATE_NOOP("Portrait", "Skeleton"), 3}, {QT_TRANSLATE_NOOP("Portrait", "Cyborg"), 4},
    {QT_TRANSLATE_NOOP("Portrait", "Yeti"), 4}, {QT_TRANSLATE_NOOP("Portrait", "Dragon"), 5},
    {QT_TRANSLATE_NOOP("Portrait", "Demon"), 6}, {QT_TRANSLATE_NOOP("Portrait", "Alien"), 7}};
const Item kHeadwear[] = {
    {QT_TRANSLATE_NOOP("Portrait", "None"), 0}, {QT_TRANSLATE_NOOP("Portrait", "Headband"), 0},
    {QT_TRANSLATE_NOOP("Portrait", "Momentum cap"), 0}, {QT_TRANSLATE_NOOP("Portrait", "Beanie"), 0},
    {QT_TRANSLATE_NOOP("Portrait", "Backwards cap"), 1}, {QT_TRANSLATE_NOOP("Portrait", "Bandana"), 1},
    {QT_TRANSLATE_NOOP("Portrait", "Viking helmet"), 3}, {QT_TRANSLATE_NOOP("Portrait", "Laurel wreath"), 4},
    {QT_TRANSLATE_NOOP("Portrait", "Spartan helmet"), 5}, {QT_TRANSLATE_NOOP("Portrait", "Crown"), 6},
    {QT_TRANSLATE_NOOP("Portrait", "Flame crown"), 9}};
const Item kEyewear[] = {
    {QT_TRANSLATE_NOOP("Portrait", "None"), 0}, {QT_TRANSLATE_NOOP("Portrait", "Round"), 0},
    {QT_TRANSLATE_NOOP("Portrait", "Rectangular"), 0}, {QT_TRANSLATE_NOOP("Portrait", "Sport shades"), 0},
    {QT_TRANSLATE_NOOP("Portrait", "Aviators"), 1}, {QT_TRANSLATE_NOOP("Portrait", "Eye patch"), 1},
    {QT_TRANSLATE_NOOP("Portrait", "Visor"), 2}, {QT_TRANSLATE_NOOP("Portrait", "Cyber visor"), 5}};
const Item kPaint[] = {
    {QT_TRANSLATE_NOOP("Portrait", "None"), 0}, {QT_TRANSLATE_NOOP("Portrait", "War stripes"), 0},
    {QT_TRANSLATE_NOOP("Portrait", "Battle scar"), 1}, {QT_TRANSLATE_NOOP("Portrait", "Lightning bolt"), 2},
    {QT_TRANSLATE_NOOP("Portrait", "Tribal"), 3}, {QT_TRANSLATE_NOOP("Portrait", "Glowing runes"), 8}};
const Item kNeck[] = {
    {QT_TRANSLATE_NOOP("Portrait", "None"), 0}, {QT_TRANSLATE_NOOP("Portrait", "Gym towel"), 0},
    {QT_TRANSLATE_NOOP("Portrait", "Dog tags"), 1}, {QT_TRANSLATE_NOOP("Portrait", "Scarf"), 1},
    {QT_TRANSLATE_NOOP("Portrait", "Gold chain"), 3}, {QT_TRANSLATE_NOOP("Portrait", "Champion medal"), 5},
    {QT_TRANSLATE_NOOP("Portrait", "Spiked collar"), 6}};
const Item kBackground[] = {
    {QT_TRANSLATE_NOOP("Portrait", "League colours"), 0}, {QT_TRANSLATE_NOOP("Portrait", "Gym"), 0},
    {QT_TRANSLATE_NOOP("Portrait", "Sunset"), 1}, {QT_TRANSLATE_NOOP("Portrait", "Neon grid"), 2},
    {QT_TRANSLATE_NOOP("Portrait", "Inferno"), 4}, {QT_TRANSLATE_NOOP("Portrait", "Galaxy"), 6}};

template <class T, size_t N> constexpr int count(const T (&)[N]) { return int(N); }

const Item *table(PortraitSlot s, int *n)
{
    switch (s) {
    case PortraitSlot::Species: *n = count(kSpecies); return kSpecies;
    case PortraitSlot::Headwear: *n = count(kHeadwear); return kHeadwear;
    case PortraitSlot::Eyewear: *n = count(kEyewear); return kEyewear;
    case PortraitSlot::FacePaint: *n = count(kPaint); return kPaint;
    case PortraitSlot::Neckwear: *n = count(kNeck); return kNeck;
    case PortraitSlot::Background: *n = count(kBackground); return kBackground;
    default: *n = 0; return nullptr;
    }
}

enum Sp { Human, Wolf, Bear, Fox, Panda, Lion, Gorilla, Bull, Eagle, Orc, Skeleton, Cyborg, Yeti, Dragon, Demon, Alien };

QColor furFor(int sp, int tone)
{
    auto pick = [tone](std::initializer_list<QRgb> l) {
        const int n = int(l.size());
        return QColor(*(l.begin() + (qAbs(tone) % n)));
    };
    switch (sp) {
    case Wolf: return pick({0x9CA3AF, 0xE5E7EB, 0x4B5563, 0x8B6B4A});
    case Bear: return pick({0x7A4E2D, 0x4B3621, 0xE9DFC8, 0x2F2B28});
    case Fox: return pick({0xE2711D, 0xC2541A, 0xE5E7EB, 0x6B4E37});
    case Panda: return QColor(0xF8FAFC);
    case Lion: return pick({0xD9A441, 0xC88B3A, 0xE8C77A});
    case Gorilla: return pick({0x2F2F33, 0x44444B, 0x5B5B63});
    case Bull: return pick({0x5A3A22, 0x232326, 0xE7E2D6, 0x8A5A3A});
    case Eagle: return QColor(0xF8FAFC);
    case Orc: return pick({0x5E8C3A, 0x3F6B2E, 0x7A9A4A, 0x5A7D6B});
    case Skeleton: return QColor(0xEDE6D3);
    case Yeti: return QColor(0xEEF2F7);
    case Dragon: return pick({0x2F9E5B, 0xB91C1C, 0x2563EB, 0x374151});
    case Demon: return pick({0xC0262D, 0x7F1D1D, 0x5B21B6});
    case Alien: return pick({0x7BC67E, 0xA3AAB5, 0xA78BFA});
    default: return skinColor(tone);   // human, cyborg
    }
}

QPainterPath ell(double cx, double cy, double rx, double ry)
{
    QPainterPath p;
    p.addEllipse(QPointF(cx, cy), rx, ry);
    return p;
}

QPainterPath poly(std::initializer_list<QPointF> pts)
{
    QPainterPath p;
    bool first = true;
    for (const QPointF &q : pts) {
        if (first) p.moveTo(q); else p.lineTo(q);
        first = false;
    }
    p.closeSubpath();
    return p;
}

// flat cel shading: base, a shade crescent away from the light, a small highlight, a bold outline
void shape(QPainter *p, const QPainterPath &path, const QColor &base, double shade = 1.0, bool outline = true)
{
    p->setPen(Qt::NoPen);
    p->setBrush(base);
    p->drawPath(path);
    if (shade > 0) {
        QColor d = base.darker(135);
        p->setBrush(d);
        p->drawPath(path.subtracted(path.translated(-38 * shade, -30 * shade)));
        QColor l = base.lighter(118);
        l.setAlphaF(0.75);
        p->setBrush(l);
        p->drawPath(path.subtracted(path.translated(16 * shade, 14 * shade)));
    }
    if (outline) {
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(kInk, kLine, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->drawPath(path);
    }
}

void flat(QPainter *p, const QPainterPath &path, const QColor &c, bool outline = false)
{
    p->setPen(outline ? QPen(kInk, kLine * 0.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin) : QPen(Qt::NoPen));
    p->setBrush(c);
    p->drawPath(path);
}

void stroke(QPainter *p, const QPainterPath &path, const QColor &c, double w)
{
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(c, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p->drawPath(path);
}

// ------------------------------------------------------------------ face geometry
struct Geo {
    double eyeY = 430, eyeDx = 78, eyeR = 30, browY = 380, mouthY = 548, topY = 220, halfW = 190, chinY = 650;
    int eyeKind = 0;            // 0 human, 1 animal, 2 glowing, 3 alien, 4 bird
    bool muzzle = false;        // mouth sits under a snout
    QColor iris, glow;
};

struct Ctx {
    QPainter *p;
    const PortraitSpec &s;
    QColor fur;
    double t;
};

void eyes(const Ctx &c, const Geo &g)
{
    QPainter *p = c.p;
    const bool blink = std::fmod(c.t, 4.3) < 0.13 && c.s.mood != PortraitMood::FiredUp;
    const bool tired = c.s.mood == PortraitMood::Tired;
    for (int side : {-1, 1}) {
        const double x = 500 + side * g.eyeDx, y = g.eyeY;
        if (blink) {
            stroke(p, [&] { QPainterPath q; q.moveTo(x - g.eyeR, y); q.quadTo(x, y + g.eyeR * 0.5, x + g.eyeR, y); return q; }(), kInk, 11);
            continue;
        }
        switch (g.eyeKind) {
        case 2: {   // glowing (skeleton sockets, demon, cyborg LED)
            QRadialGradient gl(QPointF(x, y), g.eyeR * 2.2);
            QColor a = g.glow;
            a.setAlphaF(0.55);
            gl.setColorAt(0, a);
            a.setAlphaF(0);
            gl.setColorAt(1, a);
            p->setPen(Qt::NoPen);
            p->setBrush(gl);
            p->drawEllipse(QPointF(x, y), g.eyeR * 2.2, g.eyeR * 2.2);
            flat(p, ell(x, y, g.eyeR * 0.62, g.eyeR * 0.62), g.glow);
            flat(p, ell(x - 4, y - 5, g.eyeR * 0.24, g.eyeR * 0.24), QColor(0xFFF7D6));
            break;
        }
        case 3: {   // alien: big glossy almonds
            QPainterPath a;
            a.moveTo(x - side * g.eyeR * 1.3, y - g.eyeR * 0.6);
            a.quadTo(x + side * g.eyeR * 0.9, y - g.eyeR * 1.1, x + side * g.eyeR * 1.1, y + g.eyeR * 0.3);
            a.quadTo(x + side * g.eyeR * 0.2, y + g.eyeR * 1.2, x - side * g.eyeR * 1.3, y - g.eyeR * 0.6);
            flat(p, a, QColor(0x0B0B10), true);
            flat(p, ell(x - side * g.eyeR * 0.2, y - g.eyeR * 0.35, g.eyeR * 0.28, g.eyeR * 0.18), QColor(255, 255, 255, 200));
            break;
        }
        default: {
            const double w = g.eyeR * (g.eyeKind == 0 ? 1.15 : 1.0), h = g.eyeR * (tired ? 0.45 : 0.82);
            QPainterPath a;   // determined almond: flatter top edge
            a.moveTo(x - w, y + 2);
            a.quadTo(x, y - h * 1.25, x + w, y - 2 * side);
            a.quadTo(x, y + h * 1.1, x - w, y + 2);
            flat(p, a, g.eyeKind == 0 ? QColor(0xFAFAF7) : QColor(0xF6E7B2));
            p->save();
            p->setClipPath(a);
            const double ir = g.eyeKind == 0 ? g.eyeR * 0.62 : g.eyeR * 0.78;
            flat(p, ell(x + side * 3, y, ir, ir), g.iris);
            if (g.eyeKind == 4) flat(p, ell(x + side * 3, y, ir * 0.42, ir * 0.42), kInk);
            else if (g.eyeKind == 1) flat(p, ell(x + side * 3, y, ir * 0.22, ir * 0.7), kInk);   // slit
            else flat(p, ell(x + side * 3, y, ir * 0.48, ir * 0.48), kInk);
            flat(p, ell(x - 6, y - 8, ir * 0.24, ir * 0.24), QColor(255, 255, 255, 230));
            p->restore();
            stroke(p, a, kInk, 10);
            if (c.s.mood == PortraitMood::FiredUp) {   // fire in the eyes
                QColor f(0xFF6A1F);
                f.setAlphaF(0.55 + 0.25 * std::sin(c.t * 9 + side));
                flat(p, ell(x + side * 3, y, ir * 0.55, ir * 0.55), f);
            }
        }
        }
        // brows: angled in for determination, lifted when tired
        if (g.eyeKind != 3) {
            const double inY = tired ? g.browY - 4 : g.browY + 16, outY = tired ? g.browY + 10 : g.browY - 6;
            QPainterPath b;
            b.moveTo(500 + side * (g.eyeDx - g.eyeR * 1.3), outY);
            b.lineTo(500 + side * (g.eyeDx + g.eyeR * 1.1 - 2 * g.eyeR * 1.2) + side * g.eyeR * 0.2, inY);
            stroke(p, b, g.eyeKind == 2 ? QColor(0x2A0A0A) : kInk, 22);
        }
    }
}

void mouth(const Ctx &c, const Geo &g, bool teethOnly = false)
{
    QPainter *p = c.p;
    const double y = g.mouthY, w = g.muzzle ? 46 : 62;
    switch (c.s.mood) {
    case PortraitMood::FiredUp: {   // open grin
        QPainterPath m;
        m.moveTo(500 - w, y - 6);
        m.quadTo(500, y - 2, 500 + w, y - 6);
        m.quadTo(500, y + 58, 500 - w, y - 6);
        flat(p, m, QColor(0x3B0D12), true);
        p->save();
        p->setClipPath(m);
        flat(p, QPainterPath([&] { QPainterPath r; r.addRect(500 - w, y - 10, 2 * w, 22); return r; }()), QColor(0xFAFAF7));
        p->restore();
        stroke(p, m, kInk, 10);
        break;
    }
    case PortraitMood::Sweaty: {    // proud smile
        QPainterPath m;
        m.moveTo(500 - w, y);
        m.quadTo(500, y + 34, 500 + w, y - 6);
        stroke(p, m, kInk, 12);
        break;
    }
    case PortraitMood::Tired: {
        QPainterPath m;
        m.moveTo(500 - w * 0.7, y + 6);
        m.quadTo(500, y - 4, 500 + w * 0.7, y + 8);
        stroke(p, m, kInk, 11);
        break;
    }
    default: {                       // determined smirk
        QPainterPath m;
        m.moveTo(500 - w * 0.8, y + 4);
        m.quadTo(500, y + 10, 500 + w * 0.8, y - 8);
        stroke(p, m, kInk, 12);
    }
    }
    Q_UNUSED(teethOnly);
}

void ear(QPainter *p, double x, double y, double rx, double ry, const QColor &c, const QColor &inner)
{
    shape(p, ell(x, y, rx, ry), c, 0.5);
    flat(p, ell(x, y, rx * 0.55, ry * 0.55), inner);
}

// a pointed ear / horn as a curved triangle
QPainterPath spike(QPointF base1, QPointF tip, QPointF base2, double bulge)
{
    QPainterPath s;
    s.moveTo(base1);
    const QPointF m1 = (base1 + tip) / 2, m2 = (base2 + tip) / 2;
    s.quadTo(m1 + QPointF(-bulge, -bulge * 0.3), tip);
    s.quadTo(m2 + QPointF(bulge, -bulge * 0.3), base2);
    s.closeSubpath();
    return s;
}

// muzzle + nose for snouted animals
void snout(QPainter *p, const QColor &c, double y, double w, double h, const QColor &nose)
{
    shape(p, ell(500, y, w, h), c, 0.5);
    QPainterPath n;
    n.moveTo(500 - w * 0.36, y - h * 0.55);
    n.quadTo(500, y - h * 0.75, 500 + w * 0.36, y - h * 0.55);
    n.quadTo(500 + w * 0.2, y - h * 0.05, 500, y - h * 0.02);
    n.quadTo(500 - w * 0.2, y - h * 0.05, 500 - w * 0.36, y - h * 0.55);
    flat(p, n, nose, true);
    stroke(p, [&] { QPainterPath q; q.moveTo(500, y - h * 0.02); q.lineTo(500, y + h * 0.35); return q; }(), kInk, 9);
}

// ------------------------------------------------------------------ species heads
Geo drawHead(const Ctx &c)
{
    QPainter *p = c.p;
    const int sp = c.s.look.species;
    const QColor f = c.fur;
    Geo g;
    g.iris = eyeColor(c.s.look.eyeColor);
    switch (sp) {
    case Human: case Orc: case Cyborg: {
        // ears behind the head
        if (sp == Orc) {
            for (int side : {-1, 1})
                shape(p, spike({500 + side * 175., 400.}, {500 + side * 300., 330.}, {500 + side * 180., 470.}, 18), f, 0.5);
        } else {
            for (int side : {-1, 1}) ear(p, 500 + side * 188, 440, 34, 52, f, f.darker(120));
        }
        QPainterPath head;   // strong jaw
        head.moveTo(310, 400);
        head.cubicTo(300, 230, 420, 190, 500, 190);
        head.cubicTo(580, 190, 700, 230, 690, 400);
        head.cubicTo(688, 520, 640, 620, 560, 648);
        head.quadTo(500, 668, 440, 648);
        head.cubicTo(360, 620, 312, 520, 310, 400);
        shape(p, head, f);
        if (sp == Cyborg) {   // metal half
            p->save();
            p->setClipPath(head);
            QPainterPath plate;
            plate.addRect(500, 150, 260, 560);
            shape(p, plate.intersected(head), QColor(0xA8B0BC), 0.6, false);
            stroke(p, [&] { QPainterPath q; q.moveTo(500, 190); q.lineTo(500, 668); return q; }(), kInk, 8);
            for (int i = 0; i < 4; ++i) flat(p, ell(560 + i * 30 % 90, 300 + i * 90, 7, 7), QColor(0x4B5563));
            p->restore();
            stroke(p, head, kInk, kLine);
        }
        if (sp == Orc) {      // tusks
            for (int side : {-1, 1})
                shape(p, spike({500 + side * 52., 590.}, {500 + side * 64., 520.}, {500 + side * 78., 590.}, 4), QColor(0xF4EBD0), 0.2);
        }
        // nose
        stroke(p, [&] { QPainterPath q; q.moveTo(492, 440); q.quadTo(476, 500, 500, 506); q.quadTo(516, 508, 526, 500); return q; }(),
               f.darker(160), 10);
        g.eyeY = 425; g.eyeDx = 80; g.eyeR = 31; g.browY = 374; g.mouthY = 568; g.topY = 196; g.halfW = 192; g.chinY = 660;
        g.eyeKind = 0;
        if (sp == Orc) g.iris = QColor(0xE11D48);
        if (sp == Cyborg) { g.glow = QColor(0xFF2A3C); }
        break;
    }
    case Wolf: case Fox: {
        const QColor light = sp == Fox ? QColor(0xF8FAFC) : f.lighter(140);
        for (int side : {-1, 1}) {
            shape(p, spike({500 + side * 90., 300.}, {500 + side * (sp == Fox ? 200. : 175.), 120.}, {500 + side * 200., 330.}, 20), f, 0.6);
            flat(p, spike({500 + side * 120., 300.}, {500 + side * (sp == Fox ? 192. : 170.), 160.}, {500 + side * 184., 320.}, 10), QColor(0x3B2A2A));
        }
        QPainterPath head;   // cheeks flare into fur tufts
        head.moveTo(500, 230);
        head.cubicTo(610, 230, 690, 300, 690, 400);
        head.lineTo(735, 470);
        head.lineTo(672, 488);
        head.lineTo(700, 545);
        head.lineTo(620, 560);
        head.quadTo(560, 640, 500, 650);
        head.quadTo(440, 640, 380, 560);
        head.lineTo(300, 545);
        head.lineTo(328, 488);
        head.lineTo(265, 470);
        head.lineTo(310, 400);
        head.cubicTo(310, 300, 390, 230, 500, 230);
        shape(p, head, f);
        p->save();
        p->setClipPath(head);
        flat(p, ell(500, 600, 150, 110), light);
        p->restore();
        stroke(p, head, kInk, kLine);
        snout(p, light, 545, 86, 72, kInk);
        g.eyeY = 418; g.eyeDx = 86; g.eyeR = 26; g.browY = 372; g.mouthY = 600; g.topY = 240; g.halfW = 180;
        g.eyeKind = 1; g.muzzle = true;
        g.iris = sp == Fox ? QColor(0xF59E0B) : QColor(0x60A5FA);
        break;
    }
    case Bear: case Panda: {
        const QColor earC = sp == Panda ? QColor(0x111214) : f;
        for (int side : {-1, 1}) ear(p, 500 + side * 170, 260, 62, 62, earC, sp == Panda ? QColor(0x2A2B30) : f.lighter(130));
        QPainterPath head = ell(500, 430, 205, 200);
        shape(p, head, f);
        if (sp == Panda) for (int side : {-1, 1}) {
            QPainterPath patch = ell(500 + side * 84, 432, 52, 66);
            QTransform tr;
            tr.translate(500 + side * 84, 432);
            tr.rotate(side * -24);
            tr.translate(-(500 + side * 84), -432);
            flat(p, tr.map(patch), QColor(0x111214));
        }
        snout(p, sp == Panda ? QColor(0xF1F5F9) : f.lighter(150), 530, 92, 74, kInk);
        g.eyeY = 425; g.eyeDx = 84; g.eyeR = 24; g.browY = 378; g.mouthY = 586; g.topY = 236; g.halfW = 200;
        g.eyeKind = sp == Panda ? 4 : 1; g.muzzle = true;
        g.iris = QColor(0x5B3A1E);
        break;
    }
    case Lion: {
        // mane: a spiky ring behind the face
        QPainterPath mane;
        const int n = 22;
        for (int i = 0; i <= n * 2; ++i) {
            const double a = i * M_PI / n, r = (i % 2 ? 300 : 245) + 10 * std::sin(i * 1.7);
            const QPointF q(500 + std::cos(a) * r, 430 + std::sin(a) * r * 1.02);
            if (i == 0) mane.moveTo(q); else mane.lineTo(q);
        }
        mane.closeSubpath();
        shape(p, mane, hairColor(c.s.look.hairColor).isValid() ? QColor(0x9A5B20) : QColor(0x9A5B20), 0.8);
        for (int side : {-1, 1}) ear(p, 500 + side * 150, 270, 46, 46, f, f.darker(130));
        shape(p, ell(500, 440, 180, 190), f);
        snout(p, f.lighter(140), 545, 90, 70, QColor(0x7A3E2B));
        g.eyeY = 420; g.eyeDx = 78; g.eyeR = 25; g.browY = 374; g.mouthY = 598; g.topY = 210; g.halfW = 230;
        g.eyeKind = 1; g.muzzle = true; g.iris = QColor(0xF59E0B);
        break;
    }
    case Gorilla: {
        for (int side : {-1, 1}) ear(p, 500 + side * 198, 430, 34, 42, f, f.darker(120));
        QPainterPath head;
        head.moveTo(500, 170);
        head.cubicTo(640, 170, 712, 300, 700, 430);
        head.cubicTo(690, 570, 610, 660, 500, 660);
        head.cubicTo(390, 660, 310, 570, 300, 430);
        head.cubicTo(288, 300, 360, 170, 500, 170);
        shape(p, head, f);
        const QColor face(0x6E6E78);
        QPainterPath mask;
        mask.moveTo(360, 380);
        mask.cubicTo(380, 340, 620, 340, 640, 380);
        mask.cubicTo(680, 470, 650, 640, 500, 640);
        mask.cubicTo(350, 640, 320, 470, 360, 380);
        shape(p, mask, face, 0.6);
        stroke(p, [&] { QPainterPath q; q.moveTo(372, 386); q.quadTo(500, 330, 628, 386); return q; }(), kInk, 26);   // brow ridge
        flat(p, ell(475, 500, 16, 12), kInk);
        flat(p, ell(525, 500, 16, 12), kInk);
        g.eyeY = 425; g.eyeDx = 70; g.eyeR = 22; g.browY = 386; g.mouthY = 575; g.topY = 180; g.halfW = 205;
        g.eyeKind = 1; g.iris = QColor(0x5B3A1E);
        break;
    }
    case Bull: {
        for (int side : {-1, 1}) {
            QPainterPath horn;
            horn.moveTo(500 + side * 150, 300);
            horn.cubicTo(500 + side * 260, 290, 500 + side * 320, 230, 500 + side * 330, 130);
            horn.cubicTo(500 + side * 290, 230, 500 + side * 240, 260, 500 + side * 160, 260);
            horn.closeSubpath();
            shape(p, horn, QColor(0xEDE6D3), 0.5);
            ear(p, 500 + side * 215, 350, 52, 26, f, f.lighter(140));
        }
        QPainterPath head;
        head.moveTo(330, 300);
        head.cubicTo(360, 220, 640, 220, 670, 300);
        head.cubicTo(700, 420, 650, 540, 620, 600);
        head.lineTo(380, 600);
        head.cubicTo(350, 540, 300, 420, 330, 300);
        shape(p, head, f);
        shape(p, ell(500, 600, 140, 82), f.lighter(150), 0.5);
        flat(p, ell(455, 590, 18, 12), kInk);
        flat(p, ell(545, 590, 18, 12), kInk);
        stroke(p, ell(500, 640, 34, 26), QColor(0xE5C062), 10);   // nose ring
        g.eyeY = 400; g.eyeDx = 100; g.eyeR = 24; g.browY = 356; g.mouthY = 650; g.topY = 230; g.halfW = 190;
        g.eyeKind = 1; g.muzzle = true; g.iris = QColor(0x7C2D12);
        break;
    }
    case Eagle: {
        QPainterPath head;   // feathered crown
        head.moveTo(500, 210);
        head.cubicTo(620, 210, 690, 300, 680, 420);
        head.lineTo(710, 470);
        head.lineTo(660, 480);
        head.lineTo(680, 540);
        head.lineTo(610, 560);
        head.quadTo(500, 650, 390, 560);
        head.lineTo(320, 540);
        head.lineTo(340, 480);
        head.lineTo(290, 470);
        head.lineTo(320, 420);
        head.cubicTo(310, 300, 380, 210, 500, 210);
        shape(p, head, f);
        QPainterPath beak;
        beak.moveTo(440, 470);
        beak.quadTo(500, 440, 560, 470);
        beak.quadTo(560, 560, 500, 610);
        beak.quadTo(470, 580, 476, 560);
        beak.quadTo(440, 520, 440, 470);
        shape(p, beak, QColor(0xF5B60A), 0.6);
        g.eyeY = 418; g.eyeDx = 92; g.eyeR = 24; g.browY = 372; g.mouthY = 9999; g.topY = 214; g.halfW = 190;
        g.eyeKind = 4; g.iris = QColor(0xFBBF24);
        break;
    }
    case Skeleton: {
        QPainterPath skull;
        skull.moveTo(500, 190);
        skull.cubicTo(640, 190, 700, 290, 690, 400);
        skull.cubicTo(684, 470, 650, 510, 630, 540);
        skull.lineTo(620, 610);
        skull.lineTo(380, 610);
        skull.lineTo(370, 540);
        skull.cubicTo(350, 510, 316, 470, 310, 400);
        skull.cubicTo(300, 290, 360, 190, 500, 190);
        shape(p, skull, f);
        for (int side : {-1, 1}) flat(p, ell(500 + side * 82, 430, 62, 56), QColor(0x111214));
        flat(p, poly({{500., 470.}, {476., 530.}, {524., 530.}}), QColor(0x111214));
        QPainterPath jaw;   // teeth
        for (int i = 0; i < 6; ++i) jaw.addRoundedRect(412 + i * 30, 560, 24, 46, 6, 6);
        flat(p, jaw, QColor(0xF8F3E3), true);
        stroke(p, [&] { QPainterPath q; q.moveTo(560, 250); q.lineTo(590, 300); q.lineTo(570, 330); return q; }(), kInk, 7);   // crack
        g.eyeY = 432; g.eyeDx = 82; g.eyeR = 22; g.browY = 376; g.mouthY = 9999; g.topY = 196; g.halfW = 192;
        g.eyeKind = 2; g.glow = QColor(0xFF9A1F);   // the brand badge's ember eyes
        break;
    }
    case Yeti: {
        QPainterPath head;
        const int n = 30;
        for (int i = 0; i <= n; ++i) {   // shaggy outline
            const double a = i * 2 * M_PI / n, r = (i % 2 ? 228 : 206);
            const QPointF q(500 + std::cos(a) * r, 430 + std::sin(a) * r * 1.05);
            if (i == 0) head.moveTo(q); else head.lineTo(q);
        }
        head.closeSubpath();
        shape(p, head, f, 0.7);
        QPainterPath face = ell(500, 470, 128, 140);
        shape(p, face, QColor(0x7FA7D9), 0.6);
        flat(p, ell(500, 500, 20, 12), kInk);
        g.eyeY = 430; g.eyeDx = 58; g.eyeR = 22; g.browY = 386; g.mouthY = 560; g.topY = 210; g.halfW = 228;
        g.eyeKind = 1; g.iris = QColor(0x0EA5E9);
        break;
    }
    case Dragon: {
        for (int side : {-1, 1}) {
            shape(p, spike({500 + side * 120., 280.}, {500 + side * 260., 110.}, {500 + side * 190., 330.}, 22), QColor(0xE7E0CC), 0.5);
            shape(p, spike({500 + side * 190., 380.}, {500 + side * 320., 360.}, {500 + side * 200., 450.}, 10), f.darker(120), 0.5);
        }
        QPainterPath head;
        head.moveTo(500, 220);
        head.cubicTo(630, 220, 690, 320, 680, 420);
        head.cubicTo(670, 520, 610, 560, 590, 640);
        head.lineTo(410, 640);
        head.cubicTo(390, 560, 330, 520, 320, 420);
        head.cubicTo(310, 320, 370, 220, 500, 220);
        shape(p, head, f);
        p->save();
        p->setClipPath(head);
        for (int r = 0; r < 4; ++r)
            for (int i = 0; i < 6; ++i) stroke(p, ell(380 + i * 48 + (r % 2) * 24, 260 + r * 36, 18, 10), f.darker(125), 5);
        p->restore();
        shape(p, ell(500, 590, 104, 66), f.lighter(125), 0.5);
        for (int side : {-1, 1}) flat(p, ell(500 + side * 34, 572, 9, 14), kInk);
        g.eyeY = 430; g.eyeDx = 92; g.eyeR = 26; g.browY = 384; g.mouthY = 628; g.topY = 226; g.halfW = 190;
        g.eyeKind = 1; g.muzzle = true; g.iris = QColor(0xFACC15);
        break;
    }
    case Demon: {
        for (int side : {-1, 1}) {
            QPainterPath horn;
            horn.moveTo(500 + side * 110, 260);
            horn.cubicTo(500 + side * 150, 160, 500 + side * 250, 120, 500 + side * 280, 60);
            horn.cubicTo(500 + side * 270, 170, 500 + side * 230, 240, 500 + side * 170, 300);
            horn.closeSubpath();
            shape(p, horn, QColor(0x2A2A30), 0.5);
            shape(p, spike({500 + side * 180., 410.}, {500 + side * 290., 340.}, {500 + side * 190., 480.}, 12), f, 0.5);
        }
        QPainterPath head;
        head.moveTo(310, 400);
        head.cubicTo(300, 240, 420, 200, 500, 200);
        head.cubicTo(580, 200, 700, 240, 690, 400);
        head.cubicTo(688, 520, 610, 600, 500, 690);
        head.cubicTo(390, 600, 312, 520, 310, 400);
        shape(p, head, f);
        g.eyeY = 425; g.eyeDx = 80; g.eyeR = 26; g.browY = 378; g.mouthY = 570; g.topY = 206; g.halfW = 192;
        g.eyeKind = 2; g.glow = QColor(0xFDE047);
        break;
    }
    case Alien: {
        QPainterPath head;
        head.moveTo(500, 140);
        head.cubicTo(700, 140, 740, 330, 690, 430);
        head.cubicTo(640, 540, 560, 650, 500, 650);
        head.cubicTo(440, 650, 360, 540, 310, 430);
        head.cubicTo(260, 330, 300, 140, 500, 140);
        shape(p, head, f);
        g.eyeY = 440; g.eyeDx = 96; g.eyeR = 50; g.browY = 380; g.mouthY = 585; g.topY = 146; g.halfW = 210;
        g.eyeKind = 3;
        break;
    }
    default: break;
    }
    eyes(c, g);
    if (g.mouthY < 900) mouth(c, g);
    return g;
}

// ------------------------------------------------------------------ hair, beard (humanoid heads)
void drawHair(const Ctx &c, const Geo &g, bool back)
{
    QPainter *p = c.p;
    const int st = c.s.look.hairStyle;
    const QColor h = hairColor(c.s.look.hairColor);
    if (st == 0) return;
    if (back) {
        if (st == 6) {   // long hair falls behind the shoulders
            QPainterPath l;
            l.moveTo(300, 330);
            l.cubicTo(270, 520, 300, 700, 340, 760);
            l.lineTo(660, 760);
            l.cubicTo(700, 700, 730, 520, 700, 330);
            l.closeSubpath();
            shape(p, l, h, 0.6);
        }
        return;
    }
    QPainterPath cap;   // the hairline cap shared by most styles
    cap.moveTo(308, 400);
    cap.cubicTo(296, 220, 420, 178, 500, 178);
    cap.cubicTo(580, 178, 704, 220, 692, 400);
    cap.cubicTo(680, 330, 640, 300, 600, 296);
    cap.quadTo(500, 320, 400, 296);
    cap.cubicTo(360, 300, 320, 330, 308, 400);
    switch (st) {
    case 1: {   // buzz: a thin shaded cap
        QColor b = h;
        b.setAlphaF(0.75);
        flat(p, cap, b);
        break;
    }
    case 2: shape(p, cap, h, 0.6); break;                      // crew
    case 3: {                                                  // quiff
        shape(p, cap, h, 0.6);
        QPainterPath q;
        q.moveTo(380, 250);
        q.cubicTo(400, 130, 620, 110, 650, 200);
        q.cubicTo(600, 180, 540, 200, 520, 260);
        q.closeSubpath();
        shape(p, q, h, 0.6);
        break;
    }
    case 4: {                                                  // side part
        shape(p, cap, h, 0.6);
        stroke(p, [&] { QPainterPath q; q.moveTo(430, 190); q.quadTo(410, 240, 420, 300); return q; }(), h.darker(160), 9);
        break;
    }
    case 5: {                                                  // curls
        QPainterPath cu;
        for (int i = 0; i < 11; ++i) {
            const double a = M_PI + i * M_PI / 10;
            cu.addEllipse(QPointF(500 + std::cos(a) * 180, 330 + std::sin(a) * 150), 60, 56);
        }
        shape(p, cu.simplified(), h, 0.6);
        break;
    }
    case 6: shape(p, cap, h, 0.6); break;                      // long (front part)
    case 7: {                                                  // top knot
        shape(p, cap, h, 0.6);
        shape(p, ell(500, 160, 58, 50), h, 0.6);
        break;
    }
    default: break;
    }
    Q_UNUSED(g);
}

void drawBeard(const Ctx &c, const Geo &g)
{
    QPainter *p = c.p;
    const int b = c.s.look.beard;
    if (b == 0) return;
    const QColor h = hairColor(c.s.look.hairColor);
    QPainterPath full;
    full.moveTo(312, 470);
    full.cubicTo(330, 600, 400, 700, 500, 712);
    full.cubicTo(600, 700, 670, 600, 688, 470);
    full.cubicTo(640, 560, 600, 590, 560, 590);
    full.quadTo(500, 610, 440, 590);
    full.cubicTo(400, 590, 360, 560, 312, 470);
    switch (b) {
    case 1: { QColor s = h; s.setAlphaF(0.35); flat(p, full, s); break; }
    case 2: shape(p, full, h, 0.5); break;
    case 3: {
        QPainterPath longer = full;
        longer.addEllipse(QPointF(500, 690), 110, 70);
        shape(p, longer.simplified(), h, 0.5);
        break;
    }
    case 4: shape(p, ell(500, 640, 52, 50), h, 0.5); break;
    case 5: {
        QPainterPath m;
        m.moveTo(430, g.mouthY - 22);
        m.quadTo(500, g.mouthY - 52, 570, g.mouthY - 22);
        m.quadTo(500, g.mouthY - 30, 430, g.mouthY - 22);
        shape(p, m, h, 0.4);
        break;
    }
    default: break;
    }
    if (b != 5) mouth(c, g);   // keep the expression readable over the beard
}

// ------------------------------------------------------------------ items
void drawPaint(const Ctx &c, const Geo &g)
{
    QPainter *p = c.p;
    switch (c.s.look.facePaint) {
    case 1:   // war stripes
        for (int side : {-1, 1})
            for (int i = 0; i < 2; ++i)
                stroke(p, [&] { QPainterPath q; q.moveTo(500 + side * (g.eyeDx - 30), g.eyeY + 48 + i * 26); q.lineTo(500 + side * (g.eyeDx + 34), g.eyeY + 40 + i * 26); return q; }(),
                       QColor(0xE3283A), 14);
        break;
    case 2:   // scar across the left eye
        stroke(p, [&] { QPainterPath q; q.moveTo(500 - g.eyeDx - 30, g.eyeY - 70); q.lineTo(500 - g.eyeDx + 34, g.eyeY + 70); return q; }(), QColor(0x9F1239), 11);
        for (int i = 0; i < 3; ++i)
            stroke(p, [&] { QPainterPath q; const double y = g.eyeY - 40 + i * 40, x = 500 - g.eyeDx - 16 + i * 17; q.moveTo(x - 14, y + 6); q.lineTo(x + 14, y - 6); return q; }(), QColor(0x9F1239), 7);
        break;
    case 3: { // lightning bolt on the right cheek
        flat(p, poly({{500. + g.eyeDx + 4, g.eyeY + 34}, {500. + g.eyeDx - 26, g.eyeY + 96}, {500. + g.eyeDx + 2, g.eyeY + 92},
                       {500. + g.eyeDx - 18, g.eyeY + 150}, {500. + g.eyeDx + 34, g.eyeY + 78}, {500. + g.eyeDx + 6, g.eyeY + 82}}),
             QColor(0xFACC15), true);
        break;
    }
    case 4:   // tribal curls on the forehead
        stroke(p, [&] { QPainterPath q; q.moveTo(420, g.browY - 40); q.cubicTo(440, g.browY - 90, 560, g.browY - 90, 580, g.browY - 40);
                         q.moveTo(470, g.browY - 30); q.quadTo(500, g.browY - 64, 530, g.browY - 30); return q; }(), QColor(0x1E1B4B), 10);
        break;
    case 5: { // glowing runes
        QColor r(0x22D3EE);
        r.setAlphaF(0.7 + 0.3 * std::sin(c.t * 3));
        for (int side : {-1, 1})
            stroke(p, [&] { QPainterPath q; const double x = 500 + side * (g.eyeDx + 6), y = g.eyeY + 70;
                             q.moveTo(x - 16, y); q.lineTo(x, y + 24); q.lineTo(x + 16, y); q.moveTo(x, y + 24); q.lineTo(x, y + 52); return q; }(), r, 8);
        stroke(p, [&] { QPainterPath q; q.moveTo(500, g.browY - 70); q.lineTo(486, g.browY - 40); q.lineTo(514, g.browY - 40); q.closeSubpath(); return q; }(), r, 7);
        break;
    }
    default: break;
    }
}

void drawEyewear(const Ctx &c, const Geo &g)
{
    QPainter *p = c.p;
    const int e = c.s.look.glasses;
    const double y = g.eyeY, dx = g.eyeDx, r = qMax(34.0, g.eyeR * 1.45);
    switch (e) {
    case 1: case 2: {   // round / rectangular frames
        for (int side : {-1, 1}) {
            QPainterPath lens;
            if (e == 1) lens.addEllipse(QPointF(500 + side * dx, y), r, r);
            else lens.addRoundedRect(500 + side * dx - r * 1.1, y - r * 0.8, r * 2.2, r * 1.6, 14, 14);
            QColor glass(0xBFDBFE);
            glass.setAlphaF(0.22);
            flat(p, lens, glass);
            stroke(p, lens, kInk, 12);
        }
        stroke(p, [&] { QPainterPath q; q.moveTo(500 - dx + r * (e == 1 ? 1 : 1.1), y - 6); q.quadTo(500, y - 22, 500 + dx - r * (e == 1 ? 1 : 1.1), y - 6); return q; }(), kInk, 10);
        break;
    }
    case 3: case 4: case 6: {   // sport shades, aviators, visor
        QPainterPath s;
        if (e == 3) {
            s.moveTo(500 - dx - r * 1.4, y - r * 0.7);
            s.lineTo(500 + dx + r * 1.4, y - r * 0.7);
            s.quadTo(500 + dx + r * 1.2, y + r * 0.9, 500 + dx - r * 0.2, y + r * 0.8);
            s.quadTo(500, y + r * 0.2, 500 - dx + r * 0.2, y + r * 0.8);
            s.quadTo(500 - dx - r * 1.2, y + r * 0.9, 500 - dx - r * 1.4, y - r * 0.7);
        } else if (e == 4) {
            for (int side : {-1, 1}) {
                QPainterPath l;
                l.moveTo(500 + side * (dx - r), y - r * 0.6);
                l.lineTo(500 + side * (dx + r * 1.05), y - r * 0.6);
                l.quadTo(500 + side * (dx + r * 1.1), y + r * 1.1, 500 + side * dx, y + r);
                l.quadTo(500 + side * (dx - r * 1.05), y + r * 0.9, 500 + side * (dx - r), y - r * 0.6);
                s.addPath(l);
            }
        } else {
            s.addRoundedRect(500 - dx - r * 1.6, y - r * 0.75, 2 * (dx + r * 1.6), r * 1.5, r * 0.7, r * 0.7);
        }
        QLinearGradient gl(0, y - r, 0, y + r);
        gl.setColorAt(0, e == 6 ? QColor(0xF0303F) : QColor(0x1F2937));
        gl.setColorAt(1, e == 6 ? QColor(0x7F1D1D) : QColor(0x0B0C10));
        p->setPen(QPen(kInk, 11));
        p->setBrush(gl);
        p->drawPath(s);
        stroke(p, [&] { QPainterPath q; q.moveTo(500 - dx - r * 0.6, y - r * 0.3); q.lineTo(500 - dx, y - r * 0.3); return q; }(), QColor(255, 255, 255, 160), 8);
        break;
    }
    case 5: {   // eye patch
        stroke(p, [&] { QPainterPath q; q.moveTo(310, y - 110); q.lineTo(690, y + 60); return q; }(), kInk, 10);
        shape(p, ell(500 - dx, y, r * 1.05, r * 0.95), QColor(0x111214), 0.3);
        break;
    }
    case 7: {   // cyber visor: one glowing band
        QPainterPath band;
        band.addRoundedRect(500 - dx - r * 1.5, y - r * 0.45, 2 * (dx + r * 1.5), r * 0.9, r * 0.45, r * 0.45);
        flat(p, band, QColor(0x0B0C10), true);
        QColor gl(0x22D3EE);
        gl.setAlphaF(0.8 + 0.2 * std::sin(c.t * 4));
        const double sweep = 500 - dx - r + std::fmod(c.t * 160, 2 * (dx + r));
        flat(p, ell(sweep, y, r * 0.5, r * 0.22), gl);
        stroke(p, [&] { QPainterPath q; q.moveTo(500 - dx - r * 1.2, y); q.lineTo(500 + dx + r * 1.2, y); return q; }(), gl, 4);
        break;
    }
    default: break;
    }
}

void drawHeadwear(const Ctx &c, const Geo &g)
{
    QPainter *p = c.p;
    const double top = g.topY, w = g.halfW;
    switch (c.s.look.headwear) {
    case 1: {   // headband (crimson with a white stripe)
        QPainterPath band;
        band.moveTo(500 - w * 0.98, top + 150);
        band.quadTo(500, top + 92, 500 + w * 0.98, top + 150);
        band.lineTo(500 + w * 0.98, top + 196);
        band.quadTo(500, top + 140, 500 - w * 0.98, top + 196);
        band.closeSubpath();
        shape(p, band, QColor(0xE3283A), 0.4);
        stroke(p, [&] { QPainterPath q; q.moveTo(500 - w * 0.9, top + 172); q.quadTo(500, top + 118, 500 + w * 0.9, top + 172); return q; }(), QColor(0xF8FAFC), 8);
        break;
    }
    case 2: case 4: {   // cap (forward = Momentum cap, 4 = backwards)
        const bool back = c.s.look.headwear == 4;
        QPainterPath crown;
        crown.moveTo(500 - w * 1.02, top + 150);
        crown.cubicTo(500 - w * 1.0, top - 30, 500 + w * 1.0, top - 30, 500 + w * 1.02, top + 150);
        crown.quadTo(500, top + 118, 500 - w * 1.02, top + 150);
        shape(p, crown, back ? QColor(0xE3283A) : QColor(0x1E2026), 0.6);
        if (!back) {
            QPainterPath brim;
            brim.moveTo(500 - w * 1.0, top + 146);
            brim.quadTo(500, top + 104, 500 + w * 1.0, top + 146);
            brim.quadTo(500 + w * 0.6, top + 196, 500, top + 198);
            brim.quadTo(500 - w * 0.6, top + 196, 500 - w * 1.0, top + 146);
            shape(p, brim, QColor(0x111216), 0.3);
            flat(p, ell(500, top + 60, 26, 26), QColor(0xE3283A), true);   // brand badge
        } else {
            QPainterPath strap;
            strap.addRoundedRect(440, top + 104, 120, 34, 12, 12);
            flat(p, strap, QColor(0x1E2026), true);
        }
        flat(p, ell(500, top - 6, 16, 12), back ? QColor(0x1E2026) : QColor(0xE3283A), true);
        break;
    }
    case 3: {   // beanie
        QPainterPath b;
        b.moveTo(500 - w * 1.04, top + 170);
        b.cubicTo(500 - w * 1.05, top - 60, 500 + w * 1.05, top - 60, 500 + w * 1.04, top + 170);
        b.closeSubpath();
        shape(p, b, QColor(0x334155), 0.6);
        QPainterPath cuff;
        cuff.addRoundedRect(500 - w * 1.06, top + 120, w * 2.12, 66, 26, 26);
        shape(p, cuff, QColor(0x475569), 0.4);
        for (int i = -3; i <= 3; ++i) stroke(p, [&] { QPainterPath q; q.moveTo(500 + i * w * 0.28, top + 128); q.lineTo(500 + i * w * 0.28, top + 178); return q; }(), QColor(0x1E293B), 6);
        shape(p, ell(500, top - 40, 40, 36), QColor(0xE3283A), 0.4);
        break;
    }
    case 5: {   // bandana with a knot
        QPainterPath b;
        b.moveTo(500 - w, top + 150);
        b.cubicTo(500 - w, top - 10, 500 + w, top - 10, 500 + w, top + 150);
        b.quadTo(500, top + 112, 500 - w, top + 150);
        shape(p, b, QColor(0x1D4ED8), 0.6);
        for (int i = 0; i < 6; ++i) flat(p, ell(430 + i * 30, top + 40 + (i % 2) * 30, 7, 7), QColor(0xF8FAFC));
        shape(p, poly({{500. + w * 0.9, top + 130}, {500. + w * 1.3, top + 200}, {500. + w * 1.08, top + 214}}), QColor(0x1D4ED8), 0.3);
        break;
    }
    case 6: {   // viking helmet
        for (int side : {-1, 1}) {
            QPainterPath horn;
            horn.moveTo(500 + side * w * 0.8, top + 60);
            horn.cubicTo(500 + side * w * 1.4, top + 40, 500 + side * w * 1.55, top - 40, 500 + side * w * 1.45, top - 120);
            horn.cubicTo(500 + side * w * 1.3, top - 40, 500 + side * w * 1.1, top + 0, 500 + side * w * 0.75, top + 10);
            horn.closeSubpath();
            shape(p, horn, QColor(0xEDE6D3), 0.5);
        }
        QPainterPath dome;
        dome.moveTo(500 - w * 1.02, top + 160);
        dome.cubicTo(500 - w, top - 70, 500 + w, top - 70, 500 + w * 1.02, top + 160);
        dome.closeSubpath();
        shape(p, dome, QColor(0x9CA3AF), 0.7);
        QPainterPath rim;
        rim.addRoundedRect(500 - w * 1.06, top + 118, w * 2.12, 50, 18, 18);
        shape(p, rim, QColor(0xB45309), 0.4);
        for (int i = -4; i <= 4; ++i) flat(p, ell(500 + i * w * 0.23, top + 143, 7, 7), QColor(0xFDE68A));
        break;
    }
    case 7: {   // laurel wreath
        for (int side : {-1, 1})
            for (int i = 0; i < 6; ++i) {
                const double a = qDegreesToRadians(200.0 + side * 0 + (side < 0 ? -i * 14.0 : 180.0 + i * 14.0));
                const QPointF q(500 + std::cos(a) * w * 1.0, top + 150 + std::sin(a) * 90);
                QPainterPath leaf;
                leaf.addEllipse(QPointF(0, 0), 32, 14);
                QTransform tr;
                tr.translate(q.x(), q.y());
                tr.rotate(qRadiansToDegrees(a) + 90 + side * 30);
                shape(p, tr.map(leaf), QColor(0x65A30D), 0.3);
            }
        break;
    }
    case 8: {   // spartan helmet with a crest
        QPainterPath crest;
        crest.moveTo(500 - 30, top + 40);
        crest.cubicTo(380, top - 120, 640, top - 160, 700, top - 30);
        crest.cubicTo(640, top - 80, 560, top - 60, 530, top + 40);
        crest.closeSubpath();
        shape(p, crest, QColor(0xE3283A), 0.5);
        QPainterPath helm;
        helm.moveTo(500 - w * 1.08, g.eyeY + 130);
        helm.cubicTo(500 - w * 1.12, top - 50, 500 + w * 1.12, top - 50, 500 + w * 1.08, g.eyeY + 130);
        helm.closeSubpath();
        // T-shaped face opening: eyes and the middle of the face stay visible
        QPainterPath opening;
        opening.addRoundedRect(500 - g.eyeDx - g.eyeR * 1.8, g.eyeY - g.eyeR * 1.6, 2 * (g.eyeDx + g.eyeR * 1.8), g.eyeR * 3.0, 20, 20);
        opening.addRoundedRect(500 - 58, g.eyeY, 116, 240, 30, 30);
        shape(p, helm.subtracted(opening.simplified()), QColor(0xC9A227), 0.7);
        break;
    }
    case 9: case 10: {   // crown / flame crown
        const bool flame = c.s.look.headwear == 10;
        QPainterPath cr;
        cr.moveTo(500 - w * 0.9, top + 100);
        for (int i = 0; i <= 4; ++i) {
            const double x = 500 - w * 0.9 + i * w * 0.45;
            cr.lineTo(x, top - 40 - (i % 2 ? 0 : 20) - (flame ? 20 * std::sin(c.t * 6 + i) : 0));
            if (i < 4) cr.lineTo(x + w * 0.225, top + 30);
        }
        cr.lineTo(500 + w * 0.9, top + 100);
        cr.closeSubpath();
        if (flame) {
            QLinearGradient fg(0, top - 80, 0, top + 100);
            fg.setColorAt(0, QColor(0xFDE047));
            fg.setColorAt(0.5, QColor(0xF97316));
            fg.setColorAt(1, QColor(0xDC2626));
            p->setPen(QPen(kInk, kLine, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p->setBrush(fg);
            p->drawPath(cr);
        } else {
            shape(p, cr, QColor(0xF5C542), 0.5);
            for (int i = 0; i < 3; ++i) flat(p, ell(500 - w * 0.45 + i * w * 0.45, top + 68, 16, 16), i == 1 ? QColor(0xE3283A) : QColor(0x2563EB), true);
        }
        break;
    }
    default: break;
    }
}

void drawNeck(const Ctx &c)
{
    QPainter *p = c.p;
    switch (c.s.look.neckwear) {
    case 1: {   // towel over the shoulders
        QPainterPath t;
        t.moveTo(300, 780);
        t.cubicTo(380, 700, 620, 700, 700, 780);
        t.lineTo(680, 1000);
        t.lineTo(600, 1000);
        t.lineTo(610, 820);
        t.quadTo(500, 770, 390, 820);
        t.lineTo(400, 1000);
        t.lineTo(320, 1000);
        t.closeSubpath();
        shape(p, t, QColor(0xF1F5F9), 0.5);
        stroke(p, [&] { QPainterPath q; q.moveTo(340, 930); q.lineTo(390, 930); q.moveTo(610, 930); q.lineTo(660, 930); return q; }(), QColor(0xE3283A), 12);
        break;
    }
    case 2: {   // dog tags
        stroke(p, [&] { QPainterPath q; q.moveTo(420, 720); q.quadTo(500, 860, 580, 720); return q; }(), QColor(0x9CA3AF), 7);
        QPainterPath tag;
        tag.addRoundedRect(478, 840, 44, 66, 12, 12);
        shape(p, tag, QColor(0xCBD5E1), 0.4);
        break;
    }
    case 3: {   // scarf
        QPainterPath s;
        s.addRoundedRect(380, 700, 240, 80, 34, 34);
        shape(p, s, QColor(0xE3283A), 0.5);
        QPainterPath tail;
        tail.addRoundedRect(540, 740, 70, 200, 20, 20);
        shape(p, tail, QColor(0xB91C1C), 0.5);
        break;
    }
    case 4: {   // gold chain
        for (int i = 0; i < 13; ++i) {
            const double a = M_PI * 0.15 + i * M_PI * 0.7 / 12;
            stroke(p, ell(500 + std::cos(a) * 130, 720 + std::sin(a) * 120, 14, 9), QColor(0xF5C542), 7);
        }
        break;
    }
    case 5: {   // champion medal on a ribbon
        QPainterPath rib;
        rib.moveTo(420, 720);
        rib.lineTo(480, 860);
        rib.lineTo(520, 860);
        rib.lineTo(580, 720);
        rib.lineTo(540, 720);
        rib.lineTo(500, 820);
        rib.lineTo(460, 720);
        rib.closeSubpath();
        shape(p, rib, QColor(0xE3283A), 0.4);
        shape(p, ell(500, 900, 52, 52), QColor(0xF5C542), 0.6);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(0xB45309));
        p->drawPath(starPath(QPointF(500, 900), 5, 30, 13));
        break;
    }
    case 6: {   // spiked collar
        QPainterPath col;
        col.addRoundedRect(400, 690, 200, 56, 20, 20);
        shape(p, col, QColor(0x1F2937), 0.4);
        for (int i = 0; i < 5; ++i)
            shape(p, poly({{418. + i * 40, 700.}, {438. + i * 40, 650.}, {458. + i * 40, 700.}}), QColor(0xCBD5E1), 0.2);
        break;
    }
    default: break;
    }
}

void drawBackground(const Ctx &c, const QColor &glow)
{
    QPainter *p = c.p;
    const QRectF all(0, 0, 1000, 1000);
    switch (c.s.look.background) {
    case 1: {   // gym: dark wall, plates
        p->fillRect(all, QColor(0x1F2329));
        for (int i = 0; i < 4; ++i) shape(p, ell(140 + i * 240, 840, 90, 90), QColor(0x2E333B), 0.3, false);
        stroke(p, [&] { QPainterPath q; q.moveTo(0, 840); q.lineTo(1000, 840); return q; }(), QColor(0x4B5563), 18);
        break;
    }
    case 2: {   // sunset
        QLinearGradient g(0, 0, 0, 1000);
        g.setColorAt(0, QColor(0x3B0764));
        g.setColorAt(0.55, QColor(0xDB2777));
        g.setColorAt(1, QColor(0xF59E0B));
        p->fillRect(all, g);
        flat(p, ell(500, 760, 260, 260), QColor(255, 214, 102, 170));
        break;
    }
    case 3: {   // neon grid
        p->fillRect(all, QColor(0x0B0420));
        for (int i = 0; i <= 10; ++i) {
            stroke(p, [&] { QPainterPath q; q.moveTo(500, 560); q.lineTo(-400 + i * 180, 1000); return q; }(), QColor(236, 72, 153, 140), 4);
            stroke(p, [&] { QPainterPath q; const double y = 560 + std::pow(i / 10.0, 2) * 440; q.moveTo(0, y); q.lineTo(1000, y); return q; }(), QColor(34, 211, 238, 110), 3);
        }
        break;
    }
    case 4: {   // inferno
        QLinearGradient g(0, 0, 0, 1000);
        g.setColorAt(0, QColor(0x1C0505));
        g.setColorAt(1, QColor(0x7F1D1D));
        p->fillRect(all, g);
        for (int i = 0; i < 9; ++i) {
            QPainterPath f;
            const double x = 60 + i * 110, hgt = 260 + 120 * std::sin(c.t * 3 + i * 1.7);
            f.moveTo(x - 60, 1000);
            f.quadTo(x - 50, 1000 - hgt * 0.6, x, 1000 - hgt);
            f.quadTo(x + 50, 1000 - hgt * 0.6, x + 60, 1000);
            flat(p, f, QColor(249, 115, 22, 150));
        }
        break;
    }
    case 5: {   // galaxy
        QRadialGradient g(QPointF(650, 300), 800);
        g.setColorAt(0, QColor(0x4C1D95));
        g.setColorAt(1, QColor(0x05030F));
        p->fillRect(all, g);
        for (int i = 0; i < 60; ++i) {
            const double x = std::fmod(i * 137.5, 1000), y = std::fmod(i * 263.3, 1000);
            const double a = 0.4 + 0.6 * std::abs(std::sin(c.t * 1.5 + i));
            flat(p, ell(x, y, 3 + (i % 3), 3 + (i % 3)), QColor(255, 255, 255, int(255 * a)));
        }
        break;
    }
    default: {  // league colours
        QRadialGradient g(QPointF(500, 380), 720);
        g.setColorAt(0, glow.lighter(120));
        g.setColorAt(1, glow.darker(320));
        p->fillRect(all, g);
    }
    }
}

void drawAura(const Ctx &c, int level, const QColor &glow)
{
    if (level <= 0) return;
    QPainter *p = c.p;
    p->save();
    p->setPen(Qt::NoPen);
    QRadialGradient g(QPointF(500, 430), 380);
    QColor a = glow;
    a.setAlphaF(0.20 + 0.10 * level);
    g.setColorAt(0.45, a);
    a.setAlphaF(0);
    g.setColorAt(1, a);
    p->setBrush(g);
    p->drawEllipse(QPointF(500, 430), 380, 380);
    for (int i = 0; i < 6 * level; ++i) {   // sparks circling the head
        const double ang = c.t * 0.8 + i * 2 * M_PI / (6 * level);
        const QPointF q(500 + std::cos(ang) * 300, 420 + std::sin(ang) * 270);
        QColor s = glow.lighter(160);
        s.setAlphaF(0.5 + 0.5 * std::sin(c.t * 3 + i));
        p->setBrush(s);
        p->drawEllipse(q, 7, 7);
    }
    p->restore();
}

void drawFrame(QPainter *p, const League &L)
{
    const LeaguePalette &pal = L.palette;
    QConicalGradient g(QPointF(500, 500), 120);
    g.setColorAt(0, pal.light);
    g.setColorAt(0.35, pal.base);
    g.setColorAt(0.6, pal.dark);
    g.setColorAt(1, pal.light);
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(kInk, 70));
    p->drawEllipse(QPointF(500, 500), 462, 462);
    p->setPen(QPen(QBrush(g), 48));
    p->drawEllipse(QPointF(500, 500), 462, 462);
    p->setPen(QPen(pal.accent, 6));
    p->drawEllipse(QPointF(500, 500), 438, 438);
    // higher families get studs on the ring
    const int studs = qMin(12, int(L.family) * 2);
    for (int i = 0; i < studs; ++i) {
        const double a = -M_PI / 2 + i * 2 * M_PI / qMax(1, studs);
        p->setPen(QPen(kInk, 5));
        p->setBrush(pal.accent);
        p->drawEllipse(QPointF(500 + std::cos(a) * 462, 500 + std::sin(a) * 462), 14, 14);
    }
}

} // namespace

// ------------------------------------------------------------------ public

int slotCount(PortraitSlot slot)
{
    switch (slot) {
    case PortraitSlot::Hair: return hairStyleCount();
    case PortraitSlot::Beard: return beardCount();
    default: { int n = 0; table(slot, &n); return n; }
    }
}

QString slotItemName(PortraitSlot slot, int index)
{
    if (slot == PortraitSlot::Hair) return hairStyleName(index);
    if (slot == PortraitSlot::Beard) return beardName(index);
    int n = 0;
    const Item *t = table(slot, &n);
    return t ? QCoreApplication::translate("Portrait", t[qBound(0, index, n - 1)].name) : QString();
}

int slotUnlockLeague(PortraitSlot slot, int index)
{
    int n = 0;
    const Item *t = table(slot, &n);
    if (!t) return 0;
    return Leagues::familyFirstIndex(LeagueFamily(qBound(0, t[qBound(0, index, n - 1)].family, int(LeagueFamily::Count) - 1)));
}

QString slotName(PortraitSlot slot)
{
    switch (slot) {
    case PortraitSlot::Species: return QCoreApplication::translate("Portrait", "Character");
    case PortraitSlot::Headwear: return QCoreApplication::translate("Portrait", "Headwear");
    case PortraitSlot::Eyewear: return QCoreApplication::translate("Portrait", "Eyewear");
    case PortraitSlot::FacePaint: return QCoreApplication::translate("Portrait", "Face paint");
    case PortraitSlot::Neckwear: return QCoreApplication::translate("Portrait", "Neckwear");
    case PortraitSlot::Background: return QCoreApplication::translate("Portrait", "Background");
    case PortraitSlot::Hair: return QCoreApplication::translate("Portrait", "Hair");
    case PortraitSlot::Beard: return QCoreApplication::translate("Portrait", "Beard");
    }
    return {};
}

bool slotApplies(PortraitSlot slot, int species)
{
    const bool humanoid = species == Human || species == Orc || species == Cyborg;
    if (slot == PortraitSlot::Hair || slot == PortraitSlot::Beard) return humanoid;
    return true;
}

AvatarLook clampPortrait(AvatarLook l, int leagueIndex)
{
    auto ok = [&](PortraitSlot s, int v) { return v >= 0 && v < slotCount(s) && slotUnlockLeague(s, v) <= leagueIndex; };
    if (!ok(PortraitSlot::Species, l.species)) l.species = 0;
    if (!ok(PortraitSlot::Headwear, l.headwear)) l.headwear = 0;
    if (!ok(PortraitSlot::Eyewear, l.glasses)) l.glasses = 0;
    if (!ok(PortraitSlot::FacePaint, l.facePaint)) l.facePaint = 0;
    if (!ok(PortraitSlot::Neckwear, l.neckwear)) l.neckwear = 0;
    if (!ok(PortraitSlot::Background, l.background)) l.background = 0;
    return l;
}

PortraitMood moodFor(int streakDays, bool trainedToday, bool decaying)
{
    if (decaying) return PortraitMood::Tired;
    if (streakDays >= 7) return PortraitMood::FiredUp;
    if (trainedToday) return PortraitMood::Sweaty;
    return PortraitMood::Determined;
}

void paintPortrait(QPainter *p, const QRectF &r, const PortraitSpec &s)
{
    const double side = qMin(r.width(), r.height());
    const League &L = Leagues::at(qBound(0, s.leagueIndex, Leagues::kCount - 1));
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->translate(r.center().x() - side / 2, r.center().y() - side / 2);
    p->scale(side / 1000.0, side / 1000.0);
    Ctx c{p, s, furFor(s.look.species, s.look.skinTone), s.time};

    QPainterPath disc;
    disc.addEllipse(QPointF(500, 500), s.frame ? 452 : 500, s.frame ? 452 : 500);
    p->save();
    p->setClipPath(disc);
    if (s.background) drawBackground(c, L.palette.glow);
    drawAura(c, auraForLeague(s.leagueIndex), L.palette.glow);

    // shoulders + t-shirt in the chosen fabric colour, neck in the species colour
    const bool humanoid = slotApplies(PortraitSlot::Hair, s.look.species);
    if (humanoid) drawHair(c, Geo(), true);
    QPainterPath body;
    body.moveTo(110, 1000);
    body.cubicTo(120, 840, 220, 770, 380, 740);
    body.lineTo(620, 740);
    body.cubicTo(780, 770, 880, 840, 890, 1000);
    body.closeSubpath();
    shape(p, body, outfitBaseColor(s.look.outfitColor), 0.8);
    QPainterPath collar;
    collar.moveTo(400, 744);
    collar.quadTo(500, 840, 600, 744);
    stroke(p, collar, outfitBaseColor(s.look.outfitColor).darker(160), 18);
    QPainterPath neck;
    neck.addRect(418, 640, 164, 130);
    shape(p, neck, s.look.species == Skeleton ? QColor(0xD6CFBC) : c.fur.darker(108), 0.6);
    drawNeck(c);

    // the head is drawn at 1.22× and a little lower: a portrait is mostly face
    p->save();
    p->translate(500, 452);
    p->scale(1.22, 1.22);
    p->translate(-500, -430);
    const Geo g = drawHead(c);
    if (humanoid) {
        drawBeard(c, g);
        drawHair(c, g, false);
    }
    drawPaint(c, g);
    drawEyewear(c, g);
    drawHeadwear(c, g);
    if (s.mood == PortraitMood::Sweaty)   // sweat drops
        for (int i = 0; i < 2; ++i) {
            QPainterPath d;
            const double x = 500 + g.halfW * 0.78 - i * 40, y = g.topY + 150 + i * 70;
            d.moveTo(x, y - 30);
            d.quadTo(x + 22, y + 4, x, y + 14);
            d.quadTo(x - 22, y + 4, x, y - 30);
            flat(p, d, QColor(0x93C5FD), true);
        }
    p->restore();
    p->restore();
    if (s.frame) drawFrame(p, L);
    p->restore();
}

QPixmap portraitPixmap(const PortraitSpec &s, int size, qreal dpr)
{
    QPixmap pm(QSize(size, size) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    paintPortrait(&p, QRectF(0, 0, size, size), s);
    return pm;
}

} // namespace mom::art
